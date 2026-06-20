#pragma once

#include <filesystem>

#include "core/types.h"

namespace cpusim {

class ProgramParser {
  public:
    static Program parseFile(const std::filesystem::path& path);
};

}  // namespace cpusim
