#include <ctpg/ctpg.hpp>

#include <charconv>
#include <iostream>

using namespace ctpg;
using namespace ctpg::buffers;

constexpr nterm<int> list("list");

constexpr char number_pattern[] = "[1-9][0-9]*";
constexpr regex_term<number_pattern> number("number");

int to_int(std::string_view sv) {
  int i = 0;
  std::from_chars(sv.data(), sv.data() + sv.size(), i);
  return i;
}

constexpr parser
    p(list,
      terms(',', number),
      nterms(list),
      rules(
          list(number) >= to_int,
          list(list, ',', number) >=
              [](int sum, char, const auto& n) {
                return sum + to_int(n);
              }
      ));
