#pragma once

#include "request-template.h"

#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>

namespace ct {
class Request {
public:
  Request() = default;
  Request(std::string_view function_name, std::unordered_map<std::string, RequestValue> args);

  const std::string& function_name() const;
  const std::unordered_map<std::string, RequestValue>& args() const;
  const RequestValue* find_arg(std::string_view name) const;

private:
  std::string function_name_;
  std::unordered_map<std::string, RequestValue> args_;
};

struct RequestError : std::runtime_error {
  using std::runtime_error::runtime_error;
};
} // namespace ct
