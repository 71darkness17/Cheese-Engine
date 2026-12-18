#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>

#if defined(_WIN32)
#if defined(CheeseEngine_EXPORTS)
#define CHEESE_API __declspec(dllexport)
#else
#define CHEESE_API __declspec(dllimport)
#endif
#else
#define CHEESE_API __attribute__((visibility("default")))
#endif

namespace cheese {

/// Pixels from the top left. Positive Y points down.
struct Vec2 {
  float x = 0, y = 0;
  bool operator==(const Vec2&) const = default;
};

/// Opaque sRGB color, one byte per channel.
struct Color {
  std::uint8_t r = 0, g = 0, b = 0;
  bool operator==(const Color&) const = default;
};

namespace colors {
inline constexpr Color white{255, 255, 255};
inline constexpr Color black{0, 0, 0};
inline constexpr Color red{255, 0, 0};
inline constexpr Color green{0, 255, 0};
inline constexpr Color blue{0, 0, 255};
inline constexpr Color yellow{255, 255, 0};
}  // namespace colors

/// By default a shape is visual only. Use fixed() for walls and dynamic() for moving bodies.
struct Body {
  enum class Type { None, Fixed, Dynamic };
  Type type         = Type::None;
  float mass        = 1;
  float friction    = 0;
  float restitution = 0;

  static constexpr Body fixed() {
    return {Type::Fixed, 0, 0, 1};
  }
  static constexpr Body dynamic(float mass = 1, float friction = 0, float restitution = 0) {
    return {Type::Dynamic, mass, friction, restitution};
  }
};

enum class Key {
  Left,
  Right,
  Up,
  Down,
  Space,
  Escape,
  Enter,
  A,
  B,
  C,
  D,
  E,
  F,
  G,
  H,
  I,
  J,
  K,
  L,
  M,
  N,
  O,
  P,
  Q,
  R,
  S,
  T,
  U,
  V,
  W,
  X,
  Y,
  Z
};

struct Settings {
  std::string title = "Cheese Engine";
  int width         = 960;
  int height        = 540;
  Color background  = colors::white;
  Vec2 gravity{};
};

namespace detail {
struct Scene;
}

/// A copyable reference to a shape owned by a Game. Deleting a handle leaves its shape alive.
class CHEESE_API Shape {
public:
  Shape() = default;
  [[nodiscard]] bool valid() const noexcept;
  void remove();

  [[nodiscard]] Vec2 position() const;
  void setPosition(Vec2 center);
  void move(Vec2 offset);
  [[nodiscard]] Color color() const;
  void setColor(Color color);
  [[nodiscard]] bool touches(const Shape& other) const;

  /// Motion controls require a dynamic body. Forces act for a single tick.
  [[nodiscard]] Vec2 velocity() const;
  void setVelocity(Vec2 velocity);
  void applyForce(Vec2 force);
  void applyImpulse(Vec2 impulse);
  [[nodiscard]] bool grounded() const;

private:
  friend class Game;
  Shape(const std::shared_ptr<detail::Scene>& scene, std::uint64_t id);
  std::shared_ptr<detail::Scene> owner() const;
  std::weak_ptr<detail::Scene> scene_;
  std::uint64_t id_ = 0;
};

/// One scene, with an optional window. Construction and step() need no display.
class CHEESE_API Game {
public:
  static constexpr float timeStep = 1.f / 120.f;

  explicit Game(Settings settings = {});
  ~Game();
  Game(const Game&)            = delete;
  Game& operator=(const Game&) = delete;

  Shape square(Vec2 center, float side, Color color = colors::black, Body body = {});
  Shape rectangle(Vec2 center, Vec2 size, Color color = colors::black, Body body = {});
  Shape circle(Vec2 center, float radius, Color color = colors::black, Body body = {});

  void setGravity(Vec2 acceleration);
  [[nodiscard]] bool down(Key key) const;
  [[nodiscard]] bool pressed(Key key) const;
  void close();

  /// Run update(dt) before each physics tick. Escape closes the window.
  int run(const std::function<void(float)>& update = {});
  /// Advance exactly one tick outside run(), e.g. in unit tests.
  void step();

private:
  std::shared_ptr<detail::Scene> scene_;
};

}  // namespace cheese

#undef CHEESE_API
