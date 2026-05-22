#include "serializer.h"

#include <xxhash.h>

#include <limits>

namespace ct::serialization {
namespace {

using Bytes = std::vector<std::byte>;

template <typename UInt>
void append_big_endian(Bytes& out, UInt value) {
  for (std::size_t i = sizeof(UInt); i > 0; --i) {
    std::size_t shift = 8 * (i - 1);
    out.push_back(static_cast<std::byte>((value >> shift) & UInt{0xff}));
  }
}

template <typename UInt>
UInt encode_signed_twos_complement(const Integer& value) {
  if (!value.negative()) {
    return static_cast<UInt>(value.value());
  }
  return UInt{0} - static_cast<UInt>(value.value());
}

void append_function_hash(Bytes& out, const std::string& function_name) {
  const auto hash = XXH32(function_name.data(), function_name.size(), 0);
  append_big_endian(out, hash);
}

void append_string(Bytes& out, const std::string& value) {
  if (value.size() > std::numeric_limits<std::uint32_t>::max()) {
    throw RequestError("string is too long");
  }
  append_big_endian(out, static_cast<std::uint32_t>(value.size()));
  for (unsigned char c : value) {
    out.push_back(static_cast<std::byte>(c));
  }
}

void append_uint32(Bytes& out, const Integer& value) {
  append_big_endian(out, static_cast<std::uint32_t>(value.value()));
}

void append_uint64(Bytes& out, const Integer& value) {
  append_big_endian(out, value.value());
}

void append_int32(Bytes& out, const Integer& value) {
  append_big_endian(out, encode_signed_twos_complement<std::uint32_t>(value));
}

void append_int64(Bytes& out, const Integer& value) {
  append_big_endian(out, encode_signed_twos_complement<std::uint64_t>(value));
}

const RequestValue& require_value(const RequestValue* value, const std::string& name) {
  if (value == nullptr) {
    throw RequestError("missing value" + name);
  }
  return *value;
}

const Integer& require_integer(const RequestValue& value) {
  const Integer* integer = value.integer_value();
  if (integer == nullptr) {
    throw RequestError("expected integer");
  }
  return *integer;
}

const std::string& require_string(const RequestValue& value) {
  const std::string* string = value.string_value();
  if (string == nullptr) {
    throw RequestError("expected string");
  }
  return *string;
}

const RequestStructValue& require_struct(const RequestValue& value) {
  const RequestStructValue* struct_value = value.struct_value();
  if (struct_value == nullptr) {
    throw RequestError("expected struct_value");
  }
  return *struct_value;
}

void serialize_struct_to(
    Bytes& out,
    const Schema& schema,
    const Struct& struct_schema,
    const RequestStructValue& value
) {
  for (const Field& field : struct_schema.fields()) {
    const RequestValue& field_value = require_value(value.find_field(field.name()), field.name());
    serialize_value_to(out, schema, field.type(), field_value);
  }
}

void serialize_builtin_to(Bytes& out, Builtin type, const RequestValue& value) {
  switch (type) {
  case Builtin::int32:
    append_int32(out, require_integer(value));
    return;
  case Builtin::int64:
    append_int64(out, require_integer(value));
    return;
  case Builtin::uint32:
    append_uint32(out, require_integer(value));
    return;
  case Builtin::uint64:
    append_uint64(out, require_integer(value));
    return;
  case Builtin::string:
    append_string(out, require_string(value));
  }
}

} // namespace

std::vector<std::byte> serialize_request(const Schema& schema, const Request& request) {
  std::vector<std::byte> result;
  serialize_request_to(result, schema, request);
  return result;
}

void serialize_request_to(std::vector<std::byte>& out, const Schema& schema, const Request& request) {
  const Function* function = schema.find_function(request.function_name());
  if (function == nullptr) {
    throw RequestError("unknown function" + request.function_name());
  }
  append_function_hash(out, request.function_name());

  for (const Arg& arg : function->args()) {
    const RequestValue& arg_value = require_value(request.find_arg(arg.name()), arg.name());
    serialize_value_to(out, schema, arg.type(), arg_value);
  }
}

void serialize_value_to(
    std::vector<std::byte>& out,
    const Schema& schema,
    const Type& type,
    const RequestValue& value
) {
  if (const Builtin* builtin = type.builtin()) {
    serialize_builtin_to(out, *builtin, value);
    return;
  }

  const std::string& struct_name = *type.user_name();
  const Struct* struct_schema = schema.find_struct(struct_name);
  if (struct_schema == nullptr) {
    throw RequestError("unknown struct" + struct_name);
  }
  serialize_struct_to(out, schema, *struct_schema, require_struct(value));
}
} // namespace ct::serialization
