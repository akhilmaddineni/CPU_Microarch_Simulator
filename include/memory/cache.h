#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/config.h"
#include "core/stats.h"

namespace cpusim {

class SetAssociativeCache {
  public:
    explicit SetAssociativeCache(CacheConfig config);

    [[nodiscard]] bool access(std::uint64_t address, std::uint64_t cycle, bool markDirty);
    void insert(std::uint64_t address, std::uint64_t cycle, bool dirty);
    [[nodiscard]] std::size_t latency() const noexcept { return config_.latency; }
    [[nodiscard]] const CacheConfig& config() const noexcept { return config_; }

  private:
    struct Line {
        bool valid = false;
        bool dirty = false;
        std::uint64_t tag = 0;
        std::uint64_t lastUsed = 0;
    };

    struct AccessLocation {
        std::size_t setIndex = 0;
        std::uint64_t tag = 0;
    };

    [[nodiscard]] AccessLocation locate(std::uint64_t address) const;

    CacheConfig config_;
    std::size_t numSets_ = 1;
    std::vector<std::vector<Line>> sets_;
};

}  // namespace cpusim
