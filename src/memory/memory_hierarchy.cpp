#include "memory/memory_hierarchy.h"

namespace cpusim {

MemoryHierarchy::MemoryHierarchy(MemoryConfig config)
    : config_(config), l1i_(config_.l1i), l1d_(config_.l1d), l2_(config_.l2) {}

std::size_t MemoryHierarchy::accessSharedCache(std::uint64_t address, std::uint64_t cycle, bool dirty,
                                               CacheStats& l1Stats, Stats& stats, SetAssociativeCache& l1) {
    l1Stats.accesses++;
    if (l1.access(address, cycle, dirty)) {
        l1Stats.hits++;
        stats.totalMemoryAccessLatency += l1.latency();
        return l1.latency();
    }

    l1Stats.misses++;
    stats.l2.accesses++;
    if (l2_.access(address, cycle, false)) {
        stats.l2.hits++;
        l1.insert(address, cycle, dirty);
        const auto latency = l1.latency() + l2_.latency();
        stats.totalMemoryAccessLatency += latency;
        return latency;
    }

    stats.l2.misses++;
    stats.dramAccesses++;
    l2_.insert(address, cycle, false);
    l1.insert(address, cycle, dirty);
    const auto latency = l1.latency() + l2_.latency() + config_.dramLatency;
    stats.totalMemoryAccessLatency += latency;
    return latency;
}

MemoryAccessResult MemoryHierarchy::fetchInstruction(std::uint64_t address, std::uint64_t cycle, Stats& stats) {
    return MemoryAccessResult {accessSharedCache(address, cycle, false, stats.l1i, stats, l1i_), 0};
}

MemoryAccessResult MemoryHierarchy::load(std::uint64_t address, std::uint64_t cycle, Stats& stats) {
    const auto latency = accessSharedCache(address, cycle, false, stats.l1d, stats, l1d_);
    auto it = storage_.find(address);
    const auto value = it == storage_.end() ? 0 : it->second;
    return MemoryAccessResult {latency, value};
}

MemoryAccessResult MemoryHierarchy::storeProbe(std::uint64_t address, std::uint64_t cycle, Stats& stats) {
    return MemoryAccessResult {accessSharedCache(address, cycle, true, stats.l1d, stats, l1d_), 0};
}

void MemoryHierarchy::commitStore(std::uint64_t address, std::int64_t value) {
    storage_[address] = value;
}

void MemoryHierarchy::seedMemory(const std::unordered_map<std::uint64_t, std::int64_t>& contents) {
    storage_ = contents;
}

std::int64_t MemoryHierarchy::peek(std::uint64_t address) const {
    const auto it = storage_.find(address);
    return it == storage_.end() ? 0 : it->second;
}

}  // namespace cpusim
