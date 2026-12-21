#pragma once

#include <atomic>
#include <cstdint>

// One active Moonlight session. Only the input thread produces requests;
// the D3D renderer owns the textures and consumes the latest request.
namespace Glide {
inline std::atomic<bool> enabled{false};
inline std::atomic<int> request{0};
inline std::atomic<int> pendingMouse{0};
constexpr int mouseEvent = 201;

// A signed ticket distinguishes a quick left/right/left gesture from an
// earlier request for the same output. Only the input thread issues tickets.
inline int issue(int direction) {
    static int sequence = 0;
    sequence = sequence == 0x7fffffff ? 1 : sequence + 1;
    return direction * sequence;
}

inline int landingX(int ticket) {
    // Stay inside the left display even on desktops with a vacant leading
    // output slot. Sunshine and the compositor can use different origins.
    return ticket < 0 ? 250 : 500;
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

// Sunshine checks the physical modifier state *before* processing F1/F2.
// Never release a modifier that was already held by the user.
template<typename Send>
bool switchDisplay(int direction, bool shiftHeld, Send send) {
    constexpr int shift = 0xA0, ctrl = 0xA2, alt = 0xA4;
    const int fn = direction < 0 ? 0x70 : 0x71;
    const bool addedShift = !shiftHeld && send(shift, true);
    const bool addedCtrl = (shiftHeld || addedShift) && send(ctrl, true);
    const bool addedAlt = addedCtrl && send(alt, true);
    const bool sent = addedAlt && send(fn, true);
    if (sent) send(fn, false);
    if (addedAlt) send(alt, false);
    if (addedCtrl) send(ctrl, false);
    if (addedShift) send(shift, false);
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
