#pragma once

#include <atomic>
#include <cstdint>

// One active Moonlight session. Only the input thread produces requests;
// the D3D renderer owns the textures and consumes the latest request.
namespace Glide {
inline std::atomic<bool> enabled{false};
inline std::atomic<int> request{0};
inline bool focusHost = false; // Main input thread only.
inline std::atomic<int> pendingMouse{0};
// The companion advertises its local map only during Remote Mode.
// Send a display number to toggle it or zero to dismiss it.
inline std::atomic<bool> remoteMode{false};
inline std::atomic<char> mapCommand{0};

struct MapKey {
    bool held = false;
    uint32_t since = 0;

    bool handle(bool down, bool repeat, bool shortcut, int display, uint32_t now) {
        if (!down && held) {
            if (now - since >= 400 && remoteMode.load()) mapCommand.store('0');
            held = false;
            return true;
        }
        if (repeat) return held;
        if (!down || !shortcut || !remoteMode.load() || display < 1 || display > 3) return false;
        held = true;
        since = now;
        mapCommand.store(char('0' + display));
        return true;
    }
};

constexpr int mouseEvent = 201;
constexpr int focusEvent = 202;
enum class Cause { Manual, Window, Pointer };

// Sunshine numbers are one-based. A/B/C are F1/F2/F3 with the extra
// display on the left. L/R retain the original two-display protocol.
inline int outputFor(char code) {
    switch (code) {
    case 'L': case 'l': case 'A': case 'a': return 1;
    case 'R': case 'r': case 'B': case 'b': return 2;
    case 'C': case 'c': return 3;
    default: return 0;
    }
}

inline bool triple(char code) {
    return (code >= 'A' && code <= 'C') || (code >= 'a' && code <= 'c');
}

// Uppercase follows a newly focused window. Lowercase preserves the cursor
// that has already crossed the physical boundary. Coalesce delayed echoes.
struct Follow {
    // Pointer-only switches and native F keys can leave keyboard focus
    // on a different display from the video.
    int focused = 1;
    int seen = 0;
    int pending = 0;
    Cause cause = Cause::Manual;

    int observe(char code, int current, bool blocked) {
        int output = outputFor(code);
        if (!output) return 0;
        if (seen != output) {
            seen = output;
            pending = output;
        }
        cause = (code >= 'A' && code <= 'Z') ? Cause::Window : Cause::Pointer;
        if (cause == Cause::Window && (pending || output == current)) focused = output;
        if (output == current) pending = 0;
        if (blocked || !pending) return 0;
        pending = 0;
        return output;
    }
};

// A signed ticket distinguishes a quick left/right/left gesture from an
// earlier request for the same output. Only the input thread issues tickets.
inline int issue(int direction) {
    static int sequence = 0;
    sequence = sequence == 0x7fffffff ? 1 : sequence + 1;
    return direction * sequence;
}

inline int landingX(int output, bool three) {
    // Stay inside the left display even on desktops with a vacant leading
    // output slot. Sunshine and the compositor can use different origins.
    return !three && output == 1 ? 250 : 500;
}

struct Wheel {
    uint32_t last = 0;
    int direction = 0;
    float distance = 0;
    bool fired = false;

    int feed(float delta, uint32_t now) {
        if (!delta) return 0;
        int sign = delta > 0 ? 1 : -1;
        if (now - last > 180 || direction != sign) {
            distance = 0;
            fired = false;
        }
        last = now;
        direction = sign;
        distance += delta * sign;
        if (fired || distance < 0.75f) return 0;
        fired = true;
        return sign;
    }
};

inline bool arrowGesture(bool ctrl, bool alt, bool shift, bool gui) {
    return ctrl && alt && !shift && !gui;
}

// A missing ordinary key-up must not disable display navigation. Track
// shortcut modifiers separately from the set used to release remote keys.
struct NavigationKeys {
    bool leftShift = false, rightShift = false;
    bool ctrl = false, leftAlt = false, rightAlt = false, gui = false;
    bool ordinary = false;

    void add(int vk) {
        switch (vk) {
        case 0xa0: leftShift = true; break;
        case 0xa1: rightShift = true; break;
        case 0xa2: case 0xa3: ctrl = true; break;
        case 0xa4: leftAlt = true; break;
        case 0xa5: rightAlt = true; break;
        case 0x5b: case 0x5c: gui = true; break;
        default: ordinary = true; break;
        }
    }

    bool shifted() const { return leftShift || rightShift; }
    bool alt() const { return leftAlt || rightAlt; }
    bool chordHeld() const { return arrowGesture(ctrl, alt(), shifted(), gui); }
    bool manualAllowed() const { return !gui && ((!ctrl && !alt()) || chordHeld()); }
    bool deferFollow(uint32_t now, uint32_t lastKeyChange) const {
        return gui || shifted() || ctrl || alt() || (ordinary && now - lastKeyChange < 400);
    }
};

// Sunshine checks the physical modifier state *before* processing F1/F2/F3.
// Never release a modifier that was already held by the user.
template<typename Send>
bool switchDisplay(int output, bool shiftHeld, Send send, bool chordHeld = false) {
    constexpr int shift = 0xA0, ctrl = 0xA2, alt = 0xA4;
    if (output < 1 || output > 3) return false;
    const int fn = 0x6f + output;
    const bool addedShift = !shiftHeld && send(shift, true);
    const bool ready = shiftHeld || addedShift;
    const bool addedCtrl = !chordHeld && ready && send(ctrl, true);
    const bool addedAlt = addedCtrl && send(alt, true);
    const bool sent = ready && (chordHeld || addedAlt) && send(fn, true);
    if (sent) send(fn, false);
    if (addedAlt) send(alt, false);
    if (addedCtrl) send(ctrl, false);
    if (addedShift) send(shift, false);
    return sent;
}

// Physical positions relative to F1. Sunshine numbers are not coordinates.
struct DisplayLoop {
    int current = 1;
    bool three = false;
    uint32_t lastStep = 0;

    static int position(int output) {
        return output == 3 ? -1 : output - 1;
    }

    int neighbor(int direction) const {
        const int x = position(current) + direction;
        if (x > 1) return three ? 3 : 1;
        if (x < (three ? -1 : 0)) return 2;
        return x == -1 ? 3 : x + 1;
    }

    bool canRepeat(uint32_t now) const {
        return now - lastStep >= 420;
    }

    template<typename Send>
    bool select(int output, bool shiftHeld, uint32_t now, Send send, bool chordHeld = false) {
        if (output == current || (output == 3 && !three) ||
            !switchDisplay(output, shiftHeld, send, chordHeld)) return false;
        current = output;
        lastStep = now;
        return true;
    }
};

// The configured niri binding is Ctrl+Super+Arrow. Temporarily lift both
// physical Shift keys so the compositor receives the exact chord. Keep the
// client's key tracking unchanged and restore the same sides afterwards.
template<typename Send>
bool focusDisplay(int direction, bool leftShift, bool rightShift, Send send) {
    constexpr int left = 0xa0, right = 0xa1, ctrl = 0xa2, super = 0x5b;
    const int arrow = direction < 0 ? 0x25 : 0x27;
    const bool liftedLeft = leftShift && send(left, false);
    const bool liftedRight = rightShift && send(right, false);
    const bool ready = (!leftShift || liftedLeft) && (!rightShift || liftedRight);
    const bool addedCtrl = ready && send(ctrl, true);
    const bool addedSuper = addedCtrl && send(super, true);
    const bool sent = addedSuper && send(arrow, true);
    if (sent) send(arrow, false);
    if (addedSuper) send(super, false);
    if (addedCtrl) send(ctrl, false);
    if (liftedRight) send(right, true);
    if (liftedLeft) send(left, true);
    return sent;
}

// Ctrl remains down throughout. niri's focus chord does not include Alt,
// so temporarily lift and restore only the Alt sides the user is holding.
template<typename Send>
bool focusWithCtrlAlt(int output, bool leftAlt, bool rightAlt, Send send) {
    const int arrow = output < 0 ? 0x25 : 0x27;
    const bool liftedLeft = leftAlt && send(0xa4, false);
    const bool liftedRight = rightAlt && send(0xa5, false);
    const bool ready = (!leftAlt || liftedLeft) && (!rightAlt || liftedRight);
    const bool super = ready && send(0x5b, true);
    const bool sent = super && send(arrow, true);
    if (sent) send(arrow, false);
    if (super) send(0x5b, false);
    if (liftedRight) send(0xa5, true);
    if (liftedLeft) send(0xa4, true);
    return sent;
}

// niri clamps at the edges. Wrap via the middle without requesting
// intermediate video, preserving the user's physical modifiers each time.
template<typename Send>
bool focusTarget(int from, int to, const NavigationKeys& keys, Send send) {
    int distance = DisplayLoop::position(to) - DisplayLoop::position(from);
    const int step = distance < 0 ? -1 : 1;
    for (; distance; distance -= step) {
        const bool sent = keys.chordHeld()
                ? focusWithCtrlAlt(step, keys.leftAlt, keys.rightAlt, send)
                : focusDisplay(step, keys.leftShift, keys.rightShift, send);
        if (!sent) return false;
    }
    return true;
}

// Each strip is a 1:1 GPU copy. The two rectangles cover the entire surface.
struct Strips {
    unsigned oldX, oldDest, oldWidth;
    unsigned newX, newDest, newWidth;
};

inline Strips strips(unsigned width, int direction, uint32_t elapsed) {
    constexpr uint32_t duration = 210;
    float t = elapsed >= duration ? 1.f : float(elapsed) / duration;
    unsigned n = unsigned(width * (t*t*(3.f - 2.f*t)) + 0.5f);
    unsigned rest = width - n;
    return direction > 0 ? Strips{n, 0, rest, 0, rest, n}
                         : Strips{0, n, rest, rest, 0, n};
}
}
