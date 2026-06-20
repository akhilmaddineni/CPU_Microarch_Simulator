#include "core/parser.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <unordered_map>

namespace cpusim {
namespace {

std::string trim(const std::string& input) {
    const auto first = std::find_if_not(input.begin(), input.end(), [](unsigned char ch) {
        return std::isspace(ch) != 0;
    });
    const auto last = std::find_if_not(input.rbegin(), input.rend(), [](unsigned char ch) {
        return std::isspace(ch) != 0;
    }).base();
    if (first >= last) {
        return {};
    }
    return std::string(first, last);
}

std::string stripComment(const std::string& line) {
    const auto pos = line.find('#');
    return pos == std::string::npos ? line : line.substr(0, pos);
}

std::string uppercase(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char ch) {
        return static_cast<char>(std::toupper(ch));
    });
    return value;
}

std::vector<std::string> tokenize(const std::string& line) {
    std::string normalized;
    normalized.reserve(line.size());
    for (const char ch : line) {
        if (ch == ',' || ch == '[' || ch == ']' || ch == '+') {
            normalized.push_back(' ');
        } else {
            normalized.push_back(ch);
        }
    }

    std::istringstream iss(normalized);
    std::vector<std::string> tokens;
    std::string token;
    while (iss >> token) {
        tokens.push_back(token);
    }
    return tokens;
}

int parseRegister(const std::string& token) {
    if (token.size() < 2 || (token[0] != 'R' && token[0] != 'r')) {
        throw std::runtime_error("expected register token, got: " + token);
    }
    const int value = std::stoi(token.substr(1));
    if (value < 0 || value >= 32) {
        throw std::runtime_error("register out of range: " + token);
    }
    return value;
}

std::int64_t parseImmediate(const std::string& token) {
    return std::stoll(token, nullptr, 0);
}

Opcode parseOpcode(const std::string& token) {
    const auto op = uppercase(token);
    if (op == "NOP") {
        return Opcode::NOP;
    }
    if (op == "ADD") {
        return Opcode::ADD;
    }
    if (op == "ADDI") {
        return Opcode::ADDI;
    }
    if (op == "SUB") {
        return Opcode::SUB;
    }
    if (op == "MUL") {
        return Opcode::MUL;
    }
    if (op == "DIV") {
        return Opcode::DIV;
    }
    if (op == "LOAD") {
        return Opcode::LOAD;
    }
    if (op == "STORE") {
        return Opcode::STORE;
    }
    if (op == "BEQ") {
        return Opcode::BEQ;
    }
    if (op == "BNE") {
        return Opcode::BNE;
    }
    if (op == "BLT") {
        return Opcode::BLT;
    }
    if (op == "JMP") {
        return Opcode::JMP;
    }
    if (op == "HALT") {
        return Opcode::HALT;
    }
    throw std::runtime_error("unknown opcode: " + token);
}

Instruction parseInstruction(const std::string& line, std::size_t index,
                             const std::unordered_map<std::string, std::size_t>& labels) {
    const auto tokens = tokenize(line);
    if (tokens.empty()) {
        throw std::runtime_error("cannot parse empty instruction");
    }

    Instruction instruction;
    instruction.op = parseOpcode(tokens[0]);
    instruction.index = index;
    instruction.pc = index * 4ULL;
    instruction.raw = trim(line);

    switch (instruction.op) {
        case Opcode::NOP:
        case Opcode::HALT:
            break;
        case Opcode::ADD:
        case Opcode::SUB:
        case Opcode::MUL:
        case Opcode::DIV:
            if (tokens.size() != 4) {
                throw std::runtime_error("expected 3 operands for ALU op: " + line);
            }
            instruction.rd = parseRegister(tokens[1]);
            instruction.rs1 = parseRegister(tokens[2]);
            instruction.rs2 = parseRegister(tokens[3]);
            break;
        case Opcode::ADDI:
            if (tokens.size() != 4) {
                throw std::runtime_error("expected 3 operands for ADDI: " + line);
            }
            instruction.rd = parseRegister(tokens[1]);
            instruction.rs1 = parseRegister(tokens[2]);
            instruction.imm = parseImmediate(tokens[3]);
            break;
        case Opcode::LOAD:
            if (tokens.size() != 4) {
                throw std::runtime_error("expected LOAD rd [rs1 imm]: " + line);
            }
            instruction.rd = parseRegister(tokens[1]);
            instruction.rs1 = parseRegister(tokens[2]);
            instruction.imm = parseImmediate(tokens[3]);
            break;
        case Opcode::STORE:
            if (tokens.size() != 4) {
                throw std::runtime_error("expected STORE rs2 [rs1 imm]: " + line);
            }
            instruction.rs2 = parseRegister(tokens[1]);
            instruction.rs1 = parseRegister(tokens[2]);
            instruction.imm = parseImmediate(tokens[3]);
            break;
        case Opcode::BEQ:
        case Opcode::BNE:
        case Opcode::BLT:
            if (tokens.size() != 4) {
                throw std::runtime_error("expected BEQ/BNE/BLT rs1 rs2 label: " + line);
            }
            instruction.rs1 = parseRegister(tokens[1]);
            instruction.rs2 = parseRegister(tokens[2]);
            if (!labels.contains(tokens[3])) {
                throw std::runtime_error("unknown branch label: " + tokens[3]);
            }
            instruction.target = labels.at(tokens[3]);
            break;
        case Opcode::JMP:
            if (tokens.size() != 2) {
                throw std::runtime_error("expected JMP label: " + line);
            }
            if (!labels.contains(tokens[1])) {
                throw std::runtime_error("unknown jump label: " + tokens[1]);
            }
            instruction.target = labels.at(tokens[1]);
            break;
    }

    return instruction;
}

}  // namespace

Program ProgramParser::parseFile(const std::filesystem::path& path) {
    std::ifstream file(path);
    if (!file) {
        throw std::runtime_error("failed to open program file: " + path.string());
    }

    Program program;
    program.name = path.stem().string();

    std::unordered_map<std::string, std::size_t> labels;
    std::vector<std::string> instructionLines;
    std::string line;

    while (std::getline(file, line)) {
        auto cleaned = trim(stripComment(line));
        if (cleaned.empty()) {
            continue;
        }

        while (true) {
            const auto labelPos = cleaned.find(':');
            if (labelPos == std::string::npos) {
                break;
            }
            const auto label = trim(cleaned.substr(0, labelPos));
            labels[label] = instructionLines.size();
            cleaned = trim(cleaned.substr(labelPos + 1));
            if (cleaned.empty()) {
                break;
            }
        }

        if (cleaned.empty()) {
            continue;
        }

        const auto tokens = tokenize(cleaned);
        if (tokens.empty()) {
            continue;
        }

        if (tokens[0] == ".name") {
            if (tokens.size() >= 2) {
                program.name = tokens[1];
            }
            continue;
        }
        if (tokens[0] == ".reg") {
            if (tokens.size() != 3) {
                throw std::runtime_error("expected .reg Rn value");
            }
            program.initialRegisters[static_cast<std::size_t>(parseRegister(tokens[1]))] =
                parseImmediate(tokens[2]);
            continue;
        }
        if (tokens[0] == ".mem") {
            if (tokens.size() != 3) {
                throw std::runtime_error("expected .mem address value");
            }
            program.initialMemory[static_cast<std::uint64_t>(parseImmediate(tokens[1]))] =
                parseImmediate(tokens[2]);
            continue;
        }

        instructionLines.push_back(cleaned);
    }

    for (std::size_t index = 0; index < instructionLines.size(); ++index) {
        program.instructions.push_back(parseInstruction(instructionLines[index], index, labels));
    }

    return program;
}

}  // namespace cpusim
