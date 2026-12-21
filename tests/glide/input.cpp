#include "../../app/streaming/glide.h"
#include <cassert>
#include <vector>

int main() {
    const int first = Glide::issue(-1);
    const int next = Glide::issue(1);
    const int latest = Glide::issue(-1);
    assert(first < 0 && next > 0 && latest < 0 && first != latest);
    Glide::pendingMouse.store(latest);
    int stale = first;
    assert(!Glide::pendingMouse.compare_exchange_strong(stale, 0));
    assert(Glide::pendingMouse.load() == latest);
    // Two adjacent displays with an unused slot before the first output.
    assert((1000+Glide::landingX(first))*2 < 3000);
    assert((2000+Glide::landingX(next))*2 > 3000);

    Glide::Wheel wheel;
    assert(wheel.feed(-0.35f, 10) == 0);
    assert(wheel.feed(-0.45f, 20) == -1);
    assert(wheel.feed(-1, 60) == 0);
    assert(wheel.feed(1, 100) == 1);
    assert(wheel.feed(1, 300) == 1);

    std::vector<int> events;
    auto send = [&](int vk, bool down) {
        events.push_back(down ? vk : -vk);
        return true;
    };
    assert(Glide::switchDisplay(-1, true, send));
    assert((events == std::vector<int>{0xa2,0xa4,0x70,-0x70,-0xa4,-0xa2}));
    events.clear();
    assert(Glide::switchDisplay(1, false, send));
    assert((events == std::vector<int>{0xa0,0xa2,0xa4,0x71,-0x71,-0xa4,-0xa2,-0xa0}));
    events.clear();
    assert(!Glide::switchDisplay(1, true, [&](int vk, bool down) {
        return vk != 0xa4 && send(vk,down);
    }));
    assert((events == std::vector<int>{0xa2,-0xa2}));

    // A workspace shortcut immediately following a switch must see only Alt.
    for (int dir : {-1, 1}) {
        for (int shiftMask = 0; shiftMask < 4; shiftMask++) {
            bool down[256]{};
            down[0xa0] = shiftMask & 1;
            down[0xa1] = shiftMask & 2;
            int stage = 0;
            auto key = [&](int vk, bool pressed) {
                assert(down[vk] != pressed);
                down[vk] = pressed;
                if (pressed && vk == (dir < 0 ? 0x70 : 0x71)) {
                    assert(stage == 0 && down[0xa2] && down[0xa4] && (down[0xa0] || down[0xa1]));
                    stage++;
                }
                if (pressed && vk == (dir < 0 ? 0x25 : 0x27)) {
                    assert(stage == 1 && down[0xa2] && down[0x5b]);
                    assert(!down[0xa4] && !down[0xa0] && !down[0xa1]);
                    stage++;
                }
                return true;
            };
            assert(Glide::switchDisplay(dir, shiftMask != 0, key));
            assert(Glide::focusDisplay(dir, shiftMask & 1, shiftMask & 2, key));
            assert(stage == 2);
            if (shiftMask & 1) key(0xa0, false);
            if (shiftMask & 2) key(0xa1, false);
            for (bool held : down) assert(!held);
            key(0xa4, true);
            key(0x32, true);
            assert(down[0xa4] && !down[0x5b] && !down[0xa2] && !down[0xa0] && !down[0xa1]);
        }
    }

    for (int dir : {-1, 1}) {
        unsigned last = 0;
        for (unsigned t = 0; t <= 230; t++) {
            auto s = Glide::strips(1921,dir,t);
            assert(s.newWidth >= last && s.oldWidth + s.newWidth == 1921);
            assert(s.oldX + s.oldWidth <= 1921 && s.newX + s.newWidth <= 1921);
            assert(dir > 0 ? s.newDest == s.oldWidth : s.oldDest == s.newWidth);
            last = s.newWidth;
        }
        assert(last==1921);
    }
}
