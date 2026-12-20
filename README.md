# field-reflection

[![CI](https://github.com/yosh-matsuda/field-reflection/actions/workflows/tests.yml/badge.svg)](https://github.com/yosh-matsuda/field-reflection/actions/workflows/tests.yml)
[![vcpkg](https://img.shields.io/vcpkg/v/field-reflection)](https://github.com/microsoft/vcpkg/tree/master/ports/field-reflection)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)

**Reflect C++ structs and enums with one header.** Visit the fields of an aggregate by name, compare two objects field by field, and convert enums to and from strings. No macros, registration, or changes to your types.

Start with **C++20** and the standard library. With **C++26 static reflection**, the same code uses `std::meta` and can also inspect inherited fields. Compilers that support [annotations](#annotations-c26-backend-only) let you read them at compile time.

[Quick start](#quick-start) · [Install with vcpkg](#vcpkg) · [Other installation methods](#other-installation-methods) · [Compilers](#requirements) · [Backends](#backends) · [Examples](#examples) · [API reference](#api-reference) · [Performance](#performance)

## Quick start

Which settings changed? Give `for_each_field` two objects and it visits matching fields together. The callback gets each field's name and both values in their original type.

```cpp
#include <field_reflection.hpp>
#include <iostream>
#include <string>
#include <string_view>
#include <type_traits>

enum class log_level { debug, info, error };
struct settings
{
    std::string host;
    int port;
    log_level level;
};

int main()
{
    using namespace field_reflection;
    const settings before{"localhost", 8080, log_level::info};
    const settings after{"localhost", 443, log_level::debug};

    for_each_field(before, after, []<typename T>(std::string_view name, const T& a, const T& b) {
        if (a == b) return;
        std::cout << name << ": ";
        if constexpr (std::is_enum_v<T>)
            std::cout << enum_name(a) << " -> " << enum_name(b) << '\n';
        else
            std::cout << a << " -> " << b << '\n';
    });
}
```

```text
port: 8080 -> 443
level: info -> debug
```

The unchanged `host` is skipped. Add another comparable, printable field to `settings` and the same callback picks it up.

## Features

With `using namespace field_reflection;` and the types above:

| Task | Expression | Result |
| --- | --- | --- |
| [Count fields](#field_count) | `field_count<settings>` | `3` |
| [Get a name](#field_name) | `field_name<settings, 1>` | `"port"` |
| [Get a type](#field_type) | `field_type<settings, 1>` | `int` |
| [Read a value](#get_field) | `get_field<1>(before)` | `8080` |
| [Parse an enum](#enum-names-and-values) | `enum_cast<log_level>("info")` | `std::optional` holding `log_level::info` |
| [List enum names](#enum-names-and-values) | `enum_names<log_level>` | `{"debug", "info", "error"}` |

These operations work in constant expressions when their inputs do. You can also [modify fields](#set_field), [test a predicate across fields](#for_each_field-all_of_field-any_of_field), or [make a tuple](#to_tuple).

## Installation

### vcpkg

The [vcpkg port](https://github.com/microsoft/vcpkg/tree/master/ports/field-reflection) is **`field-reflection`** (hyphen). The CMake package and C++ namespace are **`field_reflection`** (underscore).

Run `vcpkg add port field-reflection` in an existing manifest project, or start with this `vcpkg.json`:

```json
{
  "dependencies": ["field-reflection"]
}
```

For a complete example, save the [quick start](#quick-start) as `main.cpp` and use this `CMakeLists.txt`:

```cmake
cmake_minimum_required(VERSION 3.16)
project(example LANGUAGES CXX)

find_package(field_reflection CONFIG REQUIRED)
add_executable(example main.cpp)
target_link_libraries(example PRIVATE field_reflection::field_reflection)
```

With `VCPKG_ROOT` pointing to an up-to-date [vcpkg installation](https://learn.microsoft.com/vcpkg/get_started/get-started), configure and build from the project directory:

```sh
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
cmake --build build
```

The toolchain installs the dependency from the manifest. The target sets the include path and requires at least C++20. Run `./build/example` with a single-config generator on Linux or macOS.

In classic mode, run `vcpkg install field-reflection` instead of adding a manifest.

### Other installation methods

**Single header.** Copy [field_reflection.hpp](include/field_reflection.hpp) to your include path and compile as C++20 or later. On MSVC, add `/Zc:preprocessor` when compiling without the CMake target.

**CMake FetchContent.** Pin a [release](https://github.com/yosh-matsuda/field-reflection/releases) in your project:

```cmake
include(FetchContent)
FetchContent_Declare(
  field_reflection
  GIT_REPOSITORY https://github.com/yosh-matsuda/field-reflection.git
  GIT_TAG v1.1.1)
FetchContent_MakeAvailable(field_reflection)
target_link_libraries(your_target PRIVATE field_reflection::field_reflection)
```

**Vendored source.** If you keep a checkout in `field-reflection/`, use:

```cmake
add_subdirectory(field-reflection)
target_link_libraries(your_target PRIVATE field_reflection::field_reflection)
```

For an installed package, use the same `find_package` and `target_link_libraries` calls as in the [vcpkg example](#vcpkg).

## Requirements

| Compiler | C++20 backend | C++26 backend |
| --- | --- | --- |
| GCC | 11 or later | 16 or later, with `-std=c++26 -freflection` |
| Clang | 15 or later | – |
| MSVC | 19.37 (Visual Studio 2022 17.7) or later | – |
| clang-cl | 17 or later | – |

Clang with libc++ requires libc++ 16 or later. The CMake target enables the standard-conforming preprocessor (`/Zc:preprocessor`) on MSVC.

The C++20 backend supports up to 100 fields, excludes base classes, and searches for enumerators in `[-128, 128]` by default. See [C++20 limitations](#known-limitations-of-the-c20-backend) and [backend differences](#differences-between-the-backends) for the details.

## Why field-reflection?

Use the same visitor for a type you own and a third-party aggregate. A serializer can check `field_namable<T>` before walking a struct, then use `enum_name` for any enum it encounters. See the [tiny JSON writer](#a-tiny-json-writer) for the pattern, or [cpp-yyjson](https://github.com/yosh-matsuda/cpp-yyjson) for a JSON library that uses it.

If you only need fields or only need enums, these libraries also work without registration:

| | field-reflection | [Boost.PFR](https://github.com/boostorg/pfr) | [magic_enum](https://github.com/Neargye/magic_enum) | [enchantum](https://github.com/ZXShady/enchantum) |
| --- | --- | --- | --- | --- |
| Fields of structs | count, names, types, values | count, names (C++20), types, values | – | – |
| Enumerators | names and values | – | names and values | names and values |
| Minimum standard | C++20 | C++14 | C++17 | C++17 |
| C++26 static reflection | automatic | experimental, opt-in | on the master branch | automatic |

Comparison as of October 2026: Boost 1.92, magic_enum v0.9.8, and enchantum at commit `6ada6cb`. All four libraries are header-only.

### Performance

In the examples measured on x86-64 Linux, `for_each_field` and `all_of_field` at `-O2` compiled to the same instructions as hand-written member access, apart from the order of independent instructions. `enum_name` uses an index for consecutive values and binary search otherwise.

| Workload | Added compile time per type | Added binary size per type |
| --- | ---: | ---: |
| Visit 8 fields by name | 19–23 ms | 357–616 B |
| Convert an enum with 10 values to and from strings | 9–14 ms | 221–271 B |

The ranges cover GCC 15 and Clang 22 in C++20 and GCC 16 in C++26 with `-freflection`. Including the header alone took 0.23–0.34 s.

<details>
<summary>Measurement details</summary>

The compile time added per type is the slope between 10 and 200 types in one translation unit (`-c -O0`, best of 3):

| Added compile time per type | GCC 15, C++20 | Clang 22, C++20 | GCC 16, C++26 with `-freflection` |
| --- | ---: | ---: | ---: |
| Struct with 8 fields, `for_each_field` with names | 23 ms | 19 ms | 20 ms |
| &nbsp;&nbsp;Boost.PFR `for_each_field_with_name` | 22 ms | 27 ms | 18 ms |
| Enum with 10 enumerators, `enum_name` and `enum_cast` | 14 ms | 14 ms | 9 ms |
| &nbsp;&nbsp;magic_enum | 68 ms | 102 ms | 17 ms |
| &nbsp;&nbsp;enchantum | 16 ms | 17 ms | 18 ms |

For example, 100 such structs add about 2 seconds. Including the header takes 0.23 s with GCC 15, 0.30 s with Clang 22, and 0.34 s with GCC 16 and `-freflection`. Without static reflection, field-reflection and enchantum search the enumerators in [-128, 128], and magic_enum in [-128, 127]; enchantum takes 19–21 ms per enum with its default range [-256, 256].

The binary size added per type is the sum of the sections for code, data, unwind information, and relocations (`-O2`, stripped):

| Added size per type | GCC 15, C++20 | Clang 22, C++20 | GCC 16, C++26 with `-freflection` |
| --- | ---: | ---: | ---: |
| Struct with 8 fields, `for_each_field` with names | 368 B | 616 B | 357 B |
| &nbsp;&nbsp;Boost.PFR `for_each_field_with_name` | 371 B | 616 B | 350 B |
| Enum with 10 enumerators, `enum_name` and `enum_cast` | 271 B | 244 B | 221 B |
| &nbsp;&nbsp;magic_enum | 736 B | 857 B | 829 B |
| &nbsp;&nbsp;enchantum | 440 B | 375 B | 525 B |

The libraries are Boost.PFR at commit `562a0cb`, magic_enum at commit `5de969c`, which uses static reflection with GCC 16, and enchantum at commit `6ada6cb`. Clang 22 uses libstdc++ 15.

</details>

## Backends

The header selects the backend based on compiler and standard library support. With GCC 16 and the header in `include/`, you can build the [same program](#quick-start) either way:

```sh
g++ -std=c++20 -Iinclude main.cpp -o example
g++ -std=c++26 -freflection -Iinclude main.cpp -o example
```

* **C++20** uses aggregate initialization to discover fields and parses compiler-generated function signatures (`__PRETTY_FUNCTION__` or `__FUNCSIG__`) for names.
* **C++26** uses [standard reflection (P2996)](https://wg21.link/p2996) when both `__cpp_impl_reflection` and `__cpp_lib_reflection` are defined. It supports base classes, removes the library's field count and enum range limits, and offers [options](#reflect_options) for non-aggregates, non-public members, and bit-fields. [Annotations](#annotations-c26-backend-only) have a separate feature check.

### Differences between the backends

For ordinary aggregates, field counts, types, and names stay the same. Use these [concepts](#concepts) to check which operations are available for a particular type:

| Concept | What you can get |
| --- | --- |
| `field_countable<T>` | the number of fields |
| `field_referenceable<T>` | also the types and values of the fields |
| `field_namable<T>` | also the names of the fields |

For example, you can count bit-fields by default, but you cannot bind them to references. An anonymous union has no field name.

The C++26 backend accepts more types and finds more enumerators. Code such as `if constexpr (field_namable<T>)` may therefore take a different branch. Two cases can also produce different results for types that the C++20 backend accepts:

* a class whose first base class is constructible from an argument of any type, which the C++20 backend cannot distinguish from a class without bases;
* compiler extensions such as flexible array members.

<details>
<summary>Compare support for specific types, base classes, bit-fields, and enum aliases</summary>

| Type shape | C++20 backend | C++26 backend |
| --- | --- | --- |
| Aggregate with ordinary data members | `field_namable` | `field_namable` |
| Empty aggregate (including `std::monostate`) | `field_namable` | `field_namable` |
| Aggregate with C array data members | `field_namable` | `field_namable` |
| Aggregate with more than 100 fields | none | `field_namable` |
| Aggregate with lvalue reference data members | `field_referenceable` | `field_namable` |
| Aggregate with rvalue reference data members | none | `field_namable` |
| Aggregate with `volatile` data members | `field_referenceable` on GCC, `field_namable` otherwise | `field_namable` |
| Aggregate with a member whose type rejects arguments of arbitrary types (e.g., a deleted constructor template) | none | `field_namable` |
| Aggregate with base classes | none | `field_namable`; the fields of the bases come first in declaration order |
| Aggregate with a non-aggregate base class | none | none (`field_namable` with `non_aggregate`) |
| Aggregate with an anonymous union | `field_countable` (none with GCC 11 and 12) | `field_referenceable`; the anonymous member is a single field without a name |
| Aggregate with bit-fields | `field_countable` (compile error with Clang 15) | `field_countable` (`field_namable` with `bit_fields`) |
| Non-aggregate class | none | none (`field_namable` with `non_aggregate`) |
| Union, C array, tuple-like type, non-class type | none | none |

"none" means that the type satisfies no concept. See [Concepts](#concepts) for the conditions on base classes.

The enum API also differs:

| Enumeration | C++20 backend | C++26 backend |
| --- | --- | --- |
| Enumerator out of [`enum_range<E>`](#enum-names-and-values) | no name | named |
| `enum_cast` with the name of an alias (an enumerator with the same value as a previous one) | `std::nullopt` | the value |

</details>

### Configuration macros

Use the same reflection flags and configuration macros across translation units. The backends live in separate inline namespaces, but inconsistent settings can still give your own templates different definitions and violate the one-definition rule.

| Macro | Description |
| --- | --- |
| `FIELD_RFL_DISABLE_STD_REFLECTION` | Define it as empty or a nonzero value before including the header to use the C++20 backend even if C++26 reflection is available. Defining it as `0` keeps the C++26 backend. |
| `FIELD_RFL_STD_REFLECTION` | Defined by the header to `1` if the C++26 backend is used, and to `0` otherwise. Do not define it yourself. |
| `FIELD_RFL_ANNOTATIONS` | Defined by the header to `1` if the [annotation API](#annotations-c26-backend-only) is available, and to `0` otherwise. |

## API Reference

All names below are in `field_reflection`. Field indices start at zero. The C++26 backend visits base classes recursively in declaration order before the derived class's own fields.

| Task | API |
| --- | --- |
| Check or extend type support | [Concepts](#concepts), [`reflect_options`](#reflect_options) |
| Inspect a type without an instance | [`type_name`](#type_name), [`field_count`](#field_count), [`field_name`](#field_name), [`field_type`](#field_type) |
| Access values | [`get_field`](#get_field), [`set_field`](#set_field), [`to_tuple`](#to_tuple) |
| Visit one or two objects | [`for_each_field`, `all_of_field`, `any_of_field`](#for_each_field-all_of_field-any_of_field) |
| Work with enums | [`enum_count`, `enum_values`, `enum_names`, `enum_name`, `enum_cast`, `enum_range`](#enum-names-and-values) |
| Read C++26 annotations | [Fields, types, and enumerators](#annotations-c26-backend-only) |

### Concepts

```cpp
template <typename T, reflect_options Opts = reflect_options{}>
concept field_countable;
template <typename T, reflect_options Opts = reflect_options{}>
concept field_referenceable;
template <typename T, reflect_options Opts = reflect_options{}>
concept field_namable;
```

Choose the least restrictive concept your code needs. `field_namable` implies `field_referenceable`, which implies `field_countable`. If you provide overloads for named and unnamed access, overload resolution prefers the more specific concept.

| Concept | Enables | Additional requirements |
| --- | --- | --- |
| `field_countable` | `field_count`, field annotations when available | By default, `T` is an [aggregate](https://en.cppreference.com/w/cpp/types/is_aggregate) class type that is neither a union nor a tuple-like type (a type for which `std::tuple_size<T>` is defined, e.g., `std::array`). |
| `field_referenceable` | `field_type`, `get_field`, `set_field`, `to_tuple`, and the visitors | `T` has no bit-field. |
| `field_namable` | `field_name` and the visitors with names | All fields have distinct names, i.e., no anonymous member and no field of a base class hidden by a field with the same name. |

The backends add the following conditions:

* C++20 backend: `T` has no base class, and the number of fields is at most `min(100, sizeof(T) * CHAR_BIT)`, where each element of a C array data member counts as a field. `field_referenceable` also requires no anonymous union, and `field_namable` also requires no reference member (and no `volatile` member on GCC).
* C++26 backend: all base classes recursively satisfy the same conditions and are neither duplicated nor virtual. The [options](#reflect_options) allow non-aggregate classes, private and protected members, and bit-fields.

See [Differences between the backends](#differences-between-the-backends) for the results for typical types.

### `reflect_options`

```cpp
struct reflect_options
{
    bool non_aggregate = false;  // allow non-aggregate classes
    bool non_public = false;     // include private and protected members and bases
    bool bit_fields = false;     // allow bit-fields (accessed by value)
};
```

Options let the C++26 backend reflect more types without changing the results for types supported by default. The C++20 backend accepts the same options and ignores them.

* `non_aggregate`: Allow classes with user-declared constructors and other non-aggregates.
* `non_public`: Together with `non_aggregate`, include private and protected data members and bases. Without this option, the backend rejects such classes rather than reflecting only the public part. **Writing these fields bypasses access control and can violate class invariants.**
* `bit_fields`: Allow value access to bit-fields. `get_field` returns a copy, `set_field` assigns a value, and [visitors](#for_each_field-all_of_field-any_of_field) can modify a copy that is written back after the call.

Pass the same options to the concept and the operation. Put them after the index in `get_field<0, opts>(p)` and `set_field<0, opts>(p, value)`, or first in `for_each_field<opts>(p, func)` and `to_tuple<opts>(p)`. Overloads without options retain the v0.3 template parameters, such as `get_field<N, T>(t)`.

For example, to inspect private coordinates with the C++26 backend:

```cpp
class point
{
    int x_ = 0, y_ = 0;
public:
    point(int x, int y) : x_(x), y_(y) {}
};

constexpr auto opts = reflect_options{.non_aggregate = true, .non_public = true};
static_assert(!field_namable<point>);
static_assert(field_namable<point, opts>);
static_assert(field_name<point, 0, opts> == "x_");

int x_coordinate(const point& p)
{
    return get_field<0, opts>(p);
}
```

<details>
<summary>Why are only aggregates reflected by default?</summary>

An aggregate can be initialized directly from its members. For other classes, the data members may not describe the public value:

* Its author defines how to construct it. For example, `struct meters { double value; meters(double v); };` is meant to be constructed from a number, not from `{"value": ...}`.
* Many non-aggregate classes are not data, e.g., lambdas, function objects, and `std::allocator<T>`. They would be reflected as empty structs.

Enable `non_aggregate` only for the types whose members represent their values.

</details>

### `field_count`

```cpp
template <typename T, reflect_options Opts = reflect_options{}>
requires field_countable<T, Opts>
constexpr std::size_t field_count;
```

The number of fields, including zero for an empty aggregate. A C array member is one field, even though its elements count separately toward the [C++20 limit](#known-limitations-of-the-c20-backend).

### `field_name`

```cpp
template <typename T, std::size_t N, reflect_options Opts = reflect_options{}>
requires field_namable<T, Opts> && (N < field_count<T, Opts>)
constexpr std::string_view field_name;
```

The name of field `N` as written in the declaration, such as `"port"` for `field_name<settings, 1>`.

### `field_type`

```cpp
template <typename T, std::size_t N, reflect_options Opts = reflect_options{}>
requires field_referenceable<T, Opts> && (N < field_count<T, Opts>)
using field_type;
```

The type of field `N`. If `T` is cv-qualified, the field type has the same cv-qualifiers unless it is a reference or a `mutable` member.

No instance, copy, or move is needed. You can inspect non-copyable and non-movable fields, or fields of packed aggregates (e.g., `__attribute__((packed))`) that cannot bind to ordinary references.

### `get_field`

For an lvalue, `get_field` returns a reference to the field, except for bit-fields, which it returns by value. For an rvalue, it returns a value and moves the field when possible. The rvalue overloads are `noexcept` if the move or copy does not throw.

<details>
<summary>Overloads and constraints</summary>

```cpp
// U = std::remove_cvref_t<T>

// lvalue reference (const or non-const)
template <std::size_t N, typename T>
requires field_referenceable<U> && (N < field_count<U>)
constexpr decltype(auto) get_field(T& t) noexcept;
template <std::size_t N, reflect_options Opts, typename T>
requires field_referenceable<U, Opts> && (N < field_count<U, Opts>)
constexpr decltype(auto) get_field(T& t) noexcept;

// rvalue reference
template <std::size_t N, typename T>
requires field_referenceable<U> && (N < field_count<U>) &&
         /* the field is not a C array */
constexpr auto get_field(T&& t) noexcept(/* field construction does not throw */);
template <std::size_t N, reflect_options Opts, typename T>
requires field_referenceable<U, Opts> && (N < field_count<U, Opts>) &&
         /* the field is not a C array */
constexpr auto get_field(T&& t) noexcept(/* field construction does not throw */);
```

</details>

### `set_field`

```cpp
// U = std::remove_cvref_t<T>
template <std::size_t N, typename T, typename V>
requires field_referenceable<U> && (N < field_count<U>) &&
         /* value is assignable to the field */
constexpr void set_field(T& t, V&& value);
template <std::size_t N, reflect_options Opts, typename T, typename V>
requires field_referenceable<U, Opts> && (N < field_count<U, Opts>) &&
         /* value is assignable to the field */
constexpr void set_field(T& t, V&& value);
```

Assign `value` to field `N`. This is equivalent to `get_field<N, Opts>(t) = std::forward<V>(value)` except that it also works with bit-fields.

```cpp
settings config{"localhost", 8080, log_level::info};
set_field<1>(config, 443);
get_field<2>(config) = log_level::debug;
```

### `for_each_field`, `all_of_field`, `any_of_field`

Visit fields in order. Pass one object to inspect its fields, or two objects of the same type to compare corresponding fields as in the [quick start](#quick-start). The objects may differ in cv-qualification and value category.

| Function | Result | Stops when |
| --- | --- | --- |
| `for_each_field` | `void` | All fields have been visited |
| `all_of_field` | `true` if every field passes | The predicate returns `false` |
| `any_of_field` | `true` if any field passes | The predicate returns `true` |

The callback must accept every field. It can take the values alone or, for a `field_namable` type, a `std::string_view` name followed by the values. If both forms work, the library prefers values alone. Predicates must return a result convertible to `bool`.

```cpp
// List field names without having to print every possible field type.
for_each_field(before, [](std::string_view name, const auto&) {
    std::cout << name << '\n';
});

const bool changed = any_of_field(before, after, [](const auto& a, const auto& b) {
    return a != b;
});
```

<details>
<summary>Overloads and constraints</summary>

```cpp
// unary operation (U = std::remove_cvref_t<T>)
template <typename T, typename Func>
requires field_referenceable<U> && /* visitor for every field */
constexpr void for_each_field(T&& t, Func&& func);
template <typename T, typename Func>
requires field_referenceable<U> && /* predicate for every field */
constexpr bool all_of_field(T&& t, Func&& func);
template <typename T, typename Func>
requires field_referenceable<U> && /* predicate for every field */
constexpr bool any_of_field(T&& t, Func&& func);

// binary operation (U1 = std::remove_cvref_t<T1>, U2 = std::remove_cvref_t<T2>)
template <typename T1, typename T2, typename Func>
requires field_referenceable<U1> && std::is_same_v<U1, U2> && /* visitor for every field pair */
constexpr void for_each_field(T1&& t1, T2&& t2, Func&& func);
template <typename T1, typename T2, typename Func>
requires field_referenceable<U1> && std::is_same_v<U1, U2> && /* predicate for every field pair */
constexpr bool all_of_field(T1&& t1, T2&& t2, Func&& func);
template <typename T1, typename T2, typename Func>
requires field_referenceable<U1> && std::is_same_v<U1, U2> && /* predicate for every field pair */
constexpr bool any_of_field(T1&& t1, T2&& t2, Func&& func);

// with options, e.g., for_each_field<opts>(t, func)
template <reflect_options Opts, typename T, typename Func>
requires field_referenceable<U, Opts> && /* visitor for every field */
constexpr void for_each_field(T&& t, Func&& func);
// ...
```

Fields are passed as lvalues for lvalue objects and as rvalues for rvalue objects. With `bit_fields` enabled, an lvalue object's bit-field is passed as a local copy. For a non-`const` object, the library writes the copy back when the callback returns or exits by an exception. Changes are not visible in the object until then.

</details>

### `to_tuple`

```cpp
// U = std::remove_cvref_t<T>
template <typename T>
requires field_referenceable<U> && /* see below */
constexpr std::tuple<...> to_tuple(T&& t);
template <reflect_options Opts, typename T>
requires field_referenceable<U, Opts> && /* see below */
constexpr std::tuple<...> to_tuple(T&& t);
```

`to_tuple(before)` produces a `std::tuple<std::string, int, log_level>` for the [quick start](#quick-start) type. The tuple uses the field types, so reference members remain references. Value members are copied from lvalues or moved from rvalues when possible. Use `to_tuple(std::move(t))` for move-only fields such as `std::unique_ptr`.

`to_tuple` excludes C array members and, with the C++26 backend, anonymous members. If a tuple element cannot be constructed from its field, use `get_field` or a visitor instead.

### `type_name`

```cpp
template <typename T>
constexpr std::string_view type_name;
```

Get the name of the type `T`, e.g., `"my_struct"` or `"ns::my_struct"`. The exact spelling depends on the compiler, especially for templates and standard library types.

### Enum names and values

Use `enum_name` for display and `enum_cast` for parsing. An unknown value returns an empty string; an unknown name returns `std::nullopt`.

```cpp
enum class color { red = 1, green = 2, blue = 4 };

static_assert(enum_count<color> == 3);
static_assert(enum_names<color>[1] == "green");
static_assert(enum_name(color::blue) == "blue");
static_assert(enum_name(static_cast<color>(3)).empty());
static_assert(enum_cast<color>("red") == color::red);
```

`enum_values<E>` lists distinct values in ascending order. `enum_names<E>` gives the corresponding names, using the first declared name for each value. An enum with no enumerators has empty arrays.

<details>
<summary>Declarations and default search range</summary>

```cpp
template <typename E>
constexpr std::size_t enum_count;
template <typename E>
constexpr std::array<std::remove_cv_t<E>, enum_count<E>> enum_values;
template <typename E>
constexpr std::array<std::string_view, enum_count<E>> enum_names;

template <typename E>
constexpr std::string_view enum_name(E value) noexcept;
template <typename E>
constexpr std::optional<std::remove_cv_t<E>> enum_cast(std::string_view name) noexcept;

template <typename E>
struct enum_range
{
    static constexpr int min = -128;
    static constexpr int max = 128;
};
```

</details>

**Aliases and range.** With C++26 reflection, `enum_cast` also accepts aliases and the backend sees every enumerator. The C++20 backend recognizes only the first name for each value and searches `[-128, 128]` by default, clamped to the underlying type. Specialize `enum_range` before the first lookup to cover other values. Wider ranges take longer to compile.

```cpp
enum class status { ok = 200, not_found = 404 };

template <>
struct field_reflection::enum_range<status>
{
    static constexpr int min = 200;
    static constexpr int max = 404;
};

static_assert(enum_name(status::not_found) == "not_found");
```

### Annotations (C++26 backend only)

Check `#if FIELD_RFL_ANNOTATIONS` before using [annotations (P3394)](https://wg21.link/p3394). For a known annotation type `A`, the singular APIs return the first match as `std::optional<A>`. The plural APIs return `std::array<A, K>` with all `K` matches in declaration order.

| Declaration | First match | All matches |
| --- | --- | --- |
| Field `N` of `T` | `field_annotation<T, N, A>` | `field_annotations<T, N, A>` |
| Type `T` | `type_annotation<T, A>` | `type_annotations<T, A>` |
| Enumerator `enum_names<E>[I]` | `enumerator_annotation<E, I, A>` | `enumerator_annotations<E, I, A>` |

Field annotations require only `field_countable`, so they work for bit-fields without enabling value access. An enum alias has no separate entry in `enum_names`, so these APIs cannot retrieve its annotations.

<details>
<summary>Declarations and constraints</summary>

```cpp
template <typename T, std::size_t N, reflect_options Opts = reflect_options{}>
requires field_countable<T, Opts> && (N < field_count<T, Opts>)
constexpr std::array<std::meta::info, /* number of annotations */> field_annotation_infos;
template <typename T, std::size_t N, typename A, reflect_options Opts = reflect_options{}>
requires field_countable<T, Opts> && (N < field_count<T, Opts>)
constexpr std::array<A, /* number of annotations */> field_annotations;
template <typename T, std::size_t N, typename A, reflect_options Opts = reflect_options{}>
requires field_countable<T, Opts> && (N < field_count<T, Opts>)
constexpr std::optional<A> field_annotation;

template <typename T, typename A>
constexpr std::array<A, /* number of annotations */> type_annotations;
template <typename T, typename A>
constexpr std::optional<A> type_annotation;

template <typename E, std::size_t I, typename A>
requires std::is_enum_v<E> && (I < enum_count<E>)
constexpr std::array<A, /* number of annotations */> enumerator_annotations;
template <typename E, std::size_t I, typename A>
requires std::is_enum_v<E> && (I < enum_count<E>)
constexpr std::optional<A> enumerator_annotation;
```

</details>

**Read a known annotation type.** An annotation must be a value of a structural type. To store a string, use `std::define_static_string`:

```cpp
struct alias_name
{
    const char* name;
    consteval alias_name(std::string_view n) : name(std::define_static_string(n)) {}
};

struct [[= alias_name("User")]] user
{
    [[= alias_name("ID")]] int id;
    std::string name;
};

static_assert(std::string_view(field_annotation<user, 0, alias_name>->name) == "ID");
static_assert(!field_annotation<user, 1, alias_name>.has_value());
static_assert(std::string_view(type_annotation<user, alias_name>->name) == "User");

enum class color
{
    red [[= alias_name("Red")]],
    green,
};

static_assert(std::string_view(enumerator_annotation<color, 0, alias_name>->name) == "Red");
static_assert(!enumerator_annotation<color, 1, alias_name>.has_value());
```

**Inspect annotations of different types.** `field_annotation_infos` is available in the development header, not in v1.1.1. It uses the same field indices and options as `field_annotations`, including inherited fields. At compile time, you can inspect each `std::meta::info` before extracting its value. The array preserves declaration order and is empty for an unannotated field.

```cpp
struct record
{
    [[= 1, = true, = 2]] int id;
};

constexpr auto infos = field_annotation_infos<record, 0>;
static_assert(std::meta::remove_cvref(std::meta::type_of(infos[1])) == ^^bool);
static_assert(std::meta::extract<int>(infos[2]) == 2);
static_assert(field_annotations<record, 0, int> == std::array{1, 2});
```

## Examples

* [Write nested structs and enums as JSON](#a-tiny-json-writer)
* [Parse a command-line option and list valid values](#parsing-an-enum-from-a-string)
* [Format a struct with `std::format`](#formatting-with-stdformat-c23)

### A tiny JSON writer

Use `field_namable` to decide when to recurse into a struct and `enum_name` to print a symbolic value. This example assumes simple strings and finite numbers; it omits JSON escaping and error handling. For a complete serializer, see [cpp-yyjson](https://github.com/yosh-matsuda/cpp-yyjson).

```cpp
#include <field_reflection.hpp>
#include <iostream>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

using namespace field_reflection;

template <typename T>
void write_json(std::ostream& os, const T& value)
{
    if constexpr (std::is_enum_v<T>)
        os << '"' << enum_name(value) << '"';
    else if constexpr (std::is_arithmetic_v<T>)
        os << value;
    else if constexpr (std::is_convertible_v<const T&, std::string_view>)
        os << '"' << std::string_view(value) << '"';
    else if constexpr (field_namable<T>)
    {
        os << '{';
        const char* separator = "";
        for_each_field(value, [&](std::string_view name, const auto& field) {
            os << std::exchange(separator, ",") << '"' << name << "\":";
            write_json(os, field);
        });
        os << '}';
    }
}

enum class role { member, admin };

struct account
{
    std::string name;
    role access;
};

struct team
{
    std::string name;
    account leader;
    int size;
};

int main()
{
    write_json(std::cout, team{"core", {"Alice", role::admin}, 3});
}
```

```json
{"name":"core","leader":{"name":"Alice","access":"admin"},"size":3}
```

### Parsing an enum from a string

Keep the error message in sync with the enum by listing `enum_names` when parsing fails.

```cpp
#include <field_reflection.hpp>
#include <iostream>

enum class log_level { debug, info, warning, error };

int main(int argc, char* argv[])
{
    const auto level = field_reflection::enum_cast<log_level>(argc > 1 ? argv[1] : "info");
    if (!level)
    {
        std::cerr << "log level must be one of:";
        for (auto name : field_reflection::enum_names<log_level>) std::cerr << ' ' << name;
        std::cerr << '\n';
        return 1;
    }
    std::cout << "log level: " << field_reflection::enum_name(*level) << '\n';
}
```

### Formatting with `std::format` (C++23)

Opt in by specializing `reflect_format` for each type you want to print. The formatter uses the type name and visits the fields in order.

```cpp
#include <field_reflection.hpp>
#include <format>
#include <print>
#include <string_view>
#include <utility>

template <typename T>
constexpr bool reflect_format = false;

template <typename T>
requires reflect_format<T>
struct std::formatter<T>
{
    constexpr auto parse(std::format_parse_context& ctx) { return ctx.begin(); }

    auto format(const T& t, std::format_context& ctx) const
    {
        auto out = std::format_to(ctx.out(), "{}{{", field_reflection::type_name<T>);
        auto separator = "";
        field_reflection::for_each_field(t, [&](std::string_view name, const auto& value) {
            out = std::format_to(out, "{}.{}={}", std::exchange(separator, ", "), name, value);
        });
        return std::format_to(out, "}}");
    }
};

struct point
{
    int x;
    int y;
};

template <>
constexpr bool reflect_format<point> = true;

int main()
{
    std::println("{}", point{1, 2});  // point{.x=1, .y=2}
}
```

## Known limitations of the C++20 backend

**Fields**

* The limit is `min(100, sizeof(T) * CHAR_BIT)`. Each element of a C array member counts toward this limit.
* Classes with base classes are unsupported. An aggregate also fails all three concepts if aggregate initialization cannot determine its field count, for example because a member has a deleted or constrained constructor template that rejects arbitrary arguments.
* Bit-fields and anonymous unions normally allow only `field_countable`. Clang 15 reports a compile error when checking `field_referenceable` for bit-fields. On GCC 11 and 12, an aggregate with an anonymous union fails even `field_countable`.
* Field names are unavailable for reference members and, on GCC, `volatile` members.

**Enums**

* Only enumerators within [`enum_range<E>`](#enum-names-and-values) have names.
* On Clang, a scoped enum nested in a class template (e.g., `S<int>::E`) may appear empty if its definition has not been instantiated before the first lookup. Declare the enum at namespace scope or name one of its enumerators before using the enum API.

## License

field-reflection is distributed under the [MIT License](LICENSE).

## Acknowledgments

[visit_struct](https://github.com/cbeck88/visit_struct) inspired the macro-free field visitor, and field-reflection reimplements parts of the reflection functionality of [reflect-cpp](https://github.com/getml/reflect-cpp). The C++20 field-counting implementation draws on [Boost.PFR](https://github.com/boostorg/pfr).
