#pragma once

#include <cstdint>
#include <unordered_map>

namespace Glide {
// Only consider keys already forwarded by this input session. Require two
// separate observations of an up state. Time alone never releases a key.
class ReleaseWatch {
public:
    bool released(uint32_t key, bool down, uint32_t now) {
        if (down) {
            forget(key);
            return false;
        }
        auto entry = m_UpSince.emplace(key, now);
        return !entry.second && now - entry.first->second >= 160;
    }

    void forget(uint32_t key) { m_UpSince.erase(key); }
    void reset() { m_UpSince.clear(); }

private:
    std::unordered_map<uint32_t, uint32_t> m_UpSince;
};
}
