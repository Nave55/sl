#pragma once

#include <cstddef>
#include <tuple>
#include <type_traits>
#include <utility>

template <size_t I, typename T>
struct TupleLeaf {
  [[no_unique_address]] T value;

  constexpr TupleLeaf() = default;

  template <typename U>
    requires(!std::is_same_v<std::remove_cvref_t<U>, TupleLeaf>)
  constexpr explicit TupleLeaf(U&& v)
      : value(std::forward<U>(v)) {}
};

template <size_t I, typename T, typename... Ts>
struct NthType {
  using Type = typename NthType<I - 1, Ts...>::Type;
};

template <typename T, typename... Ts>
struct NthType<0, T, Ts...> {
  using Type = T;
};

template <typename Seq, typename... Ts>
struct TupleImpl;

template <size_t... Is, typename... Ts>
struct TupleImpl<std::index_sequence<Is...>, Ts...> : TupleLeaf<Is, Ts>... {
  constexpr TupleImpl() = default;

  template <typename... Us>
    requires(sizeof...(Us) == sizeof...(Ts))
  constexpr explicit TupleImpl(Us&&... us)
      : TupleLeaf<Is, Ts>(std::forward<Us>(us))... {}
};

template <typename... Ts>
struct Tuple : TupleImpl<std::index_sequence_for<Ts...>, Ts...> {
  using Base = TupleImpl<std::index_sequence_for<Ts...>, Ts...>;

  template <size_t I>
  using Nth_t = typename NthType<I, Ts...>::Type;

  template <size_t I>
  using Leaf_t = TupleLeaf<I, Nth_t<I>>;

  constexpr Tuple() = default;

  template <typename... Us>
    requires(sizeof...(Us) == sizeof...(Ts) &&
             !(sizeof...(Ts) == 1 && (std::is_same_v<std::remove_cvref_t<Us>, Tuple> || ...)))
  constexpr explicit Tuple(Us&&... us)
      : Base(std::forward<Us>(us)...) {}

  template <size_t I>
  constexpr Nth_t<I>& get() & {
    static_assert(I < sizeof...(Ts));
    return static_cast<Leaf_t<I>&>(*this).value;
  }

  template <size_t I>
  constexpr const Nth_t<I>& get() const& {
    static_assert(I < sizeof...(Ts));
    return static_cast<const Leaf_t<I>&>(*this).value;
  }

  template <size_t I>
  constexpr Nth_t<I>&& get() && {
    static_assert(I < sizeof...(Ts));
    return std::move(static_cast<Leaf_t<I>&>(*this).value);
  }

  template <size_t I>
  constexpr const Nth_t<I>&& get() const&& {
    static_assert(I < sizeof...(Ts));
    return std::move(static_cast<const Leaf_t<I>&>(*this).value);
  }
};

// Deduction guide: Tuple t(1, 2.0f);  -> Tuple<int, float>
template <typename... Us>
Tuple(Us...) -> Tuple<Us...>;

// Free get + tuple protocol, so structured bindings work:
//   auto [a, b] = Tuple<int, float>(1, 2.0f);
template <size_t I, typename... Ts>
constexpr decltype(auto) get(Tuple<Ts...>& t) noexcept {
  return t.template get<I>();
}
template <size_t I, typename... Ts>
constexpr decltype(auto) get(const Tuple<Ts...>& t) noexcept {
  return t.template get<I>();
}
template <size_t I, typename... Ts>
constexpr decltype(auto) get(Tuple<Ts...>&& t) noexcept {
  return std::move(t).template get<I>();
}

template <typename... Ts>
struct std::tuple_size<Tuple<Ts...>> : std::integral_constant<size_t, sizeof...(Ts)> {};

template <size_t I, typename... Ts>
struct std::tuple_element<I, Tuple<Ts...>> {
  using type = typename NthType<I, Ts...>::Type;
};
