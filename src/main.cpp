#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

#include "core/config.h"
#include "core/parser.h"
#include "core/stats.h"
#include "ooo/ooo_cpu.h"

namespace cpusim {
namespace {

void printUsage() {
    std::cout
        << "Usage: cpu_microarch --program <file> [options]\n"
        << "Options:\n"
        << "  --mode inorder|ooo\n"
        << "  --predictor static_taken|static_not_taken|bimodal|gshare\n"
        << "  --stats <file>\n"
        << "  --trace <file>\n"
        << "  --max-cycles <n>\n"
        << "  --fetch-width <n>\n"
        << "  --decode-width <n>\n"
        << "  --issue-width <n>\n"
        << "  --commit-width <n>\n";
}

PredictorKind parsePredictor(const std::string& token) {
    if (token == "static_taken") {
        return PredictorKind::StaticTaken;
    }
    if (token == "static_not_taken") {
        return PredictorKind::StaticNotTaken;
    }
    if (token == "bimodal") {
        return PredictorKind::Bimodal;
    }
    if (token == "gshare") {
        return PredictorKind::GShare;
    }
    throw std::runtime_error("unknown predictor: " + token);
}

CoreMode parseMode(const std::string& token) {
    if (token == "inorder") {
        return CoreMode::InOrder;
    }
    if (token == "ooo") {
        return CoreMode::OutOfOrder;
    }
    throw std::runtime_error("unknown mode: " + token);
}

std::string requireValue(int argc, char** argv, int& index, const std::string& flag) {
    if (index + 1 >= argc) {
        throw std::runtime_error("missing value for " + flag);
    }
    index++;
    return argv[index];
}

}  // namespace
}  // namespace cpusim

int main(int argc, char** argv) {
    using namespace cpusim;

    try {
        if (argc < 3) {
            printUsage();
            return 1;
        }

        std::filesystem::path programPath;
        std::filesystem::path statsPath;
        std::filesystem::path tracePath;
        auto config = defaultConfigForMode(CoreMode::OutOfOrder);

        for (int i = 1; i < argc; ++i) {
            const std::string arg = argv[i];
            if (arg == "--program") {
                programPath = requireValue(argc, argv, i, arg);
            } else if (arg == "--mode") {
                config = defaultConfigForMode(parseMode(requireValue(argc, argv, i, arg)));
            } else if (arg == "--predictor") {
                config.core.predictor = parsePredictor(requireValue(argc, argv, i, arg));
            } else if (arg == "--stats") {
                statsPath = requireValue(argc, argv, i, arg);
            } else if (arg == "--trace") {
                tracePath = requireValue(argc, argv, i, arg);
                config.core.traceEnabled = true;
            } else if (arg == "--max-cycles") {
                config.core.maxCycles = static_cast<std::size_t>(std::stoull(requireValue(argc, argv, i, arg)));
            } else if (arg == "--fetch-width") {
                config.core.fetchWidth = static_cast<std::size_t>(std::stoull(requireValue(argc, argv, i, arg)));
            } else if (arg == "--decode-width") {
                config.core.decodeWidth = static_cast<std::size_t>(std::stoull(requireValue(argc, argv, i, arg)));
            } else if (arg == "--issue-width") {
                config.core.issueWidth = static_cast<std::size_t>(std::stoull(requireValue(argc, argv, i, arg)));
            } else if (arg == "--commit-width") {
                config.core.commitWidth = static_cast<std::size_t>(std::stoull(requireValue(argc, argv, i, arg)));
            } else if (arg == "--help") {
                printUsage();
                return 0;
            } else {
                throw std::runtime_error("unknown argument: " + arg);
            }
        }

        if (programPath.empty()) {
            throw std::runtime_error("--program is required");
        }

        auto program = ProgramParser::parseFile(programPath);
        OoOCpu simulator(config, std::move(program));

        std::ofstream traceFile;
        if (!tracePath.empty()) {
            traceFile.open(tracePath);
            simulator.setTraceStream(&traceFile);
        }

        const auto stats = simulator.run();

        StatsWriter::writeText(std::cout, stats, config);

        if (!statsPath.empty()) {
            std::ofstream statsFile(statsPath);
            statsFile << StatsWriter::toJson(stats, config);
        }

        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "error: " << ex.what() << '\n';
        return 1;
    }
}
