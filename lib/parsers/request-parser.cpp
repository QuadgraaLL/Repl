#include "request-parser.h"

#include "request-checker.h"

#include <ctpg/ctpg.hpp>

#include <charconv>
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace ct::parser {
namespace {
constexpr ctpg::char_term openParenthesisTag('(');
constexpr ctpg::char_term closeParenthesisTag(')');
constexpr ctpg::char_term openBraceTag('{');
constexpr ctpg::char_term closeBraceTag('}');
constexpr ctpg::char_term equalTag('=');
constexpr ctpg::char_term commaTag(',');

constexpr char language_pattern[] = "[_A-Za-z][_A-Za-z0-9]*";
constexpr char integer_pattern[] = "-?[0-9]+";
constexpr char string_pattern[] = "\"[^\"]*\"";

constexpr ctpg::regex_term<language_pattern> language("language");
constexpr ctpg::regex_term<integer_pattern> integer("integer");
constexpr ctpg::regex_term<string_pattern> string("string");

struct Assignment {
  Assignment() = default;

  Assignment(std::string_view name, RequestValue value)
      : name(name)
      , value(std::move(value)) {}

  std::string name;
  RequestValue value;
};

using Assignments = std::vector<Assignment>;

constexpr auto N_REQUEST = ctpg::nterm<Request>("request");
constexpr auto N_ASSIGNMENT = ctpg::nterm<Assignment>("assignment");
constexpr auto N_ASSIGNMENTS = ctpg::nterm<Assignments>("assignments");
constexpr auto N_VALUE = ctpg::nterm<RequestValue>("value");
constexpr auto N_STRUCT_VALUE = ctpg::nterm<RequestStructValue>("struct_value");

Integer parse_integer(std::string_view text) {
  bool negative = false;
  if (!text.empty() && text.front() == '-') {
    negative = true;
    text.remove_prefix(1);
  }
  std::uint64_t value = 0;
  const char* begin = text.data();
  const char* end = text.data() + text.size();
  auto [ptr, ec] = std::from_chars(begin, end, value);
  if (ec != std::errc() || ptr != end) {
    throw RequestError("invalid integer literal");
  }
  return {negative, value};
}

std::string remove_quotes_from_string(std::string_view text) {
  if (text.size() < 2) {
    throw RequestError("invalid string literal");
  }
  text.remove_prefix(1);
  text.remove_suffix(1);
  return std::string(text);
}

RequestValue make_integer(std::string_view text) {
  return RequestValue(parse_integer(text));
}

RequestValue make_string(std::string_view text) {
  return RequestValue(remove_quotes_from_string(text));
}

std::unordered_map<std::string, RequestValue> collect_assignments(Assignments assignments, const std::string& ctx) {
  std::unordered_map<std::string, RequestValue> result;
  for (auto& assignment : assignments) {
    auto [_, inserted] = result.try_emplace(assignment.name, std::move(assignment.value));
    if (!inserted) {
      throw RequestError("duplicate " + ctx + " " + assignment.name);
    }
  }
  return result;
}

Request make_request(std::string_view id, char, Assignments assignments, char) {
  return Request{id, collect_assignments(std::move(assignments), "argument")};
}

Request make_empty_request(std::string_view id, char, char) {
  return Request{id, {}};
}

Assignments append_assignment(Assignments assignments, char, Assignment assignment) {
  assignments.push_back(std::move(assignment));
  return assignments;
}

Assignments one_assignment(Assignment assignment) {
  Assignments result;
  result.push_back(std::move(assignment));
  return result;
}

Assignment make_assignment(std::string_view id, char, RequestValue value) {
  return {id, std::move(value)};
}

RequestStructValue make_struct_value(char, Assignments assignments, char) {
  return RequestStructValue(collect_assignments(std::move(assignments), "field"));
}

RequestStructValue make_empty_struct_value(char, char) {
  return {};
}

RequestStructValue make_named_struct_value(std::string_view id, char, Assignments assignments, char) {
  return {id, collect_assignments(std::move(assignments), "field")};
}

RequestStructValue make_empty_named_struct_value(std::string_view id, char, char) {
  return {id, {}};
}

RequestValue value_from_struct(RequestStructValue value) {
  return RequestValue(std::move(value));
}

constexpr auto request_parser = ctpg::parser(
    N_REQUEST,
    terms(
        openParenthesisTag,
        closeParenthesisTag,
        openBraceTag,
        closeBraceTag,
        equalTag,
        commaTag,
        language,
        integer,
        string
    ),
    nterms(N_REQUEST, N_ASSIGNMENTS, N_ASSIGNMENT, N_VALUE, N_STRUCT_VALUE),
    rules(
        N_REQUEST(language, openParenthesisTag, N_ASSIGNMENTS, closeParenthesisTag) >= make_request,
        N_REQUEST(language, openParenthesisTag, closeParenthesisTag) >= make_empty_request,
        N_ASSIGNMENTS(N_ASSIGNMENT) >= one_assignment,
        N_ASSIGNMENTS(N_ASSIGNMENTS, commaTag, N_ASSIGNMENT) >= append_assignment,
        N_ASSIGNMENT(language, equalTag, N_VALUE) >= make_assignment,
        N_VALUE(integer) >= make_integer,
        N_VALUE(string) >= make_string,
        N_VALUE(N_STRUCT_VALUE) >= value_from_struct,
        N_STRUCT_VALUE(openBraceTag, N_ASSIGNMENTS, closeBraceTag) >= make_struct_value,
        N_STRUCT_VALUE(openBraceTag, closeBraceTag) >= make_empty_struct_value,
        N_STRUCT_VALUE(language, openBraceTag, N_ASSIGNMENTS, closeBraceTag) >= make_named_struct_value,
        N_STRUCT_VALUE(language, openBraceTag, closeBraceTag) >= make_empty_named_struct_value
    )
);

} // namespace

Request parse(std::string_view text, const Schema& schema) {
  using namespace ctpg::buffers;

  if (auto res = request_parser.parse(string_buffer(std::string(text)))) {
    Request request = std::move(*res);
    check_request(request, schema);
    return request;
  }

  throw RequestError("failed to parse request");
}
} // namespace ct::parser
