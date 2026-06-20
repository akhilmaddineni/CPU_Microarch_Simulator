#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace cpusim {

enum class Opcode {
    NOP,
    ADD,
    ADDI,
    SUB,
    MUL,
    DIV,
    LOAD,
    STORE,
    BEQ,
    BNE,
    BLT,
    JMP,
    HALT
};

enum class PredictorKind {
    StaticTaken,
    StaticNotTaken,
    Bimodal,
    GShare
};

enum class CoreMode {
    InOrder,
    OutOfOrder
};

struct Instruction {
    Opcode op = Opcode::NOP;
    std::size_t index = 0;
    std::uint64_t pc = 0;
    int rd = -1;
    int rs1 = -1;
    int rs2 = -1;
    std::int64_t imm = 0;
    std::size_t target = 0;
    std::string raw;

    [[nodiscard]] bool writesRegister() const noexcept;
    [[nodiscard]] bool usesRs1() const noexcept;
    [[nodiscard]] bool usesRs2() const noexcept;
    [[nodiscard]] bool isMemory() const noexcept;
    [[nodiscard]] bool isLoad() const noexcept;
    [[nodiscard]] bool isStore() const noexcept;
    [[nodiscard]] bool isBranch() const noexcept;
    [[nodiscard]] bool isConditionalBranch() const noexcept;
    [[nodiscard]] bool isTerminal() const noexcept;
};

struct Program {
    std::string name = "unnamed";
    std::vector<Instruction> instructions;
    std::unordered_map<std::uint64_t, std::int64_t> initialMemory;
    std::array<std::int64_t, 32> initialRegisters {};
};

inline bool Instruction::writesRegister() const noexcept {
    return op == Opcode::ADD || op == Opcode::ADDI || op == Opcode::SUB ||
           op == Opcode::MUL || op == Opcode::DIV || op == Opcode::LOAD;
}

inline bool Instruction::usesRs1() const noexcept {
    return op == Opcode::ADD || op == Opcode::ADDI || op == Opcode::SUB ||
           op == Opcode::MUL || op == Opcode::DIV || op == Opcode::LOAD ||
           op == Opcode::STORE || op == Opcode::BEQ || op == Opcode::BNE ||
           op == Opcode::BLT;
}

inline bool Instruction::usesRs2() const noexcept {
    return op == Opcode::ADD || op == Opcode::SUB || op == Opcode::MUL ||
           op == Opcode::DIV || op == Opcode::STORE || op == Opcode::BEQ ||
           op == Opcode::BNE || op == Opcode::BLT;
}

inline bool Instruction::isMemory() const noexcept {
    return op == Opcode::LOAD || op == Opcode::STORE;
}

inline bool Instruction::isLoad() const noexcept {
    return op == Opcode::LOAD;
}

inline bool Instruction::isStore() const noexcept {
    return op == Opcode::STORE;
}

inline bool Instruction::isBranch() const noexcept {
    return op == Opcode::BEQ || op == Opcode::BNE || op == Opcode::BLT ||
           op == Opcode::JMP;
}

inline bool Instruction::isConditionalBranch() const noexcept {
    return op == Opcode::BEQ || op == Opcode::BNE || op == Opcode::BLT;
}

inline bool Instruction::isTerminal() const noexcept {
    return op == Opcode::HALT;
}

}  // namespace cpusim
