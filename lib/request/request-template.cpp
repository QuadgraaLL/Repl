#include "request-template.h"

#include <utility>

namespace ct {
Integer::Integer(bool negative, std::uint64_t value)
    : negative_(negative)
    , value_(value) {}

bool Integer::negative() const {
  return negative_;
}

std::uint64_t Integer::value() const {
  return value_;
}

RequestValue::RequestValue(Integer value)
    : value_(value) {}

RequestValue::RequestValue(std::string_view value)
    : value_(std::string(value)) {}

RequestValue::RequestValue(RequestStructValue value)
    : value_(std::make_unique<RequestStructValue>(std::move(value))) {}

const Integer* RequestValue::integer_value() const {
  return std::get_if<Integer>(&value_);
}

const std::string* RequestValue::string_value() const {
  return std::get_if<std::string>(&value_);
}

const RequestStructValue* RequestValue::struct_value() const {
  const auto* stored = std::get_if<std::unique_ptr<RequestStructValue>>(&value_);
  if (stored == nullptr) {
    return nullptr;
  }
  return stored->get();
}

RequestValue::RequestValue(const RequestValue& other) {
  if (const auto* integer = std::get_if<Integer>(&other.value_)) {
    value_ = *integer;
    return;
  }
  if (const auto* string = std::get_if<std::string>(&other.value_)) {
    value_ = *string;
    return;
  }
  const auto* struct_value = std::get_if<std::unique_ptr<RequestStructValue>>(&other.value_);
  if (struct_value != nullptr && *struct_value != nullptr) {
    value_ = std::make_unique<RequestStructValue>(**struct_value);
    return;
  }
  value_ = std::unique_ptr<RequestStructValue>{};
}

RequestValue& RequestValue::operator=(const RequestValue& other) {
  if (this == &other) {
    return *this;
  }

  RequestValue copy(other);
  *this = std::move(copy);
  return *this;
}

RequestStructValue::RequestStructValue(std::unordered_map<std::string, RequestValue> fields)
    : fields_(std::move(fields)) {}

RequestStructValue::RequestStructValue(std::string_view type_name, std::unordered_map<std::string, RequestValue> fields)
    : type_name_(std::string(type_name))
    , fields_(std::move(fields)) {}

const std::optional<std::string>& RequestStructValue::type_name() const {
  return type_name_;
}

const std::unordered_map<std::string, RequestValue>& RequestStructValue::fields() const {
  return fields_;
}

const RequestValue* RequestStructValue::find_field(std::string_view name) const {
  auto it = fields_.find(std::string(name));
  return it == fields_.end() ? nullptr : &it->second;
}
} // namespace ct
