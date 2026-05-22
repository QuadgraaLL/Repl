#pragma once

#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace ct {

enum class Builtin {
  int32,
  int64,
  uint32,
  uint64,
  string
};

class Type {
public:
  Type() = default;
  explicit Type(Builtin builtin);
  explicit Type(std::string_view user_name);

  Type(const Type&) = default;
  Type& operator=(const Type&) = default;
  Type(Type&&) noexcept = default;
  Type& operator=(Type&&) noexcept = default;

  std::string str() const;

  bool is_user() const;
  bool is_builtin() const;

  const Builtin* builtin() const;
  const std::string* user_name() const;

private:
  std::variant<Builtin, std::string> value_;
};

class Field {
public:
  Field() = default;
  Field(std::string_view name, Type type);

  Field(const Field&) = default;
  Field& operator=(const Field&) = default;
  Field(Field&&) noexcept = default;
  Field& operator=(Field&&) noexcept = default;

  const std::string& name() const;
  const Type& type() const;

private:
  std::string name_;
  Type type_;
};

class Struct {
public:
  Struct() = default;
  Struct(std::string_view name, std::vector<Field> fields);

  Struct(const Struct&) = default;
  Struct& operator=(const Struct&) = default;
  Struct(Struct&&) noexcept = default;
  Struct& operator=(Struct&&) noexcept = default;

  const std::string& name() const;
  const std::vector<Field>& fields() const;

private:
  std::string name_;
  std::vector<Field> fields_;
};

class Arg {
public:
  Arg() = default;
  Arg(std::string_view name, Type type);

  Arg(const Arg&) = default;
  Arg& operator=(const Arg&) = default;
  Arg(Arg&&) noexcept = default;
  Arg& operator=(Arg&&) noexcept = default;

  const std::string& name() const;
  const Type& type() const;

private:
  std::string name_;
  Type type_;
};

class Function {
public:
  Function() = default;
  Function(std::string_view name, Type return_type, std::vector<Arg> args);

  Function(const Function&) = default;
  Function& operator=(const Function&) = default;
  Function(Function&&) noexcept = default;
  Function& operator=(Function&&) noexcept = default;

  const std::string& name() const;
  const Type& return_type() const;
  const std::vector<Arg>& args() const;

private:
  std::string name_;
  Type return_type_;
  std::vector<Arg> args_;
};
} // namespace ct
