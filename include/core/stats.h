#pragma once

#include <cstdint>
#include <ostream>
#include <string>

#include "core/config.h"

namespace cpusim {

struct CacheStats {
    std::uint64_t accesses = 0;
    std::uint64_t hits = 0;
    std::uint64_t misses = 0;
};

struct Stats {
    std::uint64_t cycles = 0;
    std::uint64_t retiredInstructions = 0;
    std::uint64_t fetchedInstructions = 0;
    std::uint64_t decodedInstructions = 0;
    std::uint64_t dispatchedInstructions = 0;
    std::uint64_t issuedInstructions = 0;
    std::uint64_t committedInstructions = 0;
    std::uint64_t branchInstructions = 0;
    std::uint64_t branchMispredictions = 0;
    std::uint64_t stallCycles = 0;
    std::uint64_t fetchStallCycles = 0;
    std::uint64_t robFullCycles = 0;
    std::uint64_t issueQueueFullCycles = 0;
    std::uint64_t noIssueCycles = 0;
    std::uint64_t flushes = 0;
    std::uint64_t forwardedValues = 0;
    std::uint64_t memoryStallCycles = 0;
    std::uint64_t totalRobOccupancy = 0;
    std::uint64_t totalIssueQueueOccupancy = 0;
    std::uint64_t aluBusyCycles = 0;
    std::uint64_t mulBusyCycles = 0;
    std::uint64_t divBusyCycles = 0;
    std::uint64_t lsuBusyCycles = 0;
    std::uint64_t branchBusyCycles = 0;
    CacheStats l1i {};
    CacheStats l1d {};
    CacheStats l2 {};
    std::uint64_t dramAccesses = 0;
    std::uint64_t totalMemoryAccessLatency = 0;

    [[nodiscard]] double ipc() const noexcept;
    [[nodiscard]] double cpi() const noexcept;
    [[nodiscard]] double branchAccuracy() const noexcept;
    [[nodiscard]] double mpki() const noexcept;
    [[nodiscard]] double averageRobOccupancy() const noexcept;
    [[nodiscard]] double averageIssueQueueOccupancy() const noexcept;
    [[nodiscard]] double amat() const noexcept;
};

class StatsWriter {
  public:
    static void writeText(std::ostream& os, const Stats& stats, const SimulatorConfig& config);
    static std::string toJson(const Stats& stats, const SimulatorConfig& config);
};

}  // namespace cpusim
