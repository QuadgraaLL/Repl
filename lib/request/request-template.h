#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <variant>

namespace ct {
class RequestStructValue;

class Integer {
public:
  Integer() = default;
  Integer(bool negative, std::uint64_t value);

  bool negative() const;
  std::uint64_t value() const;

private:
  bool negative_ = false;
  std::uint64_t value_ = 0;
};

class RequestValue {
public:
  RequestValue() = default;
  explicit RequestValue(Integer value);
  explicit RequestValue(std::string_view value);
  explicit RequestValue(RequestStructValue value);

  RequestValue(const RequestValue& other);
  RequestValue& operator=(const RequestValue& other);

  RequestValue(RequestValue&& other) noexcept = default;
  RequestValue& operator=(RequestValue&& other) noexcept = default;

  const Integer* integer_value() const;
  const std::string* string_value() const;
  const RequestStructValue* struct_value() const;

private:
  std::variant<Integer, std::string, std::unique_ptr<RequestStructValue>> value_;
};

class RequestStructValue {
public:
  RequestStructValue() = default;
  explicit RequestStructValue(std::unordered_map<std::string, RequestValue> fields);
  RequestStructValue(std::string_view type_name, std::unordered_map<std::string, RequestValue> fields);

  RequestStructValue(const RequestStructValue&) = default;
  RequestStructValue& operator=(const RequestStructValue&) = default;
  RequestStructValue(RequestStructValue&&) noexcept = default;
  RequestStructValue& operator=(RequestStructValue&&) noexcept = default;

  const std::optional<std::string>& type_name() const;
  const std::unordered_map<std::string, RequestValue>& fields() const;
  const RequestValue* find_field(std::string_view name) const;

private:
  std::optional<std::string> type_name_;
  std::unordered_map<std::string, RequestValue> fields_;
};
} // namespace ct
