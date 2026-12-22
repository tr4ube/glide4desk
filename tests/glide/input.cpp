#include "../../app/streaming/glide.h"
#include "../../app/streaming/input/releasewatch.h"
#include <cassert>
#include <vector>

int main() {
    Glide::MapKey map;
    assert(!map.handle(true, false, true, 1, 0));
    Glide::remoteMode.store(true);
    assert(!map.handle(true, false, false, 1, 0));
    assert(map.handle(true, false, true, 3, 100));
    assert(Glide::mapCommand.exchange(0) == '3');
    assert(map.handle(true, true, true, 2, 120));
    assert(map.handle(false, false, false, 2, 150));
    assert(!Glide::mapCommand.load());
    assert(map.handle(true, false, true, 1, 200));
    assert(Glide::mapCommand.exchange(0) == '1');
    assert(map.handle(false, false, false, 1, 600));
    assert(Glide::mapCommand.exchange(0) == '0');
    Glide::remoteMode.store(false);

    // A lost physical up must leave Sunshine with no held text key.
    Glide::GraveTap grave;
    bool remote = false;
    unsigned strokes = 0;
    auto stroke = [&](bool down) {
        assert(remote != down);
        remote = down;
        if (down) ++strokes;
        return true;
    };
    for (unsigned i = 1; i <= 1000; ++i) {
        assert(grave.handle(true, false, false, stroke));
        if (i % 3) assert(grave.handle(false, false, false, stroke));
        assert(!remote && strokes == i);
    }
    assert(grave.handle(true, false, false, stroke));
    for (int i=0; i<80; ++i) assert(grave.handle(true, true, false, stroke));
    assert(grave.handle(true, true, true, stroke));
    assert(grave.handle(false, false, true, stroke));
    assert(strokes == 1081 && !remote);
    // A shortcut stays on the usual path even after its modifier comes up.
    assert(!grave.handle(true, false, true, stroke));
    assert(!grave.handle(true, true, false, stroke));
    assert(!grave.handle(false, false, false, stroke));
    assert(strokes == 1081);
    // Queue failure after down. Do not enqueue more downs before recovery.
    auto full = [&](bool down) { return down && stroke(true); };
    assert(grave.handle(true, false, false, full) && grave.pendingUp && remote);
    assert(grave.handle(true, true, false, full) && strokes == 1082);
    assert(grave.flush(stroke) && !remote);
    assert(grave.handle(false, false, false, stroke));
    assert(grave.handle(true, false, false, [](bool){ return false; }));
    assert(!grave.pendingUp && !remote);

    const int first = Glide::issue(-1);
    const int next = Glide::issue(1);
    const int latest = Glide::issue(-1);
    assert(first < 0 && next > 0 && latest < 0 && first != latest);
    Glide::pendingMouse.store(latest);
    int stale = first;
    assert(!Glide::pendingMouse.compare_exchange_strong(stale, 0));
    assert(Glide::pendingMouse.load() == latest);
    // Two adjacent displays with an unused slot before the first output.
    assert((1000+Glide::landingX(1,false))*2 < 3000);
    assert((2000+Glide::landingX(2,false))*2 > 3000);

    // Simulate a lost release before an output change. A single missed
    // sample must not revoke a real hold, including a held Shift gesture.
    Glide::ReleaseWatch watch;
    constexpr uint32_t staleKey = 0x8041, shift = 0x80a0;
    Glide::Follow deferred;
    assert(deferred.observe('L', 1, false) == 0);
    assert(!watch.released(staleKey, false, 200));
    assert(!watch.released(shift, true, 200));
    assert(deferred.observe('R', 1, true) == 0);
    assert(!watch.released(staleKey, false, 350));
    assert(watch.released(staleKey, false, 400));
    assert(!watch.released(shift, true, 400));
    watch.forget(staleKey);
    assert(deferred.observe('R', 1, false) == 2);
    assert(deferred.observe('R', 2, false) == 0);
    // A retry after an unsuccessful release, a re-press, a capture reset,
    // and the 32-bit tick rollover all preserve the grace period.
    assert(!watch.released(staleKey, false, 600));
    assert(watch.released(staleKey, false, 800));
    assert(watch.released(staleKey, false, 1000));
    assert(!watch.released(staleKey, true, 1200));
    assert(!watch.released(staleKey, false, 1400));
    watch.forget(staleKey);
    assert(!watch.released(staleKey, false, 1600));
    watch.reset();
    assert(!watch.released(staleKey, false, 0xffffffc0u));
    assert(watch.released(staleKey, false, 140));
    for (int i=0; i<100; ++i) assert(!watch.released(shift, true, i*200));

    // Reproduce the old false release when the Win32 queue says up
    // but SDL still sees the captured physical key held.
    uint8_t keyboard[256]{};
    constexpr int leftAlt = 226;
    constexpr uint32_t alt = 0x80a4;
    watch.pressed(alt, leftAlt);
    keyboard[leftAlt] = 1;
    for (uint32_t ms=0; ms<10000; ms+=200)
        assert(!watch.released(alt, false, ms, keyboard, 256));
    keyboard[leftAlt] = 0;
    assert(!watch.released(alt, false, 10000, keyboard, 256));
    keyboard[leftAlt] = 1;
    assert(!watch.released(alt, false, 10200, keyboard, 256));
    keyboard[leftAlt] = 0;
    assert(!watch.released(alt, true, 10400, keyboard, 256));
    assert(!watch.released(alt, false, 10600, keyboard, 256));
    assert(watch.released(alt, false, 10800, keyboard, 256));
    watch.forget(alt);
    assert(!watch.released(alt, false, 11000, keyboard, 256));

    for (unsigned mask=0; mask<16; ++mask) {
        assert(Glide::arrowGesture(mask&1, mask&2, mask&4, mask&8) == (mask==3));
    }
    for (int altMask=1; altMask<4; ++altMask) {
        bool down[256]{};
        down[0xa2] = true;
        down[0xa4] = altMask&1;
        down[0xa5] = altMask&2;
        Glide::DisplayLoop ring;
        auto sendHeld = [&](int vk, bool pressed) {
            assert(down[vk] != pressed);
            down[vk] = pressed;
            if (pressed && (vk==0x70 || vk==0x71))
                assert(down[0xa2] && (down[0xa4] || down[0xa5]) && down[0xa0]);
            if (pressed && (vk==0x25 || vk==0x27))
                assert(down[0xa2] && down[0x5b] && !down[0xa4] && !down[0xa5] && !down[0xa0]);
            return true;
        };
        for (unsigned i=1; i<=6; ++i) {
            assert(ring.select(ring.neighbor(1), false, i*500, sendHeld, true));
            assert(Glide::focusWithCtrlAlt(ring.current == 1 ? -1 : 1, altMask&1, altMask&2, sendHeld));
            assert(down[0xa2] && down[0xa4]==bool(altMask&1) && down[0xa5]==bool(altMask&2));
        }
        sendHeld(0xa2, false);
        for (int i=0; i<5; ++i) {
            sendHeld(0x32, true);
            assert((down[0xa4] || down[0xa5]) && !down[0xa2] && !down[0xa0]);
            sendHeld(0x32, false);
        }
    }

    // v7 regression: a missed key-up can leave both SDL and Moonlight
    // thinking an ordinary key is down indefinitely. Never force it up,
    // but keep manual navigation and both follow modes operational.
    for (int vk : {0x14, 0x1c, 0x20, 0x25, 0x32, 0x41, 0xba}) {
        Glide::NavigationKeys stuck;
        stuck.add(vk);
        assert(stuck.manualAllowed() && !stuck.chordHeld());
        assert(stuck.deferFollow(1399, 1000));
        assert(!stuck.deferFollow(1400, 1000));
        assert(!stuck.deferFollow(500, 0xfffffff0u));
        Glide::Follow flow;
        assert(flow.observe('l', 2, stuck.deferFollow(1050, 1000)) == 0);
        assert(flow.observe('l', 2, stuck.deferFollow(1400, 1000)) == 1);
        assert(flow.cause == Glide::Cause::Pointer);
        assert(flow.observe('R', 1, stuck.deferFollow(3000, 1000)) == 2);
        assert(flow.cause == Glide::Cause::Window);
        auto wheelShift = stuck;
        wheelShift.add(0xa0);
        assert(wheelShift.manualAllowed() && wheelShift.shifted());
        stuck.add(0xa4);
        assert(!stuck.manualAllowed() && stuck.deferFollow(30000, 1000));
        stuck.add(0xa2);
        assert(stuck.manualAllowed() && stuck.chordHeld());
        stuck.add(0x5b);
        assert(!stuck.manualAllowed());
    }

    Glide::Follow follow;
    assert(follow.observe('L', 1, false) == 0);
    assert(follow.observe('R', 1, false) == 2);
    assert(follow.cause == Glide::Cause::Window);
    assert(follow.observe('R', 2, false) == 0);
    assert(follow.observe('l', 2, false) == 1);
    assert(follow.cause == Glide::Cause::Pointer);
    assert(follow.observe('L', 1, false) == 0);
    assert(follow.observe('r', 1, true) == 0);
    assert(follow.observe('r', 1, false) == 2);
    assert(follow.observe('?', 1, false) == 0);
    // Ignore a repeated old target after a manual switch and coalesce
    // notifications during a drag or a rapid round trip.
    assert(follow.observe('r', 1, false) == 0);
    assert(follow.observe('L', 1, true) == 0);
    assert(follow.observe('R', 1, true) == 0);
    assert(follow.observe('L', 1, false) == 0);
    assert(follow.pending == 0);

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
    assert(Glide::switchDisplay(1, true, send));
    assert((events == std::vector<int>{0xa2,0xa4,0x70,-0x70,-0xa4,-0xa2}));
    events.clear();
    assert(Glide::switchDisplay(2, false, send));
    assert((events == std::vector<int>{0xa0,0xa2,0xa4,0x71,-0x71,-0xa4,-0xa2,-0xa0}));
    events.clear();
    assert(!Glide::switchDisplay(2, true, [&](int vk, bool down) {
        return vk != 0xa4 && send(vk,down);
    }));
    assert((events == std::vector<int>{0xa2,-0xa2}));

    Glide::Follow retry;
    Glide::DisplayLoop sendLoop;
    const int request = retry.observe('R', sendLoop.current, false);
    assert(request == 2);
    if (!sendLoop.select(request, false, 1000, [](int, bool){return false;})) retry.pending = request;
    assert(sendLoop.current == 1);
    assert(retry.observe('R', sendLoop.current, false) == 2);
    assert(sendLoop.select(request, false, 1250, send) && sendLoop.current == 2);
    assert(retry.observe('R', sendLoop.current, false) == 0);

    for (char code : {'A','B','C','a','b','c'}) {
        Glide::Follow autoFollow;
        assert(Glide::triple(code));
        const int output = (code >= 'a' ? code - 'a' : code - 'A') + 1;
        const int current = output == 1 ? 3 : 1;
        assert(autoFollow.observe(code, current, true) == 0);
        assert(autoFollow.observe(code, current, false) == output);
        assert(autoFollow.cause == (code >= 'a' ? Glide::Cause::Pointer : Glide::Cause::Window));
    }
    assert(!Glide::triple('L') && !Glide::triple('r') && !Glide::outputFor('D'));
    for (bool three : {false, true}) {
        for (int direction : {-1, 1}) {
            Glide::DisplayLoop loop;
            loop.three = three;
            int x = three ? 1 : 0;
            const int order[] = {3,1,2};
            const int count = three ? 3 : 2;
            for (unsigned i=0; i<12; ++i) {
                const int previous = x;
                x = (x + direction + count) % count;
                const int target = order[x + !three];
                events.clear();
                assert(loop.neighbor(direction) == target);
                assert(loop.select(target,true,1000+i*500,send));
                assert(loop.current == target && events.at(2) == 0x6f + target);
                assert(Glide::landingX(target,three) == (!three && target==1 ? 250 : 500));
                assert((Glide::issue(direction) > 0) == (direction > 0));
                const int distance = loop.position(target) - loop.position(order[previous + !three]);
                assert(distance == x - previous);
                assert(!loop.canRepeat(1419+i*500) && loop.canRepeat(1420+i*500));
            }
            assert(!loop.select(loop.neighbor(direction),true,8000,[](int,bool){return false;}));
            assert(loop.current == 1);
            loop.current = 3;
            loop.three = false;
            assert(loop.neighbor(1) == 1 && loop.neighbor(-1) == 2);
            assert(loop.select(2, false, 9000, send));
            assert(!loop.select(3, false, 9500, send));
        }
    }

    Glide::Follow pointer;
    assert(pointer.observe('C',1,false) == 3 && pointer.focused == 3);
    assert(pointer.observe('b',3,false) == 2 && pointer.focused == 3);
    for (int from : {3,1,2}) for (int to : {3,1,2}) for (bool chord : {false,true}) {
        Glide::NavigationKeys keys;
        keys.ctrl = keys.leftAlt = chord;
        keys.rightShift = !chord;
        int position = Glide::DisplayLoop::position(from);
        int moves = 0;
        bool down[256]{};
        down[0xa2] = down[0xa4] = chord;
        down[0xa1] = !chord;
        auto key = [&](int vk, bool pressed) {
            assert(down[vk] != pressed);
            down[vk] = pressed;
            if (pressed && (vk == 0x25 || vk == 0x27)) {
                assert(down[0xa2] && down[0x5b] && !down[0xa4] && !down[0xa1]);
                position += vk == 0x25 ? -1 : 1;
                ++moves;
            }
            return true;
        };
        assert(Glide::focusTarget(from,to,keys,key));
        assert(position == Glide::DisplayLoop::position(to));
        assert(moves == (from==to ? 0 : from+to==5 ? 2 : 1));
        assert(down[0xa2]==chord && down[0xa4]==chord && down[0xa1]!=chord && !down[0x5b]);
    }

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
            assert(Glide::switchDisplay(dir < 0 ? 1 : 2, shiftMask != 0, key));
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
