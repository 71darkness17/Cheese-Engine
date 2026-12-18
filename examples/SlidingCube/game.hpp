#pragma once

#include <cheese/cheese.hpp>

namespace sliding {

constexpr float groundY = 416;

struct Level {
  cheese::Game game{{.title = "Sliding Cube - Cheese Engine", .gravity = {0, 1500}}};
  cheese::Shape player;

  explicit Level(float mass = 2, float friction = 0.6f) : mass(mass) {
    using namespace cheese;
    const Color wall{34, 46, 65};
    game.rectangle({480, 448}, {840, 24}, wall, Body::fixed());
    game.rectangle({70, 316}, {20, 240}, wall, Body::fixed());
    game.rectangle({890, 316}, {20, 240}, wall, Body::fixed());
    player = game.square({480, groundY}, 40, {32, 118, 243}, Body::dynamic(mass, friction));
  }

  /// Apply the same controls for both the keyboard and deterministic tests.
  void control(int direction, bool jump) {
    const bool onFloor = player.grounded();
    if (jump && onFloor)
      player.applyImpulse({0, -1400});
    if (direction == 0)
      return;

    constexpr float maxSpeed = 360;
    const float force        = onFloor ? 3600.f : 1600.f;
    auto velocity            = player.velocity();
    const float dv           = force * cheese::Game::timeStep / mass;
    if (direction * velocity.x + dv > maxSpeed)
      player.setVelocity({direction * (maxSpeed - dv), velocity.y});
    player.applyForce({direction * force, 0});
  }

private:
  float mass;
};

}  // namespace sliding
