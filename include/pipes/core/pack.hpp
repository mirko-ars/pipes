#pragma once

#include <cstddef>
#include <tuple>
#include <type_traits>
#include <utility>

namespace pipes {

template<
    template<typename...> typename Container,
    typename TTuple,
    typename Indices>
struct drop_last_type_impl;

template<
    template<typename...> typename Container,
    typename TTuple,
    std::size_t... I>
struct drop_last_type_impl<Container, TTuple, std::index_sequence<I...>>
{
    using type = Container<std::tuple_element_t<I, TTuple>...>;
};

template<template<typename...> typename Container, typename... Ts>
struct drop_last_type
{
    static constexpr std::size_t n = sizeof...(Ts);
    static constexpr std::size_t head_size = n > 0 ? n - 1 : 0;

    using type = typename drop_last_type_impl<
        Container,
        std::tuple<Ts...>,
        std::make_index_sequence<head_size>>::type;
};

template<typename... T>
struct last_type
{
    using type = typename decltype((std::type_identity<T>{}, ...))::type;
};

}  // namespace pipes
