#include "branch/branch_predictor.h"

#include <algorithm>
#include <vector>

namespace cpusim {
namespace {

class StaticPredictor final : public BranchPredictor {
  public:
    explicit StaticPredictor(bool taken) : taken_(taken) {}

    bool predict(std::uint64_t) const override { return taken_; }
    std::uint32_t checkpoint() const override { return 0; }
    void speculate(bool) override {}
    void resolve(std::uint64_t, bool, std::uint32_t) override {}

  private:
    bool taken_;
};

class BimodalPredictor final : public BranchPredictor {
  public:
    explicit BimodalPredictor(std::size_t entries) : counters_(entries, 1) {}

    bool predict(std::uint64_t pc) const override {
        return counters_[index(pc)] >= 2;
    }

    std::uint32_t checkpoint() const override { return 0; }

    void speculate(bool) override {}

    void resolve(std::uint64_t pc, bool taken, std::uint32_t) override {
        auto& counter = counters_[index(pc)];
        if (taken) {
            counter = std::min(counter + 1, 3);
        } else {
            counter = std::max(counter - 1, 0);
        }
    }

  private:
    [[nodiscard]] std::size_t index(std::uint64_t pc) const noexcept {
        return static_cast<std::size_t>((pc >> 2U) % counters_.size());
    }

    std::vector<int> counters_;
};

class GSharePredictor final : public BranchPredictor {
  public:
    explicit GSharePredictor(std::size_t entries)
        : mask_(static_cast<std::uint32_t>(entries - 1U)), counters_(entries, 1) {}

    bool predict(std::uint64_t pc) const override {
        return counters_[index(pc, history_)] >= 2;
    }

    std::uint32_t checkpoint() const override { return history_; }

    void speculate(bool taken) override {
        history_ = ((history_ << 1U) | static_cast<std::uint32_t>(taken ? 1U : 0U)) & mask_;
    }

    void resolve(std::uint64_t pc, bool taken, std::uint32_t checkpoint) override {
        auto& counter = counters_[index(pc, checkpoint)];
        if (taken) {
            counter = std::min(counter + 1, 3);
        } else {
            counter = std::max(counter - 1, 0);
        }
        history_ = ((checkpoint << 1U) | static_cast<std::uint32_t>(taken ? 1U : 0U)) & mask_;
    }

  private:
    [[nodiscard]] std::size_t index(std::uint64_t pc, std::uint32_t history) const noexcept {
        return static_cast<std::size_t>(((pc >> 2U) ^ history) & mask_);
    }

    std::uint32_t mask_ = 0;
    std::uint32_t history_ = 0;
    std::vector<int> counters_;
};

}  // namespace

std::unique_ptr<BranchPredictor> makeBranchPredictor(PredictorKind kind, std::size_t entries) {
    switch (kind) {
        case PredictorKind::StaticTaken:
            return std::make_unique<StaticPredictor>(true);
        case PredictorKind::StaticNotTaken:
            return std::make_unique<StaticPredictor>(false);
        case PredictorKind::Bimodal:
            return std::make_unique<BimodalPredictor>(entries);
        case PredictorKind::GShare:
            return std::make_unique<GSharePredictor>(entries);
    }
    return std::make_unique<StaticPredictor>(false);
}

}  // namespace cpusim
