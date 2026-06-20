#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

#include "core/types.h"

namespace cpusim {

struct CacheConfig {
    std::size_t sizeKB = 32;
    std::size_t lineSize = 64;
    std::size_t ways = 4;
    std::size_t latency = 4;
};

struct CoreConfig {
    CoreMode mode = CoreMode::OutOfOrder;
    PredictorKind predictor = PredictorKind::GShare;
    std::size_t fetchWidth = 4;
    std::size_t decodeWidth = 4;
    std::size_t issueWidth = 4;
    std::size_t commitWidth = 4;
    std::size_t robSize = 96;
    std::size_t issueQueueSize = 48;
    std::size_t physicalRegisters = 256;
    std::size_t aluUnits = 2;
    std::size_t mulUnits = 1;
    std::size_t divUnits = 1;
    std::size_t lsuUnits = 1;
    std::size_t branchUnits = 1;
    std::size_t addLatency = 1;
    std::size_t mulLatency = 3;
    std::size_t divLatency = 10;
    std::size_t branchLatency = 1;
    std::size_t maxCycles = 100000;
    bool traceEnabled = false;
};

struct MemoryConfig {
    CacheConfig l1i {};
    CacheConfig l1d {};
    CacheConfig l2 {256, 64, 8, 12};
    std::size_t dramLatency = 100;
};

struct SimulatorConfig {
    CoreConfig core {};
    MemoryConfig memory {};
};

[[nodiscard]] inline SimulatorConfig defaultConfigForMode(CoreMode mode) {
    SimulatorConfig config;
    config.core.mode = mode;
    if (mode == CoreMode::InOrder) {
        config.core.predictor = PredictorKind::Bimodal;
        config.core.fetchWidth = 1;
        config.core.decodeWidth = 1;
        config.core.issueWidth = 1;
        config.core.commitWidth = 1;
        config.core.robSize = 32;
        config.core.issueQueueSize = 8;
        config.core.physicalRegisters = 96;
        config.core.aluUnits = 1;
        config.core.mulUnits = 1;
        config.core.divUnits = 1;
        config.core.lsuUnits = 1;
        config.core.branchUnits = 1;
    }
    return config;
}

[[nodiscard]] inline std::string predictorName(PredictorKind kind) {
    switch (kind) {
        case PredictorKind::StaticTaken:
            return "static_taken";
        case PredictorKind::StaticNotTaken:
            return "static_not_taken";
        case PredictorKind::Bimodal:
            return "bimodal";
        case PredictorKind::GShare:
            return "gshare";
    }
    return "unknown";
}

[[nodiscard]] inline std::string modeName(CoreMode mode) {
    return mode == CoreMode::InOrder ? "inorder" : "ooo";
}

}  // namespace cpusim
