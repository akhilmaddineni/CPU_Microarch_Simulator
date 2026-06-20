#include "core/stats.h"

#include <iomanip>
#include <sstream>

namespace cpusim {

double Stats::ipc() const noexcept {
    return cycles == 0 ? 0.0 : static_cast<double>(committedInstructions) / static_cast<double>(cycles);
}

double Stats::cpi() const noexcept {
    return committedInstructions == 0 ? 0.0 : static_cast<double>(cycles) / static_cast<double>(committedInstructions);
}

double Stats::branchAccuracy() const noexcept {
    if (branchInstructions == 0) {
        return 1.0;
    }
    return 1.0 - static_cast<double>(branchMispredictions) / static_cast<double>(branchInstructions);
}

double Stats::mpki() const noexcept {
    if (committedInstructions == 0) {
        return 0.0;
    }
    return static_cast<double>(l1d.misses + l1i.misses) * 1000.0 /
           static_cast<double>(committedInstructions);
}

double Stats::averageRobOccupancy() const noexcept {
    return cycles == 0 ? 0.0 : static_cast<double>(totalRobOccupancy) / static_cast<double>(cycles);
}

double Stats::averageIssueQueueOccupancy() const noexcept {
    return cycles == 0 ? 0.0 : static_cast<double>(totalIssueQueueOccupancy) / static_cast<double>(cycles);
}

double Stats::amat() const noexcept {
    const auto accesses = l1d.accesses + l1i.accesses;
    return accesses == 0 ? 0.0 : static_cast<double>(totalMemoryAccessLatency) / static_cast<double>(accesses);
}

void StatsWriter::writeText(std::ostream& os, const Stats& stats, const SimulatorConfig& config) {
    os << "mode: " << modeName(config.core.mode) << '\n';
    os << "predictor: " << predictorName(config.core.predictor) << '\n';
    os << "cycles: " << stats.cycles << '\n';
    os << "committed_instructions: " << stats.committedInstructions << '\n';
    os << std::fixed << std::setprecision(4);
    os << "ipc: " << stats.ipc() << '\n';
    os << "cpi: " << stats.cpi() << '\n';
    os << "branch_accuracy: " << stats.branchAccuracy() << '\n';
    os << "mpki: " << stats.mpki() << '\n';
    os << "amat: " << stats.amat() << '\n';
    os << "avg_rob_occupancy: " << stats.averageRobOccupancy() << '\n';
    os << "avg_iq_occupancy: " << stats.averageIssueQueueOccupancy() << '\n';
    os << "branches: " << stats.branchInstructions << '\n';
    os << "branch_mispredictions: " << stats.branchMispredictions << '\n';
    os << "stall_cycles: " << stats.stallCycles << '\n';
    os << "fetch_stall_cycles: " << stats.fetchStallCycles << '\n';
    os << "memory_stall_cycles: " << stats.memoryStallCycles << '\n';
    os << "flushes: " << stats.flushes << '\n';
    os << "l1i_hits: " << stats.l1i.hits << '\n';
    os << "l1i_misses: " << stats.l1i.misses << '\n';
    os << "l1d_hits: " << stats.l1d.hits << '\n';
    os << "l1d_misses: " << stats.l1d.misses << '\n';
    os << "l2_hits: " << stats.l2.hits << '\n';
    os << "l2_misses: " << stats.l2.misses << '\n';
    os << "dram_accesses: " << stats.dramAccesses << '\n';
}

std::string StatsWriter::toJson(const Stats& stats, const SimulatorConfig& config) {
    std::ostringstream os;
    os << std::fixed << std::setprecision(6);
    os << "{\n";
    os << "  \"mode\": \"" << modeName(config.core.mode) << "\",\n";
    os << "  \"predictor\": \"" << predictorName(config.core.predictor) << "\",\n";
    os << "  \"cycles\": " << stats.cycles << ",\n";
    os << "  \"committed_instructions\": " << stats.committedInstructions << ",\n";
    os << "  \"ipc\": " << stats.ipc() << ",\n";
    os << "  \"cpi\": " << stats.cpi() << ",\n";
    os << "  \"branch_accuracy\": " << stats.branchAccuracy() << ",\n";
    os << "  \"branch_mispredictions\": " << stats.branchMispredictions << ",\n";
    os << "  \"stall_cycles\": " << stats.stallCycles << ",\n";
    os << "  \"fetch_stall_cycles\": " << stats.fetchStallCycles << ",\n";
    os << "  \"memory_stall_cycles\": " << stats.memoryStallCycles << ",\n";
    os << "  \"mpki\": " << stats.mpki() << ",\n";
    os << "  \"amat\": " << stats.amat() << ",\n";
    os << "  \"avg_rob_occupancy\": " << stats.averageRobOccupancy() << ",\n";
    os << "  \"avg_iq_occupancy\": " << stats.averageIssueQueueOccupancy() << ",\n";
    os << "  \"cache\": {\n";
    os << "    \"l1i\": {\"accesses\": " << stats.l1i.accesses << ", \"hits\": " << stats.l1i.hits
       << ", \"misses\": " << stats.l1i.misses << "},\n";
    os << "    \"l1d\": {\"accesses\": " << stats.l1d.accesses << ", \"hits\": " << stats.l1d.hits
       << ", \"misses\": " << stats.l1d.misses << "},\n";
    os << "    \"l2\": {\"accesses\": " << stats.l2.accesses << ", \"hits\": " << stats.l2.hits
       << ", \"misses\": " << stats.l2.misses << "},\n";
    os << "    \"dram_accesses\": " << stats.dramAccesses << "\n";
    os << "  },\n";
    os << "  \"utilization\": {\n";
    os << "    \"alu_busy_cycles\": " << stats.aluBusyCycles << ",\n";
    os << "    \"mul_busy_cycles\": " << stats.mulBusyCycles << ",\n";
    os << "    \"div_busy_cycles\": " << stats.divBusyCycles << ",\n";
    os << "    \"lsu_busy_cycles\": " << stats.lsuBusyCycles << ",\n";
    os << "    \"branch_busy_cycles\": " << stats.branchBusyCycles << "\n";
    os << "  }\n";
    os << "}\n";
    return os.str();
}

}  // namespace cpusim
