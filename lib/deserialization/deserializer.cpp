#include "deserializer.h"

#include <bit>
#include <cstdint>
#include <format>
#include <limits>
#include <sstream>

namespace ct::deserialization {
namespace {
template <typename Signed>
Signed decode_signed(std::uint64_t raw) {
  using Unsigned = std::make_unsigned_t<Signed>;
  const auto encoded = static_cast<Unsigned>(raw);
  if (encoded <= static_cast<Unsigned>(std::numeric_limits<Signed>::max())) {
    return static_cast<Signed>(encoded);
  }
  Unsigned value = Unsigned{0} - encoded;
  Unsigned min_value = Unsigned{1} << std::numeric_limits<Signed>::digits;
  if (value == min_value) {
    return std::numeric_limits<Signed>::min();
  }
  return -static_cast<Signed>(value);
}
} // namespace

Deserializer::Deserializer(const Schema& schema, std::span<const std::byte> bytes)
    : schema_(schema)
    , bytes_(bytes) {}

std::string Deserializer::deserialize_response(const Request& request) {
  const Function* function = schema_.find_function(request.function_name());
  if (function == nullptr) {
    throw DeserializerError("unknown function " + request.function_name());
  }
  std::string result = deserialize_value(function->return_type());
  require_finished();
  return result;
}

std::string Deserializer::deserialize_value(const Type& type) {
  if (const auto* builtin = type.builtin()) {
    return deserialize_builtin(*builtin);
  }

  const auto& struct_name = *type.user_name();
  const Struct* struct_schema = schema_.find_struct(struct_name);
  if (struct_schema == nullptr) {
    throw DeserializerError("unknown struct " + struct_name);
  }
  return deserialize_struct(*struct_schema);
}

std::uint64_t Deserializer::read_uint_be(std::size_t size) {
  require_available(size);

  std::uint64_t result = 0;
  for (std::size_t i = 0; i < size; ++i) {
    result <<= 8;
    result |= static_cast<std::uint64_t>(bytes_[pos_ + i]);
  }
  pos_ += size;
  return result;
}

std::string Deserializer::read_string() {
  const auto size = read_uint_be(4);
  if (size > std::numeric_limits<std::size_t>::max()) {
    throw DeserializerError("response string is too long");
  }

  require_available(size);
  std::string result;
  result.reserve(size);
  for (std::size_t i = 0; i < size; ++i) {
    result.push_back(static_cast<char>(bytes_[pos_ + i]));
  }
  pos_ += size;
  return result;
}

std::string Deserializer::deserialize_builtin(Builtin type) {
  switch (type) {
  case Builtin::int32:
    return std::to_string(decode_signed<std::int32_t>(read_uint_be(4)));
  case Builtin::int64:
    return std::to_string(decode_signed<std::int64_t>(read_uint_be(8)));
  case Builtin::uint32:
    return std::to_string(static_cast<std::uint32_t>(read_uint_be(4)));
  case Builtin::uint64:
    return std::to_string(read_uint_be(8));
  case Builtin::string:
    return std::format("\"{}\"", read_string());
  }
  throw DeserializerError("unknown builtin type");
}

std::string Deserializer::deserialize_struct(const Struct& struct_schema) {
  std::ostringstream out;
  out << struct_schema.name() << '{';

  bool first = true;
  for (const Field& field : struct_schema.fields()) {
    if (!first) {
      out << ", ";
    }
    first = false;
    out << field.name() << '=' << deserialize_value(field.type());
  }
  out << '}';
  return out.str();
}

void Deserializer::require_finished() const {
  if (pos_ != bytes_.size()) {
    throw DeserializerError("response has extra bytes");
  }
}

void Deserializer::require_available(std::size_t size) const {
  if (bytes_.size() - pos_ < size) {
    throw DeserializerError("response ended unexpectedly");
  }
}
} // namespace ct::deserialization
