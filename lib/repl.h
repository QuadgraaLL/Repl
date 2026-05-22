#pragma once

#include "client.h"
#include "schema.h"

#include <string>

namespace ct {
struct Repl {
  Repl(const Schema& schema, rpc::Client& client);

  void run(bool no_tty);

private:
  std::string process_line(const std::string& line) const;
  void run_no_tty();
  void run_tty();

  const Schema& schema_;
  rpc::Client& client_;
};
} // namespace ct
