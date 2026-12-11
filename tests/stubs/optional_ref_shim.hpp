#pragma once
// TEST STUB ONLY: GCC 13 lacks C++26 std::optional<T&>. Minimal stand-in so the
// headers compile here. Do not ship. (Technically UB to specialize, fine for tests.)
#include <optional>
namespace std {
template <typename T>
class optional<T&> {
  T* p = nullptr;
public:
  constexpr optional() noexcept = default;
  constexpr optional(nullopt_t) noexcept {}
  constexpr optional(T& r) noexcept : p(&r) {}
  constexpr bool has_value() const noexcept { return p; }
  constexpr explicit operator bool() const noexcept { return p; }
  constexpr T& value() const { return *p; }
  constexpr T& operator*() const noexcept { return *p; }
  constexpr T* operator->() const noexcept { return p; }
};
}
