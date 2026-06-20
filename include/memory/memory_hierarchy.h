#pragma once

#include <cstdint>
#include <unordered_map>

#include "memory/cache.h"

namespace cpusim {

struct MemoryAccessResult {
    std::size_t latency = 0;
    std::int64_t value = 0;
};

class MemoryHierarchy {
  public:
    explicit MemoryHierarchy(MemoryConfig config);

    MemoryAccessResult fetchInstruction(std::uint64_t address, std::uint64_t cycle, Stats& stats);
    MemoryAccessResult load(std::uint64_t address, std::uint64_t cycle, Stats& stats);
    MemoryAccessResult storeProbe(std::uint64_t address, std::uint64_t cycle, Stats& stats);
    void commitStore(std::uint64_t address, std::int64_t value);
    void seedMemory(const std::unordered_map<std::uint64_t, std::int64_t>& contents);
    [[nodiscard]] std::int64_t peek(std::uint64_t address) const;

  private:
    [[nodiscard]] std::size_t accessSharedCache(std::uint64_t address, std::uint64_t cycle, bool dirty,
                                                CacheStats& l1Stats, Stats& stats, SetAssociativeCache& l1);

    MemoryConfig config_;
    SetAssociativeCache l1i_;
    SetAssociativeCache l1d_;
    SetAssociativeCache l2_;
    std::unordered_map<std::uint64_t, std::int64_t> storage_;
};

}  // namespace cpusim
