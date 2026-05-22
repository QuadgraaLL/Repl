#include "schema-template.h"

#include <utility>

namespace ct {
Type::Type(Builtin builtin)
    : value_(builtin) {}

Type::Type(std::string_view user_name)
    : value_(std::string(user_name)) {}

std::string Type::str() const {
  if (const auto* b = builtin()) {
    switch (*b) {
    case Builtin::int32:
      return "int32";
    case Builtin::int64:
      return "int64";
    case Builtin::uint32:
      return "uint32";
    case Builtin::uint64:
      return "uint64";
    case Builtin::string:
      return "string";
    }
  }
  return *user_name();
}

bool Type::is_builtin() const {
  return builtin() != nullptr;
}

bool Type::is_user() const {
  return user_name() != nullptr;
}

const Builtin* Type::builtin() const {
  return std::get_if<Builtin>(&value_);
}

const std::string* Type::user_name() const {
  return std::get_if<std::string>(&value_);
}

Field::Field(std::string_view name, Type type)
    : name_(name)
    , type_(std::move(type)) {}

const std::string& Field::name() const {
  return name_;
}

const Type& Field::type() const {
  return type_;
}

Struct::Struct(std::string_view name, std::vector<Field> fields)
    : name_(name)
    , fields_(std::move(fields)) {}

const std::string& Struct::name() const {
  return name_;
}

const std::vector<Field>& Struct::fields() const {
  return fields_;
}

Arg::Arg(std::string_view name, Type type)
    : name_(name)
    , type_(std::move(type)) {}

const std::string& Arg::name() const {
  return name_;
}

const Type& Arg::type() const {
  return type_;
}

Function::Function(std::string_view name, Type return_type, std::vector<Arg> args)
    : name_(name)
    , return_type_(std::move(return_type))
    , args_(std::move(args)) {}

const std::string& Function::name() const {
  return name_;
}

const Type& Function::return_type() const {
  return return_type_;
}

const std::vector<Arg>& Function::args() const {
  return args_;
}
} // namespace ct
