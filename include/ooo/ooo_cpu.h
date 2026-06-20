#pragma once

#include <array>
#include <deque>
#include <filesystem>
#include <memory>
#include <optional>
#include <ostream>
#include <string>
#include <vector>

#include "branch/branch_predictor.h"
#include "core/config.h"
#include "core/stats.h"
#include "core/types.h"
#include "memory/memory_hierarchy.h"

namespace cpusim {

class OoOCpu {
  public:
    OoOCpu(SimulatorConfig config, Program program);

    Stats run();
    void setTraceStream(std::ostream* traceStream) { traceStream_ = traceStream; }
    [[nodiscard]] std::int64_t readArchitecturalRegister(int reg) const;
    [[nodiscard]] std::int64_t readMemory(std::uint64_t address) const;

  private:
    enum class UnitKind {
        Alu,
        Mul,
        Div,
        Lsu,
        Branch
    };

    struct FetchedInstruction {
        Instruction instruction;
        bool predictedTaken = false;
        std::size_t predictedTarget = 0;
        std::uint32_t predictorCheckpoint = 0;
    };

    struct RobEntry {
        std::uint64_t id = 0;
        FetchedInstruction fetched {};
        bool hasDestination = false;
        int destinationArch = -1;
        int destinationPhys = -1;
        int oldPhys = -1;
        int src1Phys = -1;
        int src2Phys = -1;
        bool issued = false;
        bool executing = false;
        bool done = false;
        bool halted = false;
        std::int64_t result = 0;
        std::uint64_t memoryAddress = 0;
        std::int64_t storeValue = 0;
        std::vector<int> renameCheckpoint;
        std::deque<int> freeListCheckpoint;
    };

    struct IssueEntry {
        std::uint64_t robId = 0;
        Instruction instruction {};
        int src1Phys = -1;
        int src2Phys = -1;
        int destPhys = -1;
    };

    struct ExecutionSlot {
        bool busy = false;
        UnitKind kind = UnitKind::Alu;
        std::uint64_t robId = 0;
        std::size_t remaining = 0;
    };

    struct PhysicalRegister {
        std::int64_t value = 0;
        bool ready = true;
    };

    Stats runLoop();
    void commit();
    void advanceExecution();
    void issue();
    void dispatch();
    void fetch();
    void traceCycleSummary() const;
    void markBusyUnitStats() noexcept;
    void flushYounger(std::uint64_t robId, std::size_t nextPc, const std::vector<int>& renameCheckpoint,
                      const std::deque<int>& freeListCheckpoint);
    bool canDispatch() const noexcept;
    bool isSourceReady(int physReg) const noexcept;
    std::int64_t readPhys(int physReg) const noexcept;
    int allocatePhysicalRegister();
    void freePhysicalRegister(int physReg);
    RobEntry* findRobEntry(std::uint64_t robId);
    const RobEntry* findRobEntry(std::uint64_t robId) const;
    std::optional<std::size_t> findAvailableUnit(UnitKind kind) const;
    [[nodiscard]] UnitKind unitFor(const Instruction& instruction) const noexcept;
    [[nodiscard]] std::size_t baseLatencyFor(const Instruction& instruction) const noexcept;
    [[nodiscard]] bool hasOlderPendingMemory(std::uint64_t robId) const;
    [[nodiscard]] bool isReadyToIssue(const IssueEntry& entry) const;
    void completeInstruction(RobEntry& entry);
    void writeResult(RobEntry& entry, std::int64_t value);
    void resetArchitecturalZero() noexcept;
    std::string formatInstruction(const Instruction& instruction) const;

    SimulatorConfig config_;
    Program program_;
    Stats stats_ {};
    MemoryHierarchy memory_;
    std::unique_ptr<BranchPredictor> predictor_;
    std::deque<FetchedInstruction> decodeQueue_;
    std::deque<RobEntry> rob_;
    std::vector<IssueEntry> issueQueue_;
    std::vector<ExecutionSlot> executionUnits_;
    std::vector<PhysicalRegister> physicalRegisters_;
    std::array<int, 32> committedMap_ {};
    std::vector<int> renameMap_;
    std::deque<int> freeList_;
    std::uint64_t nextRobId_ = 1;
    std::size_t fetchPc_ = 0;
    std::size_t fetchCooldown_ = 0;
    bool stopFetching_ = false;
    bool haltCommitted_ = false;
    std::ostream* traceStream_ = nullptr;
};

}  // namespace cpusim
