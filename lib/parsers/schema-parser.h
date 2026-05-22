#pragma once
#include "schema.h"

namespace ct::parser {

Schema parse(std::string_view text);

} // namespace ct::parser
