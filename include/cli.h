#pragma once
#include "unified_pipeline.h"

#include <string>

namespace corrupt {

struct CliOptions {
  std::string input;
  std::string output;
  UnifiedPipeline pipeline;
};

CliOptions parse_cli(int argc, char **argv);

void print_usage();

} // namespace corrupt
