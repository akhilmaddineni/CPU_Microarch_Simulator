#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>

#include "core/types.h"

namespace cpusim {

class BranchPredictor {
  public:
    virtual ~BranchPredictor() = default;

    [[nodiscard]] virtual bool predict(std::uint64_t pc) const = 0;
    [[nodiscard]] virtual std::uint32_t checkpoint() const = 0;
    virtual void speculate(bool taken) = 0;
    virtual void resolve(std::uint64_t pc, bool taken, std::uint32_t checkpoint) = 0;
};

std::unique_ptr<BranchPredictor> makeBranchPredictor(PredictorKind kind, std::size_t entries = 1024);

}  // namespace cpusim
