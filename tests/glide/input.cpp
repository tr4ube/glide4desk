#include "../../app/streaming/glide.h"
#include <cassert>
#include <vector>

int main() {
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
