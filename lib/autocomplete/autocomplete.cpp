#include "autocomplete.h"

#include <algorithm>
#include <cctype>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace ct::autocomplete {
namespace {
enum class Placeholder {
  Integer,
  String
};

using Token = std::variant<std::string, Placeholder>;

struct Builder {
  using Tokens = std::vector<Token>;

  explicit Builder(const Schema& schema)
      : schema_(schema) {}

  std::vector<Token> make(const Function& function) const {
    Tokens tokens;
    tokens.emplace_back(function.name() + "(");
    for (std::size_t i = 0; i < function.args().size(); ++i) {
      if (i != 0) {
        tokens.emplace_back(", ");
      }
      const Arg& arg = function.args()[i];
      tokens.emplace_back(arg.name() + "=");
      append_type(tokens, arg.type());
    }
    tokens.emplace_back(")");
    return tokens;
  }

private:
  const Schema& schema_;

  static Placeholder placeholder_for(Builtin builtin) {
    if (builtin == Builtin::string) {
      return Placeholder::String;
    }
    return Placeholder::Integer;
  }

  void append_type(Tokens& tokens, const Type& type) const {
    if (const auto* builtin = type.builtin()) {
      tokens.emplace_back(placeholder_for(*builtin));
      return;
    }
    const std::string* struct_name = type.user_name();
    if (struct_name == nullptr) {
      return;
    }
    const Struct* structure = schema_.find_struct(*struct_name);
    if (structure == nullptr) {
      return;
    }
    append_struct(tokens, *structure);
  }

  void append_struct(Tokens& tokens, const Struct& structure) const {
    tokens.emplace_back("{");

    for (std::size_t i = 0; i < structure.fields().size(); ++i) {
      if (i != 0) {
        tokens.emplace_back(", ");
      }
      const Field& field = structure.fields()[i];
      tokens.emplace_back(field.name() + "=");
      append_type(tokens, field.type());
    }
    tokens.emplace_back("}");
  }
};

struct ConsumeValue {
  std::string text;
  bool complete;

  ConsumeValue(std::string&& text, bool complete)
      : text(std::move(text))
      , complete(complete) {}
};

std::optional<ConsumeValue> consume_integer(std::string_view input) {
  if (input.empty()) {
    return ConsumeValue{"", false};
  }
  std::size_t pos = 0;
  if (input[pos] == '-') {
    ++pos;
  }
  const std::size_t digits_begin = pos;
  while (pos < input.size() && std::isdigit(static_cast<unsigned char>(input[pos])) != 0) {
    ++pos;
  }

  if (digits_begin == pos) {
    if (pos == input.size()) {
      return ConsumeValue{std::string(input), false};
    }
    return std::nullopt;
  }
  return ConsumeValue{std::string(input.substr(0, pos)), true};
}

std::optional<ConsumeValue> consume_string(std::string_view input) {
  if (input.empty()) {
    return ConsumeValue{"", false};
  }
  if (input.front() != '"') {
    return std::nullopt;
  }
  std::size_t pos = 1;
  while (pos < input.size() && input[pos] != '"') {
    ++pos;
  }
  if (pos == input.size()) {
    return ConsumeValue{std::string(input), false};
  }
  return ConsumeValue{std::string(input.substr(0, pos + 1)), true};
}

std::optional<ConsumeValue> consume_value(std::string_view input, Placeholder placeholder) {
  switch (placeholder) {
  case Placeholder::Integer:
    return consume_integer(input);
  case Placeholder::String:
    return consume_string(input);
  }
  return std::nullopt;
}

std::optional<std::string> match_template(std::string_view input, const std::vector<Token>& tokens) {
  std::size_t input_pos = 0;
  std::string result;
  for (const auto& token : tokens) {
    if (const auto* literal = std::get_if<std::string>(&token)) {
      const std::string& text = *literal;
      std::size_t remaining = input.size() - input_pos;
      std::size_t compared = std::min(remaining, text.size());
      if (input.substr(input_pos, compared) != std::string_view(text).substr(0, compared)) {
        return std::nullopt;
      }
      result += text;
      if (remaining < text.size()) {
        input_pos = input.size();
      } else {
        input_pos += text.size();
      }
    } else {
      const Placeholder placeholder = std::get<Placeholder>(token);
      std::optional<ConsumeValue> consumed = consume_value(input.substr(input_pos), placeholder);
      if (!consumed.has_value()) {
        return std::nullopt;
      }

      result += consumed->text;
      input_pos += consumed->text.size();
      if (!consumed->complete) {
        return result;
      }
    }
  }
  if (input_pos != input.size()) {
    return std::nullopt;
  }
  return result;
}

std::string common_prefix(const std::vector<std::string>& strings) {
  if (strings.empty()) {
    return "";
  }
  const std::string& first = strings.front();
  const std::string& last = strings.back();
  std::size_t pos = 0;
  std::size_t min_size = std::min(first.size(), last.size());
  while (pos < min_size && first[pos] == last[pos]) {
    ++pos;
  }
  return first.substr(0, pos);
}
} // namespace

std::vector<std::string> complete_candidates(std::string_view input, const Schema& schema) {
  std::vector<std::string> candidates;

  const Builder template_builder(schema);

  for (const auto& [_, function] : schema.functions()) {
    std::optional<std::string> candidate = match_template(input, template_builder.make(function));
    if (candidate.has_value() && *candidate != input) {
      candidates.push_back(*candidate);
    }
  }

  std::ranges::sort(candidates);
  const auto duplicates = std::ranges::unique(candidates);
  candidates.erase(duplicates.begin(), duplicates.end());
  return candidates;
}

std::optional<std::string> complete_request(std::string_view input, const Schema& schema) {
  const std::vector<std::string> candidates = complete_candidates(input, schema);
  if (candidates.empty()) {
    return std::nullopt;
  }

  std::string prefix = common_prefix(candidates);
  if (prefix.size() <= input.size()) {
    return std::nullopt;
  }
  return prefix;
}
} // namespace ct::autocomplete
