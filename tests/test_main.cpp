#include <cstdint>
#include <filesystem>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "branch/branch_predictor.h"
#include "core/config.h"
#include "core/parser.h"
#include "core/stats.h"
#include "memory/cache.h"
#include "ooo/ooo_cpu.h"

namespace {

using cpusim::CoreMode;
using cpusim::OoOCpu;
using cpusim::Opcode;
using cpusim::PredictorKind;
using cpusim::Program;
using cpusim::ProgramParser;
using cpusim::SetAssociativeCache;
using cpusim::SimulatorConfig;
using cpusim::Stats;
using cpusim::defaultConfigForMode;
using cpusim::makeBranchPredictor;

struct TestCase {
    std::string name;
    std::function<void()> run;
};

[[nodiscard]] std::filesystem::path repoRoot() {
    return CPU_MICROARCH_SOURCE_DIR;
}

[[nodiscard]] std::filesystem::path fixture(const std::string& name) {
    return repoRoot() / "tests" / "traces" / name;
}

void require(bool condition, const std::string& message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void requireEq(std::int64_t actual, std::int64_t expected, const std::string& message) {
    if (actual != expected) {
        throw std::runtime_error(message + " expected=" + std::to_string(expected) +
                                 " actual=" + std::to_string(actual));
    }
}

Program parseFixture(const std::string& name) {
    return ProgramParser::parseFile(fixture(name));
}

void parserParsesLabelsAndDirectives() {
    const auto program = parseFixture("branch_sum.asm");
    require(program.name == "branch_sum", "program name should parse");
    require(program.instructions.size() == 4, "branch_sum should contain 4 instructions");
    requireEq(program.initialRegisters[1], 0, "R1 should be initialized");
    requireEq(program.initialRegisters[2], 1, "R2 should be initialized");
    require(program.instructions[2].op == Opcode::BLT, "expected BLT loop branch");
    require(program.instructions[2].target == 0, "branch target should resolve to loop label");
}

void branchPredictorLearnsTakenBehavior() {
    auto predictor = makeBranchPredictor(PredictorKind::Bimodal, 16);
    require(!predictor->predict(0x100), "fresh bimodal entry should start not-taken");
    predictor->resolve(0x100, true, 0);
    require(predictor->predict(0x100), "single taken update should move to weakly taken");
    predictor->resolve(0x100, false, 0);
    require(!predictor->predict(0x100), "taken then not-taken should return to weakly not-taken");
}

void cacheHitsAfterWarmup() {
    cpusim::CacheConfig config {};
    SetAssociativeCache cache(config);
    require(!cache.access(0x200, 1, false), "first access should miss");
    cache.insert(0x200, 1, false);
    require(cache.access(0x200, 2, false), "second access should hit after fill");
}

void smokeProgramExecutesInBothModes() {
    for (const auto mode : {CoreMode::InOrder, CoreMode::OutOfOrder}) {
        auto config = defaultConfigForMode(mode);
        auto program = ProgramParser::parseFile(repoRoot() / "programs" / "smoke.asm");
        OoOCpu cpu(config, std::move(program));
        const auto stats = cpu.run();
        requireEq(cpu.readArchitecturalRegister(3), 12, "R3 should contain sum");
        requireEq(cpu.readArchitecturalRegister(4), 60, "R4 should contain product");
        requireEq(cpu.readArchitecturalRegister(5), 63, "R5 should contain final add");
        requireEq(static_cast<std::int64_t>(stats.committedInstructions), 4, "smoke should commit 4 instructions");
    }
}

void branchLoopExecutesInBothModes() {
    for (const auto mode : {CoreMode::InOrder, CoreMode::OutOfOrder}) {
        auto config = defaultConfigForMode(mode);
        auto program = parseFixture("branch_sum.asm");
        OoOCpu cpu(config, std::move(program));
        const auto stats = cpu.run();
        requireEq(cpu.readArchitecturalRegister(1), 10, "loop sum should be 10");
        require(stats.branchInstructions > 0, "loop should execute branches");
        require(stats.committedInstructions >= 4, "loop should retire instructions");
    }
}

void memoryRoundTripExecutesInBothModes() {
    for (const auto mode : {CoreMode::InOrder, CoreMode::OutOfOrder}) {
        auto config = defaultConfigForMode(mode);
        auto program = parseFixture("memory_roundtrip.asm");
        OoOCpu cpu(config, std::move(program));
        cpu.run();
        requireEq(cpu.readArchitecturalRegister(4), 21, "loaded register should match stored value");
        requireEq(cpu.readArchitecturalRegister(5), 42, "multiplied register should match expected value");
        requireEq(cpu.readMemory(64), 21, "stored base memory value should commit");
        requireEq(cpu.readMemory(72), 42, "derived memory value should commit");
    }
}

void bundledBenchmarkStillRuns() {
    auto config = defaultConfigForMode(CoreMode::OutOfOrder);
    config.core.maxCycles = 5000;
    auto program = ProgramParser::parseFile(repoRoot() / "benchmarks" / "sorting" / "sorting.asm");
    OoOCpu cpu(config, std::move(program));
    const auto stats = cpu.run();
    require(stats.committedInstructions > 0, "benchmark should commit instructions");
    require(stats.cycles > 0, "benchmark should advance cycles");
    requireEq(cpu.readMemory(0), 1, "sorting benchmark should place smallest value first");
    requireEq(cpu.readMemory(24), 9, "sorting benchmark should place largest value last");
}

}  // namespace

int main() {
    const std::vector<TestCase> tests {
        {"parser_parses_labels_and_directives", parserParsesLabelsAndDirectives},
        {"branch_predictor_learns_taken_behavior", branchPredictorLearnsTakenBehavior},
        {"cache_hits_after_warmup", cacheHitsAfterWarmup},
        {"smoke_program_executes_in_both_modes", smokeProgramExecutesInBothModes},
        {"branch_loop_executes_in_both_modes", branchLoopExecutesInBothModes},
        {"memory_roundtrip_executes_in_both_modes", memoryRoundTripExecutesInBothModes},
        {"bundled_benchmark_still_runs", bundledBenchmarkStillRuns},
    };

    std::size_t passed = 0;
    for (const auto& test : tests) {
        try {
            test.run();
            std::cout << "[PASS] " << test.name << '\n';
            passed++;
        } catch (const std::exception& ex) {
            std::cerr << "[FAIL] " << test.name << ": " << ex.what() << '\n';
            return 1;
        }
    }

    std::cout << passed << " tests passed\n";
    return 0;
}
