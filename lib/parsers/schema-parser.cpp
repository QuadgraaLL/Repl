#include "schema-parser.h"

#include "schema-checker.h"
#include "schema.h"

#include <ctpg/ctpg.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ct::parser {
namespace {
constexpr ctpg::string_term fnTag("fn");
constexpr ctpg::string_term structTag("struct");
constexpr ctpg::string_term arrowTag("->");
constexpr ctpg::char_term openBraceTag('{');
constexpr ctpg::char_term closeBraceTag('}');
constexpr ctpg::char_term semicolonTag(';');

constexpr char language_pattern[] = "[_A-Za-z][_A-Za-z0-9]*";
constexpr ctpg::regex_term<language_pattern> language("language");

constexpr auto N_SCHEMA = ctpg::nterm<Schema>("schema");
constexpr auto N_ITEMS = ctpg::nterm<Schema>("items");
constexpr auto N_ITEM = ctpg::nterm<Schema>("item");

constexpr auto N_STRUCT = ctpg::nterm<Struct>("struct");
constexpr auto N_FIELD = ctpg::nterm<Field>("field");
constexpr auto N_FIELDS = ctpg::nterm<std::vector<Field>>("fields");

constexpr auto N_FN = ctpg::nterm<Function>("fn");
constexpr auto N_ARG = ctpg::nterm<Arg>("arg");
constexpr auto N_ARGS = ctpg::nterm<std::vector<Arg>>("args");

constexpr auto N_TYPE = ctpg::nterm<Type>("type");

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

Type parse_type(std::string_view name) {
  if (auto builtin = builtin_from_name(name)) {
    return Type(*builtin);
  }
  return Type(name);
}

Schema merge_items(Schema item, Schema rest) {
  rest.merge_from(std::move(item));
  return rest;
}

Schema ident(Schema s) {
  return s;
}

Schema empty_items() {
  return Schema{};
}

Schema item_from_struct(Struct s) {
  Schema schema;
  schema.add_struct(std::move(s));
  return schema;
}

Schema item_from_fn(Function fn) {
  Schema schema;
  schema.add_function(std::move(fn));
  return schema;
}

Struct make_struct(std::string_view, std::string_view id, char, std::vector<Field> fields, char) {
  return {id, std::move(fields)};
}

std::vector<Field> append_field(std::vector<Field> fields, Field field) {
  fields.push_back(std::move(field));
  return fields;
}

std::vector<Field> empty_fields() {
  return {};
}

Field make_field(Type t, std::string_view id, char) {
  return {id, std::move(t)};
}

Function
make_function(std::string_view, std::string_view id, std::string_view, Type ret, char, std::vector<Arg> args, char) {
  return {id, std::move(ret), std::move(args)};
}

std::vector<Arg> append_arg(std::vector<Arg> args, Arg arg) {
  args.push_back(std::move(arg));
  return args;
}

std::vector<Arg> empty_args() {
  return {};
}

Arg make_arg(Type t, std::string_view id, char) {
  return {id, std::move(t)};
}

constexpr auto schema_parser = ctpg::parser(
    N_SCHEMA,
    terms(fnTag, structTag, arrowTag, openBraceTag, closeBraceTag, semicolonTag, language),
    nterms(N_SCHEMA, N_ITEM, N_ITEMS, N_STRUCT, N_FIELD, N_FIELDS, N_FN, N_ARG, N_ARGS, N_TYPE),
    rules(
        N_SCHEMA(N_ITEMS) >= ident,
        N_ITEM(N_STRUCT) >= item_from_struct,
        N_ITEM(N_FN) >= item_from_fn,
        N_ITEMS(N_ITEM, N_ITEMS) >= merge_items,
        N_ITEMS() >= empty_items,
        N_STRUCT(structTag, language, openBraceTag, N_FIELDS, closeBraceTag) >= make_struct,
        N_FIELD(N_TYPE, language, semicolonTag) >= make_field,
        N_FIELDS(N_FIELDS, N_FIELD) >= append_field,
        N_FIELDS() >= empty_fields,
        N_FN(fnTag, language, arrowTag, N_TYPE, openBraceTag, N_ARGS, closeBraceTag) >= make_function,
        N_ARGS(N_ARGS, N_ARG) >= append_arg,
        N_ARGS() >= empty_args,
        N_ARG(N_TYPE, language, semicolonTag) >= make_arg,
        N_TYPE(language) >= parse_type
    )
);
} // namespace

Schema parse(std::string_view text) {
  using namespace ctpg::buffers;

  if (auto res = schema_parser.parse(string_buffer(std::string(text)))) {
    Schema schema = std::move(*res);
    check_schema(schema);
    return schema;
  }
  throw SchemaError("failed to parse schema");
}
} // namespace ct::parser
