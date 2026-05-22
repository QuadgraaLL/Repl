#include "repl.h"

#include "autocomplete.h"
#include "deserializer.h"
#include "request-parser.h"
#include "serializer.h"

#include <cstddef>
#include <exception>
#include <iostream>
#include <replxx.hxx>
#include <string>
#include <vector>

namespace ct {
Repl::Repl(const Schema& schema, rpc::Client& client)
    : schema_(schema)
    , client_(client) {}

void Repl::run(bool no_tty) {
  no_tty ? run_no_tty() : run_tty();
}

std::string Repl::process_line(const std::string& line) const {
  Request request = parser::parse(line, schema_);
  std::vector<std::byte> serialized_request = serialization::serialize_request(schema_, request);
  std::vector<std::byte> serialized_response = client_.send(serialized_request);
  deserialization::Deserializer deserializer(schema_, serialized_response);
  return deserializer.deserialize_response(request);
}

void Repl::run_no_tty() {
  std::string line;
  while (std::getline(std::cin, line)) {
    try {
      std::cout << process_line(line) << std::endl;
    } catch (const std::exception& e) {
      std::cout << "Error: " << e.what() << std::endl;
    }
  }
}

void Repl::run_tty() {
  replxx::Replxx rx;
  rx.set_completion_callback([this](const std::string& context, int& context_len) {
    replxx::Replxx::completions_t completions;
    context_len = static_cast<int>(context.size());
    for (const std::string& candidate : autocomplete::complete_candidates(context, schema_)) {
      completions.emplace_back(candidate);
    }
    return completions;
  });
  rx.set_double_tab_completion(false);
  rx.set_complete_on_empty(true);
  rx.set_beep_on_ambiguous_completion(false);
  rx.set_immediate_completion(false);
  rx.set_max_history_size(1000);
  rx.history_load(".repl_history");

  while (true) {
    const char* input = rx.input(">> ");
    if (input == nullptr) {
      break;
    }

    std::string line = input;
    if (line == "exit") {
      break;
    }
    if (!line.empty()) {
      rx.history_add(line);
    }

    try {
      std::cout << process_line(line) << std::endl;
    } catch (const std::exception& e) {
      std::cout << "Error: " << e.what() << std::endl;
    }
  }

  rx.history_save(".repl_history");
  std::cout << "Goodbye!" << std::endl;
}
} // namespace ct
