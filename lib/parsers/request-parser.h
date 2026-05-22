#pragma once
#include "request.h"
#include "schema.h"

namespace ct::parser {

Request parse(std::string_view text, const Schema& schema);

} // namespace ct::parser
