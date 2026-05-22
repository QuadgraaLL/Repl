#include "repl.h"
#include "schema-parser.h"
#include "schema.h"

#include <CLI/CLI.hpp>
#include <client.h>

#include <iostream>

int main(int argc, char** argv) {
  CLI::App app{"REPL"};
  std::string schema_path;
  bool no_tty = false;
  std::string host = "127.0.0.1";
  uint16_t port = 8080;
  std::string path;

  app.add_option("--schema", schema_path)->required()->check(CLI::ExistingFile);

  app.add_flag("--no-tty", no_tty);

  app.add_option("--rpc-host", host)->capture_default_str();

  app.add_option("--rpc-port", port)->capture_default_str();

  app.add_option("--rpc-path", path)->capture_default_str();

  try {
    app.parse(argc, argv);
    std::ifstream input(schema_path);
    if (!input) {
      throw std::runtime_error("Error: Could not open schema " + schema_path);
    }
    std::stringstream ss;
    ss << input.rdbuf();
    ct::Schema schema = ct::parser::parse(ss.str());
    ct::rpc::Client client(host, port, path);
    ct::Repl repl(schema, client);

    repl.run(no_tty);
  } catch (const CLI::ParseError& e) {
    if (e.get_exit_code() == 0) {
      return app.exit(e);
    }
    std::cerr << "Error: " << e.what() << std::endl;
    return e.get_exit_code();
  } catch (const std::exception& e) {
    std::cerr << "Error: " << e.what() << std::endl;
    return 1;
  }
}
