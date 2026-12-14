#pragma once

#include <cstdio>

template <typename T>
struct Vec2 {
  T x;
  T y;

  constexpr bool operator==(const Vec2& other) const noexcept {
    return x == other.x && y == other.y;
  }

  constexpr Vec2 operator+(const Vec2& vec2) const noexcept {
    return {x + vec2.x, y + vec2.y};
  }

  constexpr Vec2 operator-(const Vec2& vec2) const noexcept {
    return {x - vec2.x, y - vec2.y};
  }

  constexpr Vec2 operator*(const Vec2& vec2) const noexcept {
    return {x * vec2.x, y * vec2.y};
  }

  constexpr Vec2 operator/(const Vec2& vec2) const noexcept {
    return {x / vec2.x, y / vec2.y};
  }

  constexpr Vec2 operator*(T s) const noexcept {
    return {x * s, y * s};
  }

  constexpr Vec2 operator/(T s) const noexcept {
    return {x / s, y / s};
  }

  constexpr Vec2 operator-() const noexcept {
    return {-x, -y};
  }

  constexpr Vec2& operator+=(const Vec2& o) noexcept {
    x += o.x;
    y += o.y;
    return *this;
  }

  constexpr Vec2& operator-=(const Vec2& o) noexcept {
    x -= o.x;
    y -= o.y;
    return *this;
  }

  constexpr Vec2& operator*=(T s) noexcept {
    x *= s;
    y *= s;
    return *this;
  }

  constexpr Vec2& operator/=(T s) noexcept {
    x /= s;
    y /= s;
    return *this;
  }

  constexpr T dot(const Vec2& o) const noexcept {
    return x * o.x + y * o.y;
  }

  constexpr T lengthSq() const noexcept {
    return dot(*this);
  }

  template <typename PrintFn>
  constexpr void print(PrintFn printFn) const noexcept {
    std::printf("Vec2 {\n  x: ");
    printFn(x);
    std::printf("\n  y: ");
    printFn(y);
    std::printf("\n}\n");
  }
};

template <typename T>
constexpr Vec2<T> operator*(T s, const Vec2<T>& v) noexcept {
  return v * s;
}

template <typename T>
struct Vec3 {
  T x;
  T y;
  T z;

  constexpr bool operator==(const Vec3& other) const noexcept {
    return x == other.x && y == other.y && z == other.z;
  }

  constexpr Vec3 operator+(const Vec3& vec3) const noexcept {
    return {x + vec3.x, y + vec3.y, z + vec3.z};
  }

  constexpr Vec3 operator-(const Vec3& vec3) const noexcept {
    return {x - vec3.x, y - vec3.y, z - vec3.z};
  }

  constexpr Vec3 operator*(const Vec3& vec3) const noexcept {
    return {x * vec3.x, y * vec3.y, z * vec3.z};
  }

  constexpr Vec3 operator/(const Vec3& vec3) const noexcept {
    return {x / vec3.x, y / vec3.y, z / vec3.z};  // z used to be multiplied
  }

  constexpr Vec3 operator*(T s) const noexcept {
    return {x * s, y * s, z * s};
  }
  constexpr Vec3 operator/(T s) const noexcept {
    return {x / s, y / s, z / s};
  }
  constexpr Vec3 operator-() const noexcept {
    return {-x, -y, -z};
  }
  constexpr Vec3& operator+=(const Vec3& o) noexcept {
    x += o.x;
    y += o.y;
    z += o.z;
    return *this;
  }
  constexpr Vec3& operator-=(const Vec3& o) noexcept {
    x -= o.x;
    y -= o.y;
    z -= o.z;
    return *this;
  }
  constexpr Vec3& operator*=(T s) noexcept {
    x *= s;
    y *= s;
    z *= s;
    return *this;
  }
  constexpr Vec3& operator/=(T s) noexcept {
    x /= s;
    y /= s;
    z /= s;
    return *this;
  }
  constexpr T dot(const Vec3& o) const noexcept {
    return x * o.x + y * o.y + z * o.z;
  }
  constexpr Vec3 cross(const Vec3& o) const noexcept {
    return {y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x};
  }
  constexpr T lengthSq() const noexcept {
    return dot(*this);
  }

  template <typename PrintFn>
  constexpr void print(PrintFn printFn) const noexcept {
    std::printf("Vec3 {\n  x: ");
    printFn(x);
    std::printf("\n  y: ");
    printFn(y);
    std::printf("\n  z: ");
    printFn(z);
    std::printf("\n}\n");
  }
};

template <typename T>
constexpr Vec3<T> operator*(T s, const Vec3<T>& v) noexcept {
  return v * s;
}
