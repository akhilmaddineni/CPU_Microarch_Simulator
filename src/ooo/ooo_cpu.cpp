#include "ooo/ooo_cpu.h"

#include <algorithm>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace cpusim {

OoOCpu::OoOCpu(SimulatorConfig config, Program program)
    : config_(std::move(config)),
      program_(std::move(program)),
      memory_(config_.memory),
      predictor_(makeBranchPredictor(config_.core.predictor)) {
    memory_.seedMemory(program_.initialMemory);

    renameMap_.resize(32);
    for (int reg = 0; reg < 32; ++reg) {
        renameMap_[static_cast<std::size_t>(reg)] = reg;
        committedMap_[static_cast<std::size_t>(reg)] = reg;
    }

    physicalRegisters_.resize(config_.core.physicalRegisters);
    for (std::size_t reg = 0; reg < 32; ++reg) {
        physicalRegisters_[reg].value = program_.initialRegisters[reg];
        physicalRegisters_[reg].ready = true;
    }
    for (std::size_t reg = 32; reg < physicalRegisters_.size(); ++reg) {
        physicalRegisters_[reg].value = 0;
        physicalRegisters_[reg].ready = true;
        freeList_.push_back(static_cast<int>(reg));
    }

    for (std::size_t i = 0; i < config_.core.aluUnits; ++i) {
        executionUnits_.push_back(ExecutionSlot {false, UnitKind::Alu, 0, 0});
    }
    for (std::size_t i = 0; i < config_.core.mulUnits; ++i) {
        executionUnits_.push_back(ExecutionSlot {false, UnitKind::Mul, 0, 0});
    }
    for (std::size_t i = 0; i < config_.core.divUnits; ++i) {
        executionUnits_.push_back(ExecutionSlot {false, UnitKind::Div, 0, 0});
    }
    for (std::size_t i = 0; i < config_.core.lsuUnits; ++i) {
        executionUnits_.push_back(ExecutionSlot {false, UnitKind::Lsu, 0, 0});
    }
    for (std::size_t i = 0; i < config_.core.branchUnits; ++i) {
        executionUnits_.push_back(ExecutionSlot {false, UnitKind::Branch, 0, 0});
    }
}

Stats OoOCpu::run() {
    return runLoop();
}

std::int64_t OoOCpu::readArchitecturalRegister(int reg) const {
    if (reg < 0 || reg >= 32) {
        throw std::runtime_error("architectural register out of range");
    }
    if (reg == 0) {
        return 0;
    }
    const int phys = committedMap_[static_cast<std::size_t>(reg)];
    return physicalRegisters_[static_cast<std::size_t>(phys)].value;
}

std::int64_t OoOCpu::readMemory(std::uint64_t address) const {
    return memory_.peek(address);
}

Stats OoOCpu::runLoop() {
    while (!haltCommitted_ && stats_.cycles < config_.core.maxCycles) {
        stats_.cycles++;
        stats_.totalRobOccupancy += rob_.size();
        stats_.totalIssueQueueOccupancy += issueQueue_.size();

        commit();
        advanceExecution();
        issue();
        dispatch();
        fetch();
        markBusyUnitStats();
        resetArchitecturalZero();

        if (traceStream_ != nullptr && config_.core.traceEnabled) {
            traceCycleSummary();
        }

        if (!rob_.empty() || !issueQueue_.empty() || !decodeQueue_.empty() || !stopFetching_) {
            // still active
        } else {
            break;
        }
    }

    if (!haltCommitted_ && stats_.cycles >= config_.core.maxCycles) {
        throw std::runtime_error("simulation exceeded max cycle budget");
    }
    return stats_;
}

void OoOCpu::commit() {
    std::size_t committed = 0;
    while (committed < config_.core.commitWidth && !rob_.empty()) {
        auto& entry = rob_.front();
        if (!entry.done) {
            break;
        }

        if (entry.fetched.instruction.isStore()) {
            memory_.commitStore(entry.memoryAddress, entry.storeValue);
        }

        if (entry.hasDestination && entry.destinationArch > 0) {
            committedMap_[static_cast<std::size_t>(entry.destinationArch)] = entry.destinationPhys;
            freePhysicalRegister(entry.oldPhys);
        }

        if (entry.fetched.instruction.isTerminal()) {
            haltCommitted_ = true;
        }

        stats_.committedInstructions++;
        stats_.retiredInstructions++;
        rob_.pop_front();
        committed++;
    }
}

void OoOCpu::advanceExecution() {
    for (auto& slot : executionUnits_) {
        if (!slot.busy) {
            continue;
        }
        if (slot.remaining > 0) {
            slot.remaining--;
        }
        if (slot.remaining == 0) {
            auto* entry = findRobEntry(slot.robId);
            if (entry != nullptr) {
                completeInstruction(*entry);
            }
            slot.busy = false;
        }
    }
}

void OoOCpu::issue() {
    if (issueQueue_.empty()) {
        stats_.noIssueCycles++;
        return;
    }

    std::vector<std::size_t> ready;
    ready.reserve(issueQueue_.size());
    for (std::size_t i = 0; i < issueQueue_.size(); ++i) {
        if (isReadyToIssue(issueQueue_[i])) {
            ready.push_back(i);
        }
    }

    std::sort(ready.begin(), ready.end(), [&](std::size_t left, std::size_t right) {
        return issueQueue_[left].robId < issueQueue_[right].robId;
    });

    std::size_t issued = 0;
    const std::size_t issueBudget = config_.core.mode == CoreMode::InOrder ? 1 : config_.core.issueWidth;

    for (const auto index : ready) {
        if (issued >= issueBudget) {
            break;
        }

        auto& candidate = issueQueue_[index];
        auto* entry = findRobEntry(candidate.robId);
        if (entry == nullptr || entry->issued || entry->executing || entry->done) {
            continue;
        }

        if (config_.core.mode == CoreMode::InOrder) {
            const auto oldestOutstanding = std::find_if(rob_.begin(), rob_.end(), [](const RobEntry& robEntry) {
                return !robEntry.done;
            });
            if (oldestOutstanding == rob_.end() || oldestOutstanding->id != candidate.robId) {
                continue;
            }
        }

        const auto kind = unitFor(candidate.instruction);
        const auto slotIndex = findAvailableUnit(kind);
        if (!slotIndex.has_value()) {
            continue;
        }

        if (candidate.instruction.isMemory() && hasOlderPendingMemory(candidate.robId)) {
            continue;
        }

        auto latency = baseLatencyFor(candidate.instruction);
        if (candidate.instruction.isLoad()) {
            const auto address = static_cast<std::uint64_t>(readPhys(candidate.src1Phys) + candidate.instruction.imm);
            const auto result = memory_.load(address, stats_.cycles, stats_);
            latency = result.latency;
            entry->memoryAddress = address;
            entry->result = result.value;
            stats_.memoryStallCycles += latency > 1 ? latency - 1 : 0;
        } else if (candidate.instruction.isStore()) {
            const auto address = static_cast<std::uint64_t>(readPhys(candidate.src1Phys) + candidate.instruction.imm);
            const auto result = memory_.storeProbe(address, stats_.cycles, stats_);
            latency = result.latency;
            entry->memoryAddress = address;
            entry->storeValue = readPhys(candidate.src2Phys);
            stats_.memoryStallCycles += latency > 1 ? latency - 1 : 0;
        }

        executionUnits_[*slotIndex].busy = true;
        executionUnits_[*slotIndex].robId = candidate.robId;
        executionUnits_[*slotIndex].remaining = latency;
        entry->issued = true;
        entry->executing = true;
        stats_.issuedInstructions++;
        issued++;
    }

    if (issued == 0) {
        stats_.noIssueCycles++;
    }
}

void OoOCpu::dispatch() {
    std::size_t dispatched = 0;
    while (dispatched < config_.core.decodeWidth && !decodeQueue_.empty()) {
        if (rob_.size() >= config_.core.robSize) {
            stats_.stallCycles++;
            stats_.robFullCycles++;
            break;
        }
        if (issueQueue_.size() >= config_.core.issueQueueSize) {
            stats_.stallCycles++;
            stats_.issueQueueFullCycles++;
            break;
        }

        auto fetched = decodeQueue_.front();
        decodeQueue_.pop_front();

        RobEntry entry;
        entry.id = nextRobId_++;
        entry.fetched = fetched;
        entry.halted = fetched.instruction.isTerminal();
        const int src1Phys =
            fetched.instruction.usesRs1() ? renameMap_[static_cast<std::size_t>(fetched.instruction.rs1)] : -1;
        const int src2Phys =
            fetched.instruction.usesRs2() ? renameMap_[static_cast<std::size_t>(fetched.instruction.rs2)] : -1;

        if (fetched.instruction.writesRegister() && fetched.instruction.rd > 0) {
            entry.hasDestination = true;
            entry.destinationArch = fetched.instruction.rd;
            entry.oldPhys = renameMap_[static_cast<std::size_t>(fetched.instruction.rd)];
            entry.destinationPhys = allocatePhysicalRegister();
            renameMap_[static_cast<std::size_t>(fetched.instruction.rd)] = entry.destinationPhys;
            physicalRegisters_[static_cast<std::size_t>(entry.destinationPhys)].ready = false;
        }

        if (fetched.instruction.isBranch()) {
            entry.renameCheckpoint = renameMap_;
            entry.freeListCheckpoint = freeList_;
        }

        entry.src1Phys = src1Phys;
        entry.src2Phys = src2Phys;

        rob_.push_back(entry);
        issueQueue_.push_back(IssueEntry {
            entry.id,
            fetched.instruction,
            src1Phys,
            src2Phys,
            entry.destinationPhys
        });

        stats_.decodedInstructions++;
        stats_.dispatchedInstructions++;
        dispatched++;
    }
}

void OoOCpu::fetch() {
    if (stopFetching_) {
        return;
    }
    if (fetchCooldown_ > 0) {
        fetchCooldown_--;
        stats_.stallCycles++;
        stats_.fetchStallCycles++;
        return;
    }
    if (fetchPc_ >= program_.instructions.size()) {
        stopFetching_ = true;
        return;
    }

    std::size_t fetchedCount = 0;
    const auto fetchBudget = config_.core.mode == CoreMode::InOrder ? 1 : config_.core.fetchWidth;

    while (fetchedCount < fetchBudget && fetchPc_ < program_.instructions.size()) {
        const auto& instruction = program_.instructions[fetchPc_];
        const auto fetchResult = memory_.fetchInstruction(instruction.pc, stats_.cycles, stats_);
        fetchCooldown_ = fetchResult.latency > 0 ? fetchResult.latency - 1 : 0;

        FetchedInstruction fetched;
        fetched.instruction = instruction;

        if (instruction.isConditionalBranch()) {
            fetched.predictorCheckpoint = predictor_->checkpoint();
            fetched.predictedTaken = predictor_->predict(instruction.pc);
            fetched.predictedTarget = fetched.predictedTaken ? instruction.target : instruction.index + 1;
            predictor_->speculate(fetched.predictedTaken);
        } else if (instruction.op == Opcode::JMP) {
            fetched.predictedTaken = true;
            fetched.predictedTarget = instruction.target;
        } else {
            fetched.predictedTarget = instruction.index + 1;
        }

        decodeQueue_.push_back(fetched);
        stats_.fetchedInstructions++;
        fetchedCount++;

        if (instruction.isConditionalBranch()) {
            fetchPc_ = fetched.predictedTarget;
            break;
        }
        if (instruction.op == Opcode::JMP) {
            fetchPc_ = instruction.target;
            break;
        }
        if (instruction.isTerminal()) {
            stopFetching_ = true;
            break;
        }

        fetchPc_++;
    }
}

void OoOCpu::traceCycleSummary() const {
    if (traceStream_ == nullptr) {
        return;
    }
    *traceStream_ << "cycle " << stats_.cycles << ": "
                 << "decode=" << decodeQueue_.size() << " "
                 << "rob=" << rob_.size() << " "
                 << "iq=" << issueQueue_.size() << " "
                 << "pc=" << fetchPc_ << '\n';
}

void OoOCpu::markBusyUnitStats() noexcept {
    for (const auto& slot : executionUnits_) {
        if (!slot.busy) {
            continue;
        }
        switch (slot.kind) {
            case UnitKind::Alu:
                stats_.aluBusyCycles++;
                break;
            case UnitKind::Mul:
                stats_.mulBusyCycles++;
                break;
            case UnitKind::Div:
                stats_.divBusyCycles++;
                break;
            case UnitKind::Lsu:
                stats_.lsuBusyCycles++;
                break;
            case UnitKind::Branch:
                stats_.branchBusyCycles++;
                break;
        }
    }
}

void OoOCpu::flushYounger(std::uint64_t robId, std::size_t nextPc, const std::vector<int>& renameCheckpoint,
                          const std::deque<int>& freeListCheckpoint) {
    stats_.flushes++;
    decodeQueue_.clear();
    fetchPc_ = nextPc;
    fetchCooldown_ = 0;
    stopFetching_ = false;
    renameMap_ = renameCheckpoint;
    freeList_ = freeListCheckpoint;

    issueQueue_.erase(std::remove_if(issueQueue_.begin(), issueQueue_.end(), [&](const IssueEntry& entry) {
        return entry.robId > robId;
    }), issueQueue_.end());

    for (auto& slot : executionUnits_) {
        if (slot.busy && slot.robId > robId) {
            slot.busy = false;
        }
    }

    while (!rob_.empty() && rob_.back().id > robId) {
        rob_.pop_back();
    }
}

bool OoOCpu::canDispatch() const noexcept {
    return rob_.size() < config_.core.robSize && issueQueue_.size() < config_.core.issueQueueSize;
}

bool OoOCpu::isSourceReady(int physReg) const noexcept {
    if (physReg < 0) {
        return true;
    }
    return physicalRegisters_[static_cast<std::size_t>(physReg)].ready;
}

std::int64_t OoOCpu::readPhys(int physReg) const noexcept {
    return physReg < 0 ? 0 : physicalRegisters_[static_cast<std::size_t>(physReg)].value;
}

int OoOCpu::allocatePhysicalRegister() {
    if (freeList_.empty()) {
        throw std::runtime_error("out of physical registers");
    }
    const int reg = freeList_.front();
    freeList_.pop_front();
    return reg;
}

void OoOCpu::freePhysicalRegister(int physReg) {
    if (physReg >= 32) {
        freeList_.push_back(physReg);
    }
}

OoOCpu::RobEntry* OoOCpu::findRobEntry(std::uint64_t robId) {
    const auto it = std::find_if(rob_.begin(), rob_.end(), [&](const RobEntry& entry) {
        return entry.id == robId;
    });
    return it == rob_.end() ? nullptr : &(*it);
}

const OoOCpu::RobEntry* OoOCpu::findRobEntry(std::uint64_t robId) const {
    const auto it = std::find_if(rob_.begin(), rob_.end(), [&](const RobEntry& entry) {
        return entry.id == robId;
    });
    return it == rob_.end() ? nullptr : &(*it);
}

std::optional<std::size_t> OoOCpu::findAvailableUnit(UnitKind kind) const {
    for (std::size_t i = 0; i < executionUnits_.size(); ++i) {
        if (!executionUnits_[i].busy && executionUnits_[i].kind == kind) {
            return i;
        }
    }
    return std::nullopt;
}

OoOCpu::UnitKind OoOCpu::unitFor(const Instruction& instruction) const noexcept {
    switch (instruction.op) {
        case Opcode::MUL:
            return UnitKind::Mul;
        case Opcode::DIV:
            return UnitKind::Div;
        case Opcode::LOAD:
        case Opcode::STORE:
            return UnitKind::Lsu;
        case Opcode::BEQ:
        case Opcode::BNE:
        case Opcode::BLT:
        case Opcode::JMP:
            return UnitKind::Branch;
        default:
            return UnitKind::Alu;
    }
}

std::size_t OoOCpu::baseLatencyFor(const Instruction& instruction) const noexcept {
    switch (instruction.op) {
        case Opcode::MUL:
            return config_.core.mulLatency;
        case Opcode::DIV:
            return config_.core.divLatency;
        case Opcode::BEQ:
        case Opcode::BNE:
        case Opcode::BLT:
        case Opcode::JMP:
            return config_.core.branchLatency;
        default:
            return config_.core.addLatency;
    }
}

bool OoOCpu::hasOlderPendingMemory(std::uint64_t robId) const {
    for (const auto& entry : rob_) {
        if (entry.id >= robId) {
            break;
        }
        // Keep memory ordering conservative until store-to-load forwarding or
        // memory disambiguation is implemented.
        if (entry.fetched.instruction.isMemory()) {
            return true;
        }
    }
    return false;
}

bool OoOCpu::isReadyToIssue(const IssueEntry& entry) const {
    return isSourceReady(entry.src1Phys) && isSourceReady(entry.src2Phys);
}

void OoOCpu::completeInstruction(RobEntry& entry) {
    const auto& instruction = entry.fetched.instruction;
    const auto left = readPhys(entry.src1Phys);
    const auto right = readPhys(entry.src2Phys);

    switch (instruction.op) {
        case Opcode::NOP:
            entry.done = true;
            break;
        case Opcode::ADD:
            writeResult(entry, left + right);
            break;
        case Opcode::ADDI:
            writeResult(entry, left + instruction.imm);
            break;
        case Opcode::SUB:
            writeResult(entry, left - right);
            break;
        case Opcode::MUL:
            writeResult(entry, left * right);
            break;
        case Opcode::DIV:
            writeResult(entry, right == 0 ? 0 : left / right);
            break;
        case Opcode::LOAD:
            writeResult(entry, entry.result);
            break;
        case Opcode::STORE:
            entry.done = true;
            break;
        case Opcode::BEQ:
        case Opcode::BNE:
        case Opcode::BLT: {
            bool taken = false;
            if (instruction.op == Opcode::BEQ) {
                taken = left == right;
            } else if (instruction.op == Opcode::BNE) {
                taken = left != right;
            } else {
                taken = left < right;
            }
            const auto actualTarget = taken ? instruction.target : instruction.index + 1;
            predictor_->resolve(instruction.pc, taken, entry.fetched.predictorCheckpoint);
            stats_.branchInstructions++;
            if (taken != entry.fetched.predictedTaken || actualTarget != entry.fetched.predictedTarget) {
                stats_.branchMispredictions++;
                flushYounger(entry.id, actualTarget, entry.renameCheckpoint, entry.freeListCheckpoint);
            }
            entry.done = true;
            break;
        }
        case Opcode::JMP:
            entry.done = true;
            break;
        case Opcode::HALT:
            entry.done = true;
            break;
    }

    entry.executing = false;
    issueQueue_.erase(std::remove_if(issueQueue_.begin(), issueQueue_.end(), [&](const IssueEntry& issueEntry) {
        return issueEntry.robId == entry.id;
    }), issueQueue_.end());
}

void OoOCpu::writeResult(RobEntry& entry, std::int64_t value) {
    entry.result = value;
    if (entry.destinationPhys >= 0) {
        physicalRegisters_[static_cast<std::size_t>(entry.destinationPhys)].value = value;
        physicalRegisters_[static_cast<std::size_t>(entry.destinationPhys)].ready = true;
        if (entry.oldPhys >= 0) {
            stats_.forwardedValues++;
        }
    }
    entry.done = true;
}

void OoOCpu::resetArchitecturalZero() noexcept {
    physicalRegisters_[0].value = 0;
    physicalRegisters_[0].ready = true;
}

std::string OoOCpu::formatInstruction(const Instruction& instruction) const {
    std::ostringstream os;
    os << instruction.raw << " @pc=" << instruction.pc;
    return os.str();
}

}  // namespace cpusim
