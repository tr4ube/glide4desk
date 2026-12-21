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
constexpr int mouseEvent = 201;
constexpr int focusEvent = 202;
enum class Cause { Manual, Window, Pointer };

// Uppercase follows a newly focused window. Lowercase preserves the cursor
// that has already crossed the physical boundary. Coalesce delayed echoes.
struct Follow {
    int seen = 0;
    int pending = 0;
    Cause cause = Cause::Manual;

    int observe(char code, int current, bool blocked) {
        int output = code=='L' || code=='l' ? -1 : code=='R' || code=='r' ? 1 : 0;
        if (!output) return 0;
        if (seen != output) {
            seen = output;
            pending = output;
        }
        cause = (code=='L' || code=='R') ? Cause::Window : Cause::Pointer;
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

inline int landingX(int output) {
    // Stay inside the left display even on desktops with a vacant leading
    // output slot. Sunshine and the compositor can use different origins.
    return output < 0 ? 250 : 500;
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

// Sunshine checks the physical modifier state *before* processing F1/F2.
// Never release a modifier that was already held by the user.
template<typename Send>
bool switchDisplay(int direction, bool shiftHeld, Send send, bool chordHeld = false) {
    constexpr int shift = 0xA0, ctrl = 0xA2, alt = 0xA4;
    const int fn = direction < 0 ? 0x70 : 0x71;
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

// Sunshine selects absolute outputs. In a two-output ring the opposite
// monitor is the destination for either gesture. Only the animation uses
// gesture direction. Each new stream starts on the configured first output.
struct DisplayLoop {
    int current = -1;
    uint32_t lastStep = 0;

    bool canRepeat(uint32_t now) const {
        return now - lastStep >= 420;
    }

    template<typename Send>
    bool advance(bool shiftHeld, uint32_t now, Send send, bool chordHeld = false) {
        if (!switchDisplay(-current, shiftHeld, send, chordHeld)) return false;
        current = -current;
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
