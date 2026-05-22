#include "schema-checker.h"

#include <xxhash.h>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>

namespace ct::parser {
namespace {
std::optional<Builtin> builtin_from_name(std::string_view name) {
  if (name == "int32") {
    return Builtin::int32;
  }
  if (name == "int64") {
    return Builtin::int64;
  }
  if (name == "uint32") {
    return Builtin::uint32;
  }
  if (name == "uint64") {
    return Builtin::uint64;
  }
  if (name == "string") {
    return Builtin::string;
  }
  return std::nullopt;
}

template <class Items>
void check_unique_names(const Items& items, const std::string& item_kind, const std::string& ctx) {
  std::unordered_set<std::string_view> seen;
  for (const auto& item : items) {
    if (!seen.insert(item.name()).second) {
      throw SchemaError("duplicate " + item_kind + " " + item.name() + " in " + ctx);
    }
  }
}

enum class VisitState {
  NotVisited,
  Visiting,
  Done
};

void check_no_recursive_structs_dfs(
    const Schema& schema,
    const std::string& name,
    std::unordered_map<std::string, VisitState>& state
) {
  VisitState& current_state = state[name];
  if (current_state == VisitState::Visiting) {
    throw SchemaError("recursive struct " + name);
  }

  if (current_state == VisitState::Done) {
    return;
  }

  current_state = VisitState::Visiting;
  const Struct* structure = schema.find_struct(name);
  if (structure == nullptr) {
    throw SchemaError("unknown struct " + name);
  }

  for (const Field& field : structure->fields()) {
    if (const std::string* user = field.type().user_name()) {
      check_no_recursive_structs_dfs(schema, *user, state);
    }
  }
  current_state = VisitState::Done;
}

std::uint32_t function_name_hash(std::string_view name) {
  return XXH32(name.data(), name.size(), 0);
}
} // namespace

SchemaChecker::SchemaChecker(const Schema& schema)
    : schema_(schema) {}

void SchemaChecker::check() const {
  check_no_function_struct_name_collisions();
  check_no_function_hash_collisions();
  for (const auto& [_, structure] : schema_.structs()) {
    check_struct_name_is_not_builtin(structure);
    check_unique_names(structure.fields(), "fields", "struct " + structure.name());
    for (const Field& field : structure.fields()) {
      check_type_exists(field.type(), "struct " + structure.name() + "." + field.name());
    }
  }
  check_no_recursive_structs();
  for (const auto& [_, function] : schema_.functions()) {
    check_unique_names(function.args(), "arg", "function " + function.name());
    check_type_exists(function.return_type(), "function return " + function.name());
    for (const Arg& arg : function.args()) {
      check_type_exists(arg.type(), "function arg " + function.name() + "." + arg.name());
    }
  }
}

void SchemaChecker::check_type_exists(const Type& type, const std::string& ctx) const {
  const std::string* user = type.user_name();
  if (user != nullptr && schema_.find_struct(*user) == nullptr) {
    throw SchemaError("unknown type " + *user + " in " + ctx);
  }
}

void SchemaChecker::check_struct_name_is_not_builtin(const Struct& structure) const {
  if (builtin_from_name(structure.name())) {
    throw SchemaError("struct name conflicts with builtin type " + structure.name());
  }
}

void SchemaChecker::check_no_recursive_structs() const {
  std::unordered_map<std::string, VisitState> state;

  for (const auto& [name, _] : schema_.structs()) {
    state.emplace(name, VisitState::NotVisited);
  }

  for (const auto& [name, _] : schema_.structs()) {
    check_no_recursive_structs_dfs(schema_, name, state);
  }
}

void SchemaChecker::check_no_function_struct_name_collisions() const {
  for (const auto& [name, _] : schema_.functions()) {
    if (schema_.find_struct(name) != nullptr) {
      throw SchemaError("same name for function and struct " + name);
    }
  }
}

void SchemaChecker::check_no_function_hash_collisions() const {
  std::unordered_map<std::uint32_t, std::string> seen;
  for (const auto& [name, _] : schema_.functions()) {
    std::uint32_t hash = function_name_hash(name);
    auto [it, inserted] = seen.emplace(hash, name);
    if (!inserted) {
      throw SchemaError("function name hash collision " + it->second + " and " + name);
    }
  }
}

void check_schema(const Schema& schema) {
  SchemaChecker(schema).check();
}

} // namespace ct::parser
