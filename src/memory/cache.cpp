#include "memory/cache.h"

#include <algorithm>
#include <stdexcept>

namespace cpusim {

SetAssociativeCache::SetAssociativeCache(CacheConfig config) : config_(config) {
    if (config_.lineSize == 0 || config_.ways == 0 || config_.sizeKB == 0) {
        throw std::runtime_error("invalid cache configuration");
    }
    const std::size_t totalBytes = config_.sizeKB * 1024;
    const std::size_t lineCount = totalBytes / config_.lineSize;
    numSets_ = std::max<std::size_t>(1, lineCount / config_.ways);
    sets_.assign(numSets_, std::vector<Line>(config_.ways));
}

SetAssociativeCache::AccessLocation SetAssociativeCache::locate(std::uint64_t address) const {
    const auto blockAddress = address / config_.lineSize;
    return AccessLocation {
        static_cast<std::size_t>(blockAddress % numSets_),
        blockAddress / numSets_
    };
}

bool SetAssociativeCache::access(std::uint64_t address, std::uint64_t cycle, bool markDirty) {
    const auto location = locate(address);
    auto& set = sets_[location.setIndex];
    for (auto& line : set) {
        if (line.valid && line.tag == location.tag) {
            line.lastUsed = cycle;
            line.dirty = line.dirty || markDirty;
            return true;
        }
    }
    return false;
}

void SetAssociativeCache::insert(std::uint64_t address, std::uint64_t cycle, bool dirty) {
    const auto location = locate(address);
    auto& set = sets_[location.setIndex];
    auto victim = std::min_element(set.begin(), set.end(), [](const Line& left, const Line& right) {
        if (!left.valid) {
            return true;
        }
        if (!right.valid) {
            return false;
        }
        return left.lastUsed < right.lastUsed;
    });
    victim->valid = true;
    victim->dirty = dirty;
    victim->tag = location.tag;
    victim->lastUsed = cycle;
}

}  // namespace cpusim
