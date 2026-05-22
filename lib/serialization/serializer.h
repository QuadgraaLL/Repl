#pragma once

#include "request.h"
#include "schema.h"

#include <cstddef>
#include <vector>

namespace ct::serialization {
std::vector<std::byte> serialize_request(const Schema&, const Request& request);

void serialize_request_to(std::vector<std::byte>& out, const Schema& schema, const Request& request);

void serialize_value_to(std::vector<std::byte>& out, const Schema& schema, const Type& type, const RequestValue& value);
} // namespace ct::serialization
