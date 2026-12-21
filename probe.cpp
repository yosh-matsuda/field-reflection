#include "field_reflection.hpp"
#include <iostream>

using namespace field_reflection;
enum class my_enum { red = 2, green = -1, blue = 1, alias = 2 };
enum plain { minus = -1, plus_one = 1, three = 3 };

template <auto... V>
void signatures()
{
    std::cout << "func " << __FUNCSIG__ << '\n';
    std::cout << "pack " << detail::get_enum_values_function_name<V...>() << '\n';
}

template <typename E, long long... I>
void check(std::integer_sequence<long long, I...>)
{
    using U = std::underlying_type_t<E>;
    constexpr auto d = detail::enum_name_detector::detector_value;
    std::cout << "type " << type_name<E> << " min " << detail::enum_range_min<E> << " count " << enum_count<E> << '\n';
    std::cout << "bit  " << detail::get_enum_function_name<std::bit_cast<E>(static_cast<U>(-1))>() << '\n';
    std::cout << "cast " << detail::get_enum_function_name<static_cast<E>(static_cast<U>(-1))>() << '\n';
    std::cout << "one  " << detail::get_enum_name<E,-1>() << '\n';
    signatures<d, d, std::bit_cast<E>(static_cast<U>(I-3))..., d>();
    signatures<d, d, static_cast<E>(static_cast<U>(I-3))..., d>();
    constexpr auto raw = detail::get_enum_values_function_name<d,d,std::bit_cast<E>(static_cast<U>(I-3))...,d>();
    constexpr auto cast = detail::get_enum_values_function_name<d,d,static_cast<E>(static_cast<U>(I-3))...,d>();
    std::cout << "raw  " << raw << '\n' << "conv " << cast << '\n';
    std::cout << "parsed " << detail::parse_enum_values_function_name<sizeof...(I)>(raw).count << ' '
              << detail::parse_enum_values_function_name<sizeof...(I)>(cast).count << '\n';
    for (auto s : enum_names<E>) std::cout << "name " << s << '\n';
}
template <typename U>
void check_type()
{
    enum class test : U { low = -3, neg = -1, zero = 0, pos = 1 };
    check<test>(std::make_integer_sequence<long long, 6>{});
}
int main()
{
    check<my_enum>(std::make_integer_sequence<long long, 7>{});
    check<plain>(std::make_integer_sequence<long long, 5>{});
    check_type<signed char>();
    check_type<short>();
    check_type<int>();
    check_type<long long>();
}
