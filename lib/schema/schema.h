#pragma once

#include "schema-template.h"

#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>

namespace ct {
class Schema {
public:
  Schema() = default;

  void add_struct(Struct structure);
  void add_function(Function function);
  void merge_from(Schema other);

  const Struct* find_struct(std::string_view name) const;
  const Function* find_function(std::string_view name) const;

  const Struct& require_struct(std::string_view name) const;
  const Function& require_function(std::string_view name) const;

  const std::unordered_map<std::string, Struct>& structs() const;
  const std::unordered_map<std::string, Function>& functions() const;

private:
  std::unordered_map<std::string, Struct> structs_;
  std::unordered_map<std::string, Function> functions_;
};

struct SchemaError : std::runtime_error {
  using std::runtime_error::runtime_error;
};
} // namespace ct
