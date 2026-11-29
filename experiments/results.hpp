#pragma once

#include "runner.hpp"

#include <filesystem>
#include <iosfwd>

namespace cache_experiments {

void write_metrics(std::ostream& out, const std::vector<Metrics>& rows);
void write_results(const std::filesystem::path& directory, const std::vector<Metrics>& rows);

}  // namespace cache_experiments
