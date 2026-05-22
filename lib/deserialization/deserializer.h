#pragma once

#include "request.h"
#include "schema.h"

#include <cstddef>
#include <span>
#include <string>

namespace ct::deserialization {
struct Deserializer {
  Deserializer(const Schema& schema, std::span<const std::byte> bytes);

  std::string deserialize_response(const Request& request);
  std::string deserialize_value(const Type& type);

private:
  std::uint64_t read_uint_be(std::size_t size);
  std::string read_string();
  std::string deserialize_builtin(Builtin type);
  std::string deserialize_struct(const Struct& struct_schema);
  void require_finished() const;
  void require_available(std::size_t size) const;

  const Schema& schema_;
  std::span<const std::byte> bytes_;
  std::size_t pos_ = 0;
};

struct DeserializerError : std::runtime_error {
  using std::runtime_error::runtime_error;
};
} // namespace ct::deserialization
