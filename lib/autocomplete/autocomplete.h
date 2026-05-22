#pragma once

#include "schema.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ct::autocomplete {
std::vector<std::string> complete_candidates(std::string_view input, const Schema& schema);
std::optional<std::string> complete_request(std::string_view input, const Schema& schema);
} // namespace ct::autocomplete
