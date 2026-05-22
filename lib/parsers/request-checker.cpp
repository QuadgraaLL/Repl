#include "request-checker.h"

#include <cstdint>
#include <limits>

namespace ct::parser {
RequestChecker::RequestChecker(const Schema& schema)
    : schema_(schema) {}

void RequestChecker::check(const Request& request) const {
  const Function* fn = schema_.find_function(request.function_name());
  if (fn == nullptr) {
    throw RequestError("unknown function " + request.function_name());
  }
  std::unordered_set<std::string> allowed;
  for (const auto& arg : fn->args()) {
    allowed.insert(arg.name());
  }

  check_no_unknown_values(request.args(), allowed, "argument");

  for (const auto& arg : fn->args()) {
    const RequestValue& arg_value = require_value(request.args(), arg.name(), "argument");
    check_value(arg_value, arg.type(), "argument " + arg.name());
  }
}

void RequestChecker::check_value(const RequestValue& value, const Type& type, const std::string& ctx) const {
  if (const auto* builtin = type.builtin()) {
    check_builtin_value(value, *builtin, ctx);
    return;
  }
  check_struct_value(value, *type.user_name(), ctx);
}

void RequestChecker::check_struct_value(
    const RequestValue& value,
    const std::string& struct_name,
    const std::string& ctx
) const {
  const RequestStructValue* struct_value = value.struct_value();
  if (struct_value == nullptr) {
    throw RequestError("expected struct " + struct_name + " in " + ctx);
  }
  if (struct_value->type_name().has_value() && *struct_value->type_name() != struct_name) {
    throw RequestError("expected struct " + struct_name + " got " + *struct_value->type_name() + " in " + ctx);
  }
  const Struct* struct_schema = schema_.find_struct(struct_name);
  if (struct_schema == nullptr) {
    throw RequestError("unknown struct " + struct_name);
  }
  std::unordered_set<std::string> allowed;
  for (const Field& field : struct_schema->fields()) {
    allowed.insert(field.name());
  }
  check_no_unknown_values(struct_value->fields(), allowed, "field");
  for (const Field& field : struct_schema->fields()) {
    const RequestValue& field_value = require_value(struct_value->fields(), field.name(), "field");
    check_value(field_value, field.type(), ctx + "." + field.name());
  }
}

bool RequestChecker::fits_int32(Integer value) {
  if (value.negative()) {
    return value.value() <= static_cast<std::uint64_t>(std::numeric_limits<int32_t>::max()) + 1;
  }
  return value.value() <= static_cast<std::uint64_t>(std::numeric_limits<int32_t>::max());
}

bool RequestChecker::fits_int64(Integer value) {
  if (value.negative()) {
    return value.value() <= (std::uint64_t{1} << 63);
  }
  return value.value() <= static_cast<std::uint64_t>(std::numeric_limits<int64_t>::max());
}

bool RequestChecker::fits_uint32(Integer value) {
  return !value.negative() && value.value() <= std::numeric_limits<uint32_t>::max();
}

bool RequestChecker::fits_uint64(Integer value) {
  return !value.negative();
}

void RequestChecker::check_integer(Integer value, Builtin builtin, const std::string& ctx) {
  switch (builtin) {
  case Builtin::int32:
    if (!fits_int32(value)) {
      throw RequestError("integer does not fit int32 in " + ctx);
    }
    return;
  case Builtin::int64:
    if (!fits_int64(value)) {
      throw RequestError("integer does not fit int64 in " + ctx);
    }
    return;
  case Builtin::uint32:
    if (!fits_uint32(value)) {
      throw RequestError("integer does not fit uint32 in " + ctx);
    }
    return;
  case Builtin::uint64:
    if (!fits_uint64(value)) {
      throw RequestError("integer does not fit uint64 in " + ctx);
    }
    return;
  case Builtin::string:
    throw RequestError("expected integer in " + ctx);
  }
}

void RequestChecker::check_builtin_value(const RequestValue& value, Builtin builtin, const std::string& ctx) {
  if (builtin == Builtin::string) {
    if (value.string_value() == nullptr) {
      throw RequestError("expected string in " + ctx);
    }
    return;
  }
  const Integer* integer = value.integer_value();
  if (integer == nullptr) {
    throw RequestError("expected integer in " + ctx);
  }
  check_integer(*integer, builtin, ctx);
}

void RequestChecker::check_no_unknown_values(
    const std::unordered_map<std::string, RequestValue>& values,
    const std::unordered_set<std::string>& allowed,
    std::string_view ctx
) {
  for (const auto& [name, _] : values) {
    if (!allowed.contains(name)) {
      throw RequestError("unknown " + std::string(ctx) + " " + name);
    }
  }
}

const RequestValue& RequestChecker::require_value(
    const std::unordered_map<std::string, RequestValue>& values,
    const std::string& name,
    std::string_view ctx
) {
  auto it = values.find(name);
  if (it == values.end()) {
    throw RequestError("missing " + std::string(ctx) + " " + name);
  }
  return it->second;
}

void check_request(const Request& request, const Schema& schema) {
  RequestChecker(schema).check(request);
}
} // namespace ct::parser
