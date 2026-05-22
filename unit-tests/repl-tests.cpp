#include "autocomplete.h"
#include "client.h"
#include "deserializer.h"
#include "repl.h"
#include "request-parser.h"
#include "schema-parser.h"
#include "serializer.h"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <iostream>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ct_test {
namespace {

std::vector<std::byte> bytes(std::initializer_list<unsigned int> values) {
  std::vector<std::byte> result;
  result.reserve(values.size());
  for (unsigned int value : values) {
    result.push_back(static_cast<std::byte>(value));
  }
  return result;
}

std::vector<std::byte> serialized_string(std::string_view value) {
  std::vector<std::byte> result = bytes({
      static_cast<unsigned int>((value.size() >> 24U) & 0xffU),
      static_cast<unsigned int>((value.size() >> 16U) & 0xffU),
      static_cast<unsigned int>((value.size() >> 8U) & 0xffU),
      static_cast<unsigned int>(value.size() & 0xffU),
  });
  for (unsigned char ch : value) {
    result.push_back(static_cast<std::byte>(ch));
  }
  return result;
}

std::vector<std::byte> int32_response(std::uint32_t value) {
  return bytes({
      static_cast<unsigned int>((value >> 24U) & 0xffU),
      static_cast<unsigned int>((value >> 16U) & 0xffU),
      static_cast<unsigned int>((value >> 8U) & 0xffU),
      static_cast<unsigned int>(value & 0xffU),
  });
}

template <typename Exception, typename Fn>
void expect_throws_with_message(Fn&& fn, std::string_view expected_message_part) {
  try {
    std::forward<Fn>(fn)();
    FAIL() << "expected exception containing: " << expected_message_part;
  } catch (const Exception& e) {
    const std::string message = e.what();
    EXPECT_NE(message.find(expected_message_part), std::string::npos) << message;
  } catch (const std::exception& e) {
    FAIL() << "expected another exception type, got: " << e.what();
  } catch (...) {
    FAIL() << "expected std::exception-derived exception";
  }
}

ct::Schema parse_schema(std::string_view schema_text) {
  return ct::parser::parse(schema_text);
}

ct::Request parse_request(std::string_view schema_text, std::string_view request_text) {
  const ct::Schema schema = parse_schema(schema_text);
  return ct::parser::parse(request_text, schema);
}

std::vector<std::byte> serialize(std::string_view schema_text, std::string_view request_text) {
  const ct::Schema schema = parse_schema(schema_text);
  const ct::Request request = ct::parser::parse(request_text, schema);
  return ct::serialization::serialize_request(schema, request);
}

std::string
deserialize(std::string_view schema_text, std::string_view request_text, const std::vector<std::byte>& response) {
  const ct::Schema schema = parse_schema(schema_text);
  const ct::Request request = ct::parser::parse(request_text, schema);
  ct::deserialization::Deserializer deserializer(schema, response);
  return deserializer.deserialize_response(request);
}

template <typename SendFn>
std::string run_repl_no_tty(std::string_view schema_text, std::string_view input_text, SendFn&& send_fn) {
  const ct::Schema schema = parse_schema(schema_text);
  ct::rpc::Client client(std::forward<SendFn>(send_fn));

  std::istringstream input{std::string(input_text)};
  std::ostringstream output;

  auto* old_input = std::cin.rdbuf(input.rdbuf());
  auto* old_output = std::cout.rdbuf(output.rdbuf());

  ct::Repl repl(schema, client);
  repl.run(true);

  std::cin.rdbuf(old_input);
  std::cout.rdbuf(old_output);
  return output.str();
}

constexpr std::string_view person_schema = R"(
struct Person {
  int32 id;
  string name;
  string email;
}

fn getId -> int32 {
  Person person;
}

fn getName -> string {
  Person person;
}
)";

constexpr std::string_view nested_schema = R"(
struct Point {
  int32 x;
  int32 y;
  string label;
}

struct Segment {
  Point p1;
  Point p2;
  string label;
}

fn makeSegment -> Segment {
}

fn getLength -> int32 {
  Segment segment;
}
)";

constexpr std::string_view autocomplete_schema = R"(
struct Person {
  int32 id;
  string name;
}

fn getId -> int32 {
  Person person;
}

fn getName -> string {
  Person person;
}

fn ping -> string {
}
)";

std::optional<std::string> autocomplete(std::string_view input) {
  const ct::Schema schema = parse_schema(autocomplete_schema);
  return ct::autocomplete::complete_request(input, schema);
}

} // namespace

TEST(SchemaParser, ParsesStructsFunctionsAndKeepsFieldOrder) {
  const ct::Schema schema = parse_schema(nested_schema);

  const ct::Struct* point = schema.find_struct("Point");
  ASSERT_NE(point, nullptr);
  ASSERT_EQ(point->fields().size(), 3U);
  EXPECT_EQ(point->fields()[0].name(), "x");
  EXPECT_EQ(point->fields()[0].type().str(), "int32");
  EXPECT_EQ(point->fields()[1].name(), "y");
  EXPECT_EQ(point->fields()[1].type().str(), "int32");
  EXPECT_EQ(point->fields()[2].name(), "label");
  EXPECT_EQ(point->fields()[2].type().str(), "string");

  const ct::Function* get_length = schema.find_function("getLength");
  ASSERT_NE(get_length, nullptr);
  EXPECT_EQ(get_length->return_type().str(), "int32");
  ASSERT_EQ(get_length->args().size(), 1U);
  EXPECT_EQ(get_length->args()[0].name(), "segment");
  EXPECT_EQ(get_length->args()[0].type().str(), "Segment");
}

TEST(SchemaParser, RejectsDuplicateStructsAndFunctions) {
  expect_throws_with_message<ct::SchemaError>(
      [] {
        parse_schema(R"(
      struct Person {}
      struct Person {}
    )");
      },
      "Duplicate struct Person"
  );

  expect_throws_with_message<ct::SchemaError>(
      [] {
        parse_schema(R"(
      fn ping -> string {}
      fn ping -> string {}
    )");
      },
      "Duplicate function ping"
  );
}

TEST(SchemaChecker, RejectsInvalidNamesAndUnknownTypes) {
  expect_throws_with_message<ct::SchemaError>(
      [] {
        parse_schema(R"(
      struct string {}
    )");
      },
      "struct name conflicts with builtin type string"
  );

  expect_throws_with_message<ct::SchemaError>(
      [] {
        parse_schema(R"(
      struct Same {}
      fn Same -> int32 {}
    )");
      },
      "same name for function and struct Same"
  );

  expect_throws_with_message<ct::SchemaError>(
      [] {
        parse_schema(R"(
      fn getMissing -> Missing {}
    )");
      },
      "unknown type Missing"
  );
}

TEST(SchemaChecker, RejectsDuplicateFieldsAndArguments) {
  expect_throws_with_message<ct::SchemaError>(
      [] {
        parse_schema(R"(
      struct Person {
        int32 id;
        string id;
      }
    )");
      },
      "duplicate fields id in struct Person"
  );

  expect_throws_with_message<ct::SchemaError>(
      [] {
        parse_schema(R"(
      fn sum -> int32 {
        int32 value;
        int64 value;
      }
    )");
      },
      "duplicate arg value in function sum"
  );
}

TEST(SchemaChecker, RejectsDirectAndIndirectRecursiveStructs) {
  expect_throws_with_message<ct::SchemaError>(
      [] {
        parse_schema(R"(
      struct Node {
        Node next;
      }
    )");
      },
      "recursive struct"
  );

  expect_throws_with_message<ct::SchemaError>(
      [] {
        parse_schema(R"(
      struct A { B b; }
      struct B { C c; }
      struct C { A a; }
    )");
      },
      "recursive struct"
  );
}

TEST(SchemaChecker, RejectsFunctionNameHashCollisions) {
  // XXH32("fnc7", seed=0) == XXH32("f8jqb", seed=0) == 0xe3c5a23f.
  expect_throws_with_message<ct::SchemaError>(
      [] {
        parse_schema(R"(
      fn fnc7 -> string {}
      fn f8jqb -> string {}
    )");
      },
      "function name hash collision"
  );
}

TEST(RequestParser, ParsesArgumentsInAnyOrderAndNamedStructs) {
  const ct::Request request =
      parse_request(person_schema, R"(getId(person=Person{email="john@example.com", name="John", id=42}))");

  EXPECT_EQ(request.function_name(), "getId");
  const ct::RequestValue* person_value = request.find_arg("person");
  ASSERT_NE(person_value, nullptr);
  const ct::RequestStructValue* person = person_value->struct_value();
  ASSERT_NE(person, nullptr);
  ASSERT_TRUE(person->type_name().has_value());
  EXPECT_EQ(*person->type_name(), "Person");

  const ct::RequestValue* id_value = person->find_field("id");
  ASSERT_NE(id_value, nullptr);
  const ct::Integer* id = id_value->integer_value();
  ASSERT_NE(id, nullptr);
  EXPECT_FALSE(id->negative());
  EXPECT_EQ(id->value(), 42U);

  const ct::RequestValue* name_value = person->find_field("name");
  ASSERT_NE(name_value, nullptr);
  ASSERT_NE(name_value->string_value(), nullptr);
  EXPECT_EQ(*name_value->string_value(), "John");
}

TEST(RequestChecker, RejectsUnknownMissingDuplicateAndWrongTypedValues) {
  expect_throws_with_message<ct::RequestError>(
      [] {
        parse_request(person_schema, R"(unknown(person={id=1, name="A", email="a@b"}))");
      },
      "unknown function unknown"
  );

  expect_throws_with_message<ct::RequestError>(
      [] {
        parse_request(person_schema, R"(getId())");
      },
      "missing argument person"
  );

  expect_throws_with_message<ct::RequestError>(
      [] {
        parse_request(person_schema, R"(getId(person={id=1, name="A", email="a@b"}, extra=1))");
      },
      "unknown argument extra"
  );

  expect_throws_with_message<ct::RequestError>(
      [] {
        parse_request(person_schema, R"(getId(person={id=1, id=2, name="A", email="a@b"}))");
      },
      "duplicate field id"
  );

  expect_throws_with_message<ct::RequestError>(
      [] {
        parse_request(person_schema, R"(getId(person=Point{id=1, name="A", email="a@b"}))");
      },
      "expected struct Person got Point"
  );

  expect_throws_with_message<ct::RequestError>(
      [] {
        parse_request(person_schema, R"(getId(person={id="not an int", name="A", email="a@b"}))");
      },
      "expected integer in argument person.id"
  );
}

TEST(RequestChecker, RejectsMissingAndUnknownNestedStructFields) {
  expect_throws_with_message<ct::RequestError>(
      [] {
        parse_request(person_schema, R"(getId(person={id=1, name="A"}))");
      },
      "missing field email"
  );

  expect_throws_with_message<ct::RequestError>(
      [] {
        parse_request(person_schema, R"(getId(person={id=1, name="A", email="a@b", age=20}))");
      },
      "unknown field age"
  );

  expect_throws_with_message<ct::RequestError>(
      [] {
        parse_request(nested_schema, R"(getLength(segment={p1={x=0, y=0, label="A"}, p2={x=1, y=1}, label="s"}))");
      },
      "missing field label"
  );
}

TEST(RequestChecker, ChecksIntegerBoundsForAllIntegerTypes) {
  constexpr std::string_view schema_text = R"(
    fn setI32 -> int32 { int32 value; }
    fn setI64 -> int64 { int64 value; }
    fn setU32 -> uint32 { uint32 value; }
    fn setU64 -> uint64 { uint64 value; }
  )";

  EXPECT_NO_THROW(parse_request(schema_text, R"(setI32(value=-2147483648))"));
  EXPECT_NO_THROW(parse_request(schema_text, R"(setI32(value=2147483647))"));
  EXPECT_NO_THROW(parse_request(schema_text, R"(setI64(value=-9223372036854775808))"));
  EXPECT_NO_THROW(parse_request(schema_text, R"(setI64(value=9223372036854775807))"));
  EXPECT_NO_THROW(parse_request(schema_text, R"(setU32(value=4294967295))"));
  EXPECT_NO_THROW(parse_request(schema_text, R"(setU64(value=18446744073709551615))"));

  expect_throws_with_message<ct::RequestError>(
      [&] {
        parse_request(schema_text, R"(setI32(value=-2147483649))");
      },
      "does not fit int32"
  );

  expect_throws_with_message<ct::RequestError>(
      [&] {
        parse_request(schema_text, R"(setI32(value=2147483648))");
      },
      "does not fit int32"
  );

  expect_throws_with_message<ct::RequestError>(
      [&] {
        parse_request(schema_text, R"(setU32(value=-1))");
      },
      "does not fit uint32"
  );

  expect_throws_with_message<ct::RequestError>(
      [&] {
        parse_request(schema_text, R"(setU32(value=4294967296))");
      },
      "does not fit uint32"
  );

  expect_throws_with_message<ct::RequestError>(
      [&] {
        parse_request(schema_text, R"(setU64(value=-1))");
      },
      "does not fit uint64"
  );
}

TEST(Serialization, SerializesAllBuiltinTypesInFunctionArgumentOrder) {
  constexpr std::string_view schema_text = R"(
    fn getAllTypes -> string {
      int32 i32;
      int64 i64;
      uint32 u32;
      uint64 u64;
      string text;
    }
  )";

  EXPECT_EQ(
      serialize(
          schema_text,
          "getAllTypes("
          "text=\"AZ\", "
          "u64=18446744073709551615, "
          "u32=4294967295, "
          "i64=-9223372036854775808, "
          "i32=-2147483648)"
      ),
      bytes({
          0x92, 0xf4, 0x0f, 0x00, // XXH32("getAllTypes")
          0x80, 0x00, 0x00, 0x00, // int32 min
          0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, // int64 min
          0xff, 0xff, 0xff, 0xff, // uint32 max
          0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, // uint64 max
          0x00, 0x00, 0x00, 0x02, 'A',  'Z',
      })
  );
}

TEST(Serialization, SerializesNestedStructArgumentInSchemaFieldOrder) {
  constexpr std::string_view schema_text = R"(
    struct Product {
      uint32 id;
    }

    struct OrderItem {
      Product product;
      uint32 quantity;
    }

    fn getQuantity -> uint32 {
      OrderItem item;
    }
  )";

  EXPECT_EQ(
      serialize(schema_text, R"(getQuantity(item={quantity=2, product={id=35}}))"),
      bytes({
          0xbc,
          0xd1,
          0x86,
          0x86, // XXH32("getQuantity")
          0x00,
          0x00,
          0x00,
          0x23, // item.product.id = 35
          0x00,
          0x00,
          0x00,
          0x02, // item.quantity = 2
      })
  );
}

TEST(Serialization, SerializesTwoSequentialRequestsWithoutSharedState) {
  const ct::Schema schema = parse_schema(person_schema);

  const ct::Request first_request =
      ct::parser::parse(R"(getId(person={id=200, name="Egor", email="cool@gmail.com"}))", schema);
  const ct::Request second_request =
      ct::parser::parse(R"(getId(person={id=225, name="Egor", email="cool@gmail.com"}))", schema);

  EXPECT_EQ(
      ct::serialization::serialize_request(schema, first_request),
      bytes({
          0x69, 0x5d, 0xff, 0xb3, // XXH32("getId")
          0x00, 0x00, 0x00, 0xc8, 0x00, 0x00, 0x00, 0x04, 'E', 'g', 'o', 'r', 0x00, 0x00, 0x00,
          0x0e, 'c',  'o',  'o',  'l',  '@',  'g',  'm',  'a', 'i', 'l', '.', 'c',  'o',  'm',
      })
  );
  EXPECT_EQ(
      ct::serialization::serialize_request(schema, second_request),
      bytes({
          0x69, 0x5d, 0xff, 0xb3, // XXH32("getId")
          0x00, 0x00, 0x00, 0xe1, 0x00, 0x00, 0x00, 0x04, 'E', 'g', 'o', 'r', 0x00, 0x00, 0x00,
          0x0e, 'c',  'o',  'o',  'l',  '@',  'g',  'm',  'a', 'i', 'l', '.', 'c',  'o',  'm',
      })
  );
}

TEST(Deserialization, DeserializesBuiltinReturnValues) {
  EXPECT_EQ(deserialize(R"(fn echoString -> string {})", R"(echoString())", serialized_string("hello")), R"("hello")");

  EXPECT_EQ(deserialize(R"(fn minI32 -> int32 {})", R"(minI32())", bytes({0x80, 0x00, 0x00, 0x00})), "-2147483648");

  EXPECT_EQ(
      deserialize(R"(fn maxI64 -> int64 {})", R"(maxI64())", bytes({0x7f, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff})),
      "9223372036854775807"
  );

  EXPECT_EQ(
      deserialize(R"(fn getU64 -> uint64 {})", R"(getU64())", bytes({0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff})),
      "18446744073709551615"
  );
}

TEST(Deserialization, DeserializesNestedStructWithNamesAndFieldOrder) {
  EXPECT_EQ(
      deserialize(
          nested_schema,
          R"(makeSegment())",
          bytes({
              0x00, 0x00, 0x00, 0x01, 0xff, 0xff, 0xff, 0xfe, 0x00, 0x00, 0x00, 0x01, 'A',  0x00, 0x00, 0x00, 0x03,
              0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x01, 'B',  0x00, 0x00, 0x00, 0x03, 's',  'e',  'g',
          })
      ),
      R"(Segment{p1=Point{x=1, y=-2, label="A"}, p2=Point{x=3, y=4, label="B"}, label="seg"})"
  );
}

TEST(Deserialization, RejectsTruncatedAndExtraBytes) {
  expect_throws_with_message<ct::deserialization::DeserializerError>(
      [] {
        deserialize(R"(fn echoString -> string {})", R"(echoString())", bytes({0x00, 0x00, 0x00, 0x05, 'h', 'i'}));
      },
      "response ended unexpectedly"
  );

  expect_throws_with_message<ct::deserialization::DeserializerError>(
      [] {
        deserialize(R"(fn getI64 -> int64 {})", R"(getI64())", bytes({0x00, 0x00, 0x00, 0x00, 0x01}));
      },
      "response ended unexpectedly"
  );

  expect_throws_with_message<ct::deserialization::DeserializerError>(
      [] {
        deserialize(R"(fn minI32 -> int32 {})", R"(minI32())", bytes({0x00, 0x00, 0x00, 0x01, 0xff}));
      },
      "response has extra bytes"
  );
}

TEST(Autocomplete, CompletesFunctionNameAndFirstStructField) {
  EXPECT_EQ(autocomplete("getI"), std::optional<std::string>("getId(person={id="));
}

TEST(Autocomplete, CompletesOnlyCommonUnambiguousPrefix) {
  EXPECT_EQ(autocomplete("g"), std::optional<std::string>("get"));
  EXPECT_EQ(autocomplete("get"), std::nullopt);
}

TEST(Autocomplete, CompletesNoArgumentFunction) {
  EXPECT_EQ(autocomplete("pi"), std::optional<std::string>("ping()"));
}

TEST(Autocomplete, CompletesNextStructFieldAfterIntegerAndStringValues) {
  EXPECT_EQ(autocomplete("getId(person={id=42"), std::optional<std::string>("getId(person={id=42, name="));
  EXPECT_EQ(
      autocomplete("getName(person={id=7, name=\"Ann\""),
      std::optional<std::string>("getName(person={id=7, name=\"Ann\"})")
  );
}

TEST(Autocomplete, DoesNotCompleteInvalidOrAlreadyCompleteRequest) {
  EXPECT_EQ(autocomplete("unknown"), std::nullopt);
  EXPECT_EQ(autocomplete(R"(getName(person={id=7, name="Ann"}))"), std::nullopt);
}

TEST(SchemaParser, ParsesEmptySchema) {
  const ct::Schema schema = parse_schema("");

  EXPECT_TRUE(schema.structs().empty());
  EXPECT_TRUE(schema.functions().empty());
}

TEST(SchemaParser, ParsesIdentifiersWithUnderscoresAndDigits) {
  const ct::Schema schema = parse_schema(R"(
    struct _Point2 {
      int32 x1;
      uint64 y_2;
    }

    fn get_2 -> _Point2 {
      _Point2 p_2;
    }
  )");

  const ct::Struct* point = schema.find_struct("_Point2");
  ASSERT_NE(point, nullptr);
  ASSERT_EQ(point->fields().size(), 2U);
  EXPECT_EQ(point->fields()[0].name(), "x1");
  EXPECT_EQ(point->fields()[1].name(), "y_2");

  const ct::Function* function = schema.find_function("get_2");
  ASSERT_NE(function, nullptr);
  EXPECT_EQ(function->return_type().str(), "_Point2");
  ASSERT_EQ(function->args().size(), 1U);
  EXPECT_EQ(function->args()[0].name(), "p_2");
}

TEST(SchemaParser, RejectsMalformedSchemaSyntax) {
  expect_throws_with_message<ct::SchemaError>(
      [] {
        parse_schema(R"(
      struct Point {
        int32 x
      }
    )");
      },
      "failed to parse schema"
  );

  expect_throws_with_message<ct::SchemaError>(
      [] {
        parse_schema(R"(
      fn ping string {}
    )");
      },
      "failed to parse schema"
  );
}

TEST(SchemaChecker, RejectsEveryBuiltinAsStructName) {
  for (std::string_view builtin : {"int32", "int64", "uint32", "uint64", "string"}) {
    SCOPED_TRACE(builtin);
    expect_throws_with_message<ct::SchemaError>(
        [builtin] {
          parse_schema("struct " + std::string(builtin) + " {}");
        },
        "struct name conflicts with builtin type"
    );
  }
}

TEST(SchemaChecker, RejectsUnknownTypesInFieldsAndArguments) {
  expect_throws_with_message<ct::SchemaError>(
      [] {
        parse_schema(R"(
      struct Wrapper {
        Missing field;
      }
    )");
      },
      "unknown type Missing"
  );

  expect_throws_with_message<ct::SchemaError>(
      [] {
        parse_schema(R"(
      fn useMissing -> int32 {
        Missing value;
      }
    )");
      },
      "unknown type Missing"
  );
}

TEST(SchemaChecker, AllowsDeepNonRecursiveStructChain) {
  EXPECT_NO_THROW(parse_schema(R"(
    struct Leaf {
      string text;
    }

    struct Middle {
      Leaf leaf;
    }

    struct Root {
      Middle middle;
    }

    fn read -> Root {}
  )"));
}

TEST(RequestParser, ParsesZeroArgumentFunctionAndEmptyStructValues) {
  constexpr std::string_view schema_text = R"(
    struct Empty {}

    fn ping -> string {}

    fn take -> string {
      Empty empty;
    }
  )";

  const ct::Request ping = parse_request(schema_text, R"(ping())");
  EXPECT_EQ(ping.function_name(), "ping");
  EXPECT_TRUE(ping.args().empty());

  const ct::Request unnamed = parse_request(schema_text, R"(take(empty={}))");
  const ct::RequestValue* unnamed_value = unnamed.find_arg("empty");
  ASSERT_NE(unnamed_value, nullptr);
  const ct::RequestStructValue* unnamed_struct = unnamed_value->struct_value();
  ASSERT_NE(unnamed_struct, nullptr);
  EXPECT_FALSE(unnamed_struct->type_name().has_value());
  EXPECT_TRUE(unnamed_struct->fields().empty());

  const ct::Request named = parse_request(schema_text, R"(take(empty=Empty{}))");
  const ct::RequestValue* named_value = named.find_arg("empty");
  ASSERT_NE(named_value, nullptr);
  const ct::RequestStructValue* named_struct = named_value->struct_value();
  ASSERT_NE(named_struct, nullptr);
  ASSERT_TRUE(named_struct->type_name().has_value());
  EXPECT_EQ(*named_struct->type_name(), "Empty");
  EXPECT_TRUE(named_struct->fields().empty());
}

TEST(RequestParser, RejectsMalformedRequestSyntax) {
  expect_throws_with_message<ct::RequestError>(
      [] {
        parse_request(R"(fn ping -> string {})", R"(ping()");
      },
      "failed to parse request"
  );

  expect_throws_with_message<ct::RequestError>(
      [] {
        parse_request(R"(fn echo -> string { string value; })", R"(echo(value="x",))");
      },
      "failed to parse request"
  );

  expect_throws_with_message<ct::RequestError>(
      [] {
        parse_request(R"(fn echo -> string { string value; })", R"(echo(value="unterminated))");
      },
      "failed to parse request"
  );
}

TEST(RequestParser, RejectsDuplicateArgumentsWhileParsing) {
  expect_throws_with_message<ct::RequestError>(
      [] {
        parse_request(
            R"(
      fn sum -> int32 {
        int32 left;
        int32 right;
      }
    )",
            R"(sum(left=1, right=2, left=3))"
        );
      },
      "duplicate argument left"
  );
}

TEST(RequestChecker, AcceptsStructsWithOmittedOrMatchingExplicitTypeName) {
  EXPECT_NO_THROW(parse_request(person_schema, R"(getId(person={id=1, name="A", email="a@b"}))"));
  EXPECT_NO_THROW(parse_request(person_schema, R"(getId(person=Person{id=1, name="A", email="a@b"}))"));
}

TEST(RequestChecker, RejectsStructWhereBuiltinExpectedAndBuiltinWhereStructExpected) {
  expect_throws_with_message<ct::RequestError>(
      [] {
        parse_request(R"(fn echo -> string { string value; })", R"(echo(value={}))");
      },
      "expected string in argument value"
  );

  expect_throws_with_message<ct::RequestError>(
      [] {
        parse_request(person_schema, R"(getId(person=42))");
      },
      "expected struct Person in argument person"
  );
}

TEST(RequestChecker, RejectsNestedExplicitStructNameMismatch) {
  expect_throws_with_message<ct::RequestError>(
      [] {
        parse_request(nested_schema, R"(
      getLength(segment={
        p1=Segment{x=0, y=0, label="bad"},
        p2={x=1, y=1, label="B"},
        label="s"
      })
    )");
      },
      "expected struct Point got Segment"
  );
}

TEST(RequestChecker, RejectsAdditionalIntegerOverflowCases) {
  constexpr std::string_view schema_text = R"(
    fn setI64 -> int64 { int64 value; }
    fn setU64 -> uint64 { uint64 value; }
  )";

  expect_throws_with_message<ct::RequestError>(
      [&] {
        parse_request(schema_text, R"(setI64(value=9223372036854775808))");
      },
      "does not fit int64"
  );

  expect_throws_with_message<ct::RequestError>(
      [&] {
        parse_request(schema_text, R"(setI64(value=-9223372036854775809))");
      },
      "does not fit int64"
  );

  expect_throws_with_message<ct::RequestError>(
      [&] {
        parse_request(schema_text, R"(setU64(value=18446744073709551616))");
      },
      "invalid integer literal"
  );
}

TEST(RequestChecker, RejectsEmptyStructWhenRequiredFieldsAreMissing) {
  expect_throws_with_message<ct::RequestError>(
      [] {
        parse_request(person_schema, R"(getId(person={}))");
      },
      "missing field id"
  );
}

TEST(Serialization, SerializesZeroArgumentRequestAsOnlyFunctionHash) {
  EXPECT_EQ(serialize(R"(fn ping -> string {})", R"(ping())"), bytes({0x40, 0x86, 0xd9, 0xbc}));
}

TEST(Serialization, SerializesEmptyStringsAndArgumentsInSchemaOrder) {
  constexpr std::string_view schema_text = R"(
    fn concat -> string {
      string left;
      string right;
    }
  )";

  EXPECT_EQ(
      serialize(schema_text, R"(concat(right="", left="A"))"),
      bytes({
          0x3f,
          0x90,
          0x7e,
          0xa2, // XXH32("concat")
          0x00,
          0x00,
          0x00,
          0x01,
          'A',
          0x00,
          0x00,
          0x00,
          0x00,
      })
  );
}

TEST(Serialization, SerializesNegativeSignedNumbersAsTwosComplement) {
  constexpr std::string_view schema_text = R"(
    fn negative -> string {
      int32 small;
      int64 big;
    }
  )";

  EXPECT_EQ(
      serialize(schema_text, R"(negative(big=-1, small=-1))"),
      bytes({
          0x5a,
          0x69,
          0x03,
          0x76, // XXH32("negative")
          0xff,
          0xff,
          0xff,
          0xff,
          0xff,
          0xff,
          0xff,
          0xff,
          0xff,
          0xff,
          0xff,
          0xff,
      })
  );
}

TEST(Serialization, SerializeRequestToAppendsToExistingBuffer) {
  const ct::Schema schema = parse_schema(R"(fn ping -> string {})");
  const ct::Request request = ct::parser::parse(R"(ping())", schema);
  std::vector<std::byte> out = bytes({0xaa, 0xbb});

  ct::serialization::serialize_request_to(out, schema, request);

  EXPECT_EQ(out, bytes({0xaa, 0xbb, 0x40, 0x86, 0xd9, 0xbc}));
}

TEST(Serialization, SerializesDeeplyNestedStructsRecursively) {
  constexpr std::string_view schema_text = R"(
    struct Leaf {
      uint32 id;
    }

    struct Middle {
      string name;
      Leaf leaf;
    }

    struct Root {
      Middle middle;
      int32 delta;
    }

    fn save -> string {
      Root root;
    }
  )";

  EXPECT_EQ(
      serialize(schema_text, R"(save(root={delta=-2, middle={leaf={id=7}, name="box"}}))"),
      bytes({
          0xa0, 0x5f, 0x52, 0x71, // XXH32("save")
          0x00, 0x00, 0x00, 0x03, 'b', 'o', 'x', 0x00, 0x00, 0x00, 0x07, 0xff, 0xff, 0xff, 0xfe,
      })
  );
}

TEST(Deserialization, DeserializesEmptyStringAndEmptyStruct) {
  EXPECT_EQ(deserialize(R"(fn getText -> string {})", R"(getText())", bytes({0x00, 0x00, 0x00, 0x00})), R"("")");

  EXPECT_EQ(deserialize(R"(struct Empty {} fn getEmpty -> Empty {})", R"(getEmpty())", bytes({})), "Empty{}");
}

TEST(Deserialization, DeserializesAdditionalIntegerEdges) {
  EXPECT_EQ(deserialize(R"(fn maxU32 -> uint32 {})", R"(maxU32())", bytes({0xff, 0xff, 0xff, 0xff})), "4294967295");

  EXPECT_EQ(
      deserialize(R"(fn minI64 -> int64 {})", R"(minI64())", bytes({0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00})),
      "-9223372036854775808"
  );

  EXPECT_EQ(deserialize(R"(fn minusOne -> int32 {})", R"(minusOne())", bytes({0xff, 0xff, 0xff, 0xff})), "-1");
}

TEST(Deserialization, DeserializeValueCanReadSequentialValues) {
  const ct::Schema schema = parse_schema(R"(fn unused -> string {})");
  const std::vector<std::byte> response = bytes({
      0x00,
      0x00,
      0x00,
      0x01,
      0x00,
      0x00,
      0x00,
      0x02,
  });
  ct::deserialization::Deserializer deserializer(schema, response);

  EXPECT_EQ(deserializer.deserialize_value(ct::Type(ct::Builtin::uint32)), "1");
  EXPECT_EQ(deserializer.deserialize_value(ct::Type(ct::Builtin::uint32)), "2");
}

TEST(Deserialization, RejectsExtraBytesAfterEmptyStructResponse) {
  expect_throws_with_message<ct::deserialization::DeserializerError>(
      [] {
        deserialize(R"(struct Empty {} fn getEmpty -> Empty {})", R"(getEmpty())", bytes({0xff}));
      },
      "response has extra bytes"
  );
}

TEST(Deserialization, RejectsUnknownFunctionInManualRequest) {
  const ct::Schema schema = parse_schema(R"(fn ping -> string {})");
  const ct::Request request("missing", {});
  const std::vector<std::byte> response;
  ct::deserialization::Deserializer deserializer(schema, response);

  expect_throws_with_message<ct::deserialization::DeserializerError>(
      [&] {
        deserializer.deserialize_response(request);
      },
      "unknown function missing"
  );
}

TEST(Autocomplete, ReturnsSortedMatchingCandidates) {
  EXPECT_EQ(
      ct::autocomplete::complete_candidates("get", parse_schema(autocomplete_schema)),
      std::vector<std::string>({
          "getId(person={id=",
          "getName(person={id=",
      })
  );
}

TEST(Autocomplete, CompletesNestedStructFields) {
  const ct::Schema schema = parse_schema(nested_schema);

  EXPECT_EQ(
      ct::autocomplete::complete_request("getLength(segment={p1={x=1", schema),
      std::optional<std::string>("getLength(segment={p1={x=1, y=")
  );

  EXPECT_EQ(
      ct::autocomplete::complete_request(R"req(getLength(segment={p1={x=1, y=2, label="A")req", schema),
      std::optional<std::string>(R"req(getLength(segment={p1={x=1, y=2, label="A"}, p2={x=)req")
  );
}

TEST(Autocomplete, DoesNotCompleteUnfinishedPlaceholderValues) {
  EXPECT_EQ(autocomplete(R"(getId(person={id=-))"), std::nullopt);
  EXPECT_EQ(autocomplete(R"(getId(person={id=42, name="Ann))"), std::nullopt);
  EXPECT_EQ(autocomplete(R"(getId(person={id=42, name=Ann))"), std::nullopt);
}

TEST(Autocomplete, CompletesDifferentNoArgumentFunctionsIndependently) {
  const ct::Schema schema = parse_schema(R"(
    fn ping -> string {}
    fn pong -> string {}
  )");

  EXPECT_EQ(ct::autocomplete::complete_request("pi", schema), std::optional<std::string>("ping()"));
  EXPECT_EQ(ct::autocomplete::complete_request("po", schema), std::optional<std::string>("pong()"));
  EXPECT_EQ(ct::autocomplete::complete_request("p", schema), std::nullopt);
}

TEST(ReplNoTty, DoesNotCallClientForInvalidRequests) {
  constexpr std::string_view schema_text = R"(
    fn echo -> string {
      string value;
    }
  )";

  int calls = 0;
  const std::string output = run_repl_no_tty(
      schema_text,
      "unknown()\necho(value=1)\n",
      [&](ct::rpc::Client::Request) -> ct::rpc::Client::Response {
        ++calls;
        return serialized_string("must not be used");
      }
  );

  EXPECT_EQ(calls, 0);
  EXPECT_EQ(
      output,
      "Error: unknown function unknown\n"
      "Error: expected string in argument value\n"
  );
}

TEST(ReplNoTty, PrintsDeserializerErrorsToStdoutAndContinues) {
  constexpr std::string_view schema_text = R"(
    fn echo -> string {
      string value;
    }
  )";

  int calls = 0;
  const std::string output = run_repl_no_tty(
      schema_text,
      "echo(value=\"bad\")\necho(value=\"ok\")\n",
      [&](ct::rpc::Client::Request) -> ct::rpc::Client::Response {
        ++calls;
        if (calls == 1) {
          return bytes({0x00, 0x00, 0x00, 0x05, 'h', 'i'});
        }
        return serialized_string("ok");
      }
  );

  EXPECT_EQ(calls, 2);
  EXPECT_EQ(
      output,
      "Error: response ended unexpectedly\n"
      "\"ok\"\n"
  );
}

TEST(ReplNoTty, ProducesNoOutputAndNoRpcCallsForEmptyInput) {
  int calls = 0;
  const std::string output =
      run_repl_no_tty(R"(fn ping -> string {})", "", [&](ct::rpc::Client::Request) -> ct::rpc::Client::Response {
        ++calls;
        return serialized_string("unexpected");
      });

  EXPECT_EQ(calls, 0);
  EXPECT_TRUE(output.empty());
}

TEST(ReplNoTty, SendsSerializedRequestsAndPrintsDeserializedResponses) {
  constexpr std::string_view schema_text = R"(
    fn getId -> int32 {
      int32 value;
    }
  )";

  int calls = 0;
  const std::string output = run_repl_no_tty(
      schema_text,
      "getId(value=200)\ngetId(value=225)\n",
      [&](ct::rpc::Client::Request request) -> ct::rpc::Client::Response {
        ++calls;
        if (calls == 1) {
          EXPECT_EQ(
              std::vector<std::byte>(request.begin(), request.end()),
              bytes({0x69, 0x5d, 0xff, 0xb3, 0x00, 0x00, 0x00, 0xc8})
          );
          return int32_response(200);
        }
        if (calls == 2) {
          EXPECT_EQ(
              std::vector<std::byte>(request.begin(), request.end()),
              bytes({0x69, 0x5d, 0xff, 0xb3, 0x00, 0x00, 0x00, 0xe1})
          );
          return int32_response(225);
        }
        throw ct::rpc::Exception("unexpected extra RPC call");
      }
  );

  EXPECT_EQ(calls, 2);
  EXPECT_EQ(output, "200\n225\n");
}

TEST(ReplNoTty, PrintsErrorsToStdoutAndContinuesAfterBadLines) {
  constexpr std::string_view schema_text = R"(
    fn echo -> string {
      string value;
    }

    fn explode -> string {
      string value;
    }
  )";

  int calls = 0;
  const std::string output = run_repl_no_tty(
      schema_text,
      "unknown()\necho(value=42)\necho(value=\"ok\")\nexplode(value=\"boom\")\necho(value=\"last\")\n",
      [&](ct::rpc::Client::Request) -> ct::rpc::Client::Response {
        ++calls;
        if (calls == 1) {
          return serialized_string("ok");
        }
        if (calls == 2) {
          throw ct::rpc::Exception("server is down");
        }
        if (calls == 3) {
          return serialized_string("last");
        }
        throw ct::rpc::Exception("unexpected extra RPC call");
      }
  );

  EXPECT_EQ(calls, 3);
  EXPECT_EQ(
      output,
      "Error: unknown function unknown\n"
      "Error: expected string in argument value\n"
      "\"ok\"\n"
      "Error: server is down\n"
      "\"last\"\n"
  );
}

} // namespace ct_test
