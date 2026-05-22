#include "request.h"

#include <utility>

namespace ct {
Request::Request(std::string_view function_name, std::unordered_map<std::string, RequestValue> args)
    : function_name_(function_name)
    , args_(std::move(args)) {}

const std::string& Request::function_name() const {
  return function_name_;
}

const std::unordered_map<std::string, RequestValue>& Request::args() const {
  return args_;
}

const RequestValue* Request::find_arg(std::string_view name) const {
  auto it = args_.find(std::string(name));
  return it == args_.end() ? nullptr : &it->second;
}
} // namespace ct
