#pragma once

#include "request.h"
#include "schema.h"

#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>

namespace ct::parser {
struct RequestChecker {
  explicit RequestChecker(const Schema& schema);

  void check(const Request& request) const;

private:
  const Schema& schema_;

  void check_value(const RequestValue& value, const Type& type, const std::string& ctx) const;
  void check_struct_value(const RequestValue& value, const std::string& struct_name, const std::string& ctx) const;

  static bool fits_int32(Integer value);
  static bool fits_int64(Integer value);
  static bool fits_uint32(Integer value);
  static bool fits_uint64(Integer value);

  static void check_integer(Integer value, Builtin builtin, const std::string& ctx);
  static void check_builtin_value(const RequestValue& value, Builtin builtin, const std::string& ctx);
  static void check_no_unknown_values(
      const std::unordered_map<std::string, RequestValue>& values,
      const std::unordered_set<std::string>& allowed,
      std::string_view ctx
  );
  static const RequestValue& require_value(
      const std::unordered_map<std::string, RequestValue>& values,
      const std::string& name,
      std::string_view ctx
  );
};

void check_request(const Request& request, const Schema& schema);
} // namespace ct::parser
