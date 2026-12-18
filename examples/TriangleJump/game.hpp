#pragma once

#include <algorithm>
#include <array>
#include <cheese/cheese.hpp>
#include <cstddef>

namespace triangle {

inline constexpr int width = 1024, height = 576;
inline constexpr float halfWidth = 22, halfHeight = 20;

struct Platform {
  float x, top, width;
};

inline constexpr std::array<Platform, 6> platforms{{
  {110, 472, 124}, {278, 392, 110}, {452, 300, 104},
  {612, 352, 94},  {766, 256, 106}, {920, 168, 112},
}};

struct Level {
  cheese::Game game{{.title = "Triangle Jump", .width = width, .height = height,
                     .gravity = {0, 1600}}};
  cheese::Shape player;
  std::size_t checkpoint = 0;
  bool finished = false;

  Level() {
    using namespace cheese;
    for (std::size_t i = 0; i < platforms.size(); ++i) {
      const auto& p = platforms[i];
      floors[i] = game.rectangle({p.x, p.top + 10}, {p.width, 20}, colors::black, Body::fixed());
    }
    player = game.rectangle({}, {2 * halfWidth, 2 * halfHeight}, colors::yellow, Body::dynamic());
    respawn();
  }

  void control(int direction, bool jump, bool restart = false) {
    constexpr float dt = cheese::Game::timeStep;
    auto pos = player.position();
    if (restart || pos.y - halfHeight >= height) {
      if (restart) {
        checkpoint = 0;
        finished = false;
      }
      respawn();
      return;
    }

    // Allow a press just before landing or just after running off a ledge.
    jumpBuffer = jump ? 0.10f : std::max(0.f, jumpBuffer - dt);
    if (player.grounded()) {
      grace = 0.08f;
      for (std::size_t i = 0; i < floors.size(); ++i) {
        if (pos.y < platforms[i].top && player.touches(floors[i])) {
          checkpoint = i;
          if (i == floors.size() - 1)
            finished = true;
          break;
        }
      }
    } else {
      grace = std::max(0.f, grace - dt);
    }
    if (jumpBuffer > 0 && grace > 0) {
      player.setVelocity({0, -640});
      jumpBuffer = grace = 0;
    }
    pos.x = std::clamp(pos.x + direction * 300 * dt, halfWidth, width - halfWidth);
    player.setPosition(pos);
  }

private:
  std::array<cheese::Shape, platforms.size()> floors;
  float jumpBuffer = 0, grace = 0;

  void respawn() {
    const auto& p = platforms[checkpoint];
    player.setPosition({p.x, p.top - halfHeight});
    player.setVelocity({});
    jumpBuffer = grace = 0;
  }
};

}  // namespace triangle
