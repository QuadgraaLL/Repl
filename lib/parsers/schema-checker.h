#pragma once

#include "schema.h"

#include <string>

namespace ct::parser {
struct SchemaChecker {
  explicit SchemaChecker(const Schema& schema);

  void check() const;

private:
  const Schema& schema_;

  void check_type_exists(const Type& type, const std::string& ctx) const;
  void check_struct_name_is_not_builtin(const Struct& structure) const;
  void check_no_recursive_structs() const;
  void check_no_function_struct_name_collisions() const;
  void check_no_function_hash_collisions() const;
};

void check_schema(const Schema& schema);
} // namespace ct::parser
