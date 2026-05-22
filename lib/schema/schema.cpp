#include "schema.h"

#include <utility>

namespace ct {
void Schema::add_struct(Struct structure) {
  const std::string name = structure.name();
  auto [_, inserted] = structs_.try_emplace(name, std::move(structure));
  if (!inserted) {
    throw SchemaError("Duplicate struct " + name);
  }
}

void Schema::add_function(Function function) {
  const std::string name = function.name();
  auto [_, inserted] = functions_.try_emplace(name, std::move(function));
  if (!inserted) {
    throw SchemaError("Duplicate function " + name);
  }
}

void Schema::merge_from(Schema other) {
  for (auto& [_, structure] : other.structs_) {
    add_struct(std::move(structure));
  }
  for (auto& [_, function] : other.functions_) {
    add_function(std::move(function));
  }
}

const Struct* Schema::find_struct(std::string_view name) const {
  auto it = structs_.find(std::string(name));
  return it == structs_.end() ? nullptr : &it->second;
}

const Function* Schema::find_function(std::string_view name) const {
  auto it = functions_.find(std::string(name));
  return it == functions_.end() ? nullptr : &it->second;
}

const Struct& Schema::require_struct(std::string_view name) const {
  const Struct* structure = find_struct(name);
  if (structure == nullptr) {
    throw SchemaError("unknown struct " + std::string(name));
  }
  return *structure;
}

const Function& Schema::require_function(std::string_view name) const {
  const Function* function = find_function(name);
  if (function == nullptr) {
    throw SchemaError("unknown function " + std::string(name));
  }
  return *function;
}

const std::unordered_map<std::string, Struct>& Schema::structs() const {
  return structs_;
}

const std::unordered_map<std::string, Function>& Schema::functions() const {
  return functions_;
}
} // namespace ct
