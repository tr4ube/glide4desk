#pragma once

#include <cstdint>
#include <unordered_map>

namespace Glide {
// Bound each grave/tilde text stroke to one down/up pair. Only local
// repeats may generate more pairs. Shortcuts keep native hold semantics.
struct GraveTap {
    bool typing = false;
    bool pendingUp = false;

    template<typename Send>
    bool flush(Send send) {
        if (pendingUp && send(false)) pendingUp = false;
        return !pendingUp;
    }

    template<typename Send>
    bool handle(bool down, bool repeat, bool shortcut, Send send) {
        if (!flush(send)) {
            if (!down) typing = false;
            return true;
        }
        if (!down) {
            const bool consumed = typing;
            typing = false;
            return consumed;
        }
        if (!repeat) typing = !shortcut;
        if (!typing) return false;
        if (!shortcut && send(true)) {
            pendingUp = true;
            flush(send);
        }
        return true;
    }
};

// Only consider keys already forwarded by this input session. Require two
// separate observations of an up state. Time alone never releases a key.
class ReleaseWatch {
public:
    void pressed(uint32_t key, int scan) {
        m_Scans[key] = scan;
        m_UpSince.erase(key);
    }

    bool released(uint32_t key, bool down, uint32_t now,
                  const uint8_t* keyboard = nullptr, int count = 0) {
        const auto scan = m_Scans.find(key);
        if (keyboard && (scan == m_Scans.end() || scan->second <= 0 ||
                         scan->second >= count || keyboard[scan->second])) {
            m_UpSince.erase(key);
            return false;
        }
        if (down) {
            m_UpSince.erase(key);
            return false;
        }
        auto entry = m_UpSince.emplace(key, now);
        return !entry.second && now - entry.first->second >= 160;
    }

    void forget(uint32_t key) { m_UpSince.erase(key); m_Scans.erase(key); }
    void reset() { m_UpSince.clear(); m_Scans.clear(); }

private:
    std::unordered_map<uint32_t, int> m_Scans;
    std::unordered_map<uint32_t, uint32_t> m_UpSince;
};
}
