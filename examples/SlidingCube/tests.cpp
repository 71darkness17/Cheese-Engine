#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string_view>

#include "game.hpp"

namespace {
using namespace sliding;

void check(bool ok, const char* message) {
  if (!ok)
    throw std::runtime_error(message);
}

void tick(Level& level, int direction, bool jump) {
  level.control(direction, jump);
  level.game.step();
}

void run(Level& game, int direction, int ticks) {
  for (int i = 0; i < ticks; ++i) tick(game, direction, false);
}

void test(std::string_view name) {
  Level game(2, name == "friction" ? 0.f : 0.6f);
  if (name == "rest") {
    run(game, 0, 1200);
    check(game.player.grounded(), "The player fell through the platform");
    check(game.player.position().x == 480 && game.player.velocity() == cheese::Vec2{},
          "The resting player drifted");
  } else if (name == "slide") {
    run(game, 1, 24);
    const float x = game.player.position().x;
    check(x > 480 && game.player.velocity().x > 0, "The player did not move right");
    run(game, 0, 60);
    const float distance = game.player.position().x - x;
    check(distance > 69 && distance < 72, "Unexpected stopping distance");
    check(game.player.velocity().x == 0, "Friction did not stop the player");
  } else if (name == "jump") {
    tick(game, 0, true);
    const float vy = game.player.velocity().y;
    check(vy < 0 && !game.player.grounded(), "Jump did not lift the player");
    tick(game, 0, true);
    check(game.player.velocity().y > vy, "A second jump was allowed in mid-air");
    float height = 0;
    for (int i = 0; i < 120; ++i) {
      tick(game, 0, false);
      height = std::max(height, groundY - game.player.position().y);
    }
    check(height > 159 && height < 162, "Unexpected jump height");
    check(game.player.grounded(), "The player did not land");
    tick(game, 0, true);
    check(game.player.velocity().y < 0, "Jump after landing failed");
  } else if (name == "left_wall" || name == "right_wall") {
    const int dir     = name == "left_wall" ? -1 : 1;
    const float limit = dir == -1 ? 100.f : 860.f;
    for (int i = 0; i < 360; ++i) {
      tick(game, dir, i == 90);
      check((game.player.position().x - limit) * dir < 2.f, "The player crossed the wall");
    }
    check(std::abs(game.player.position().x - limit) < 0.3f, "The player did not reach the wall");
    check(game.player.velocity().x == 0 && game.player.grounded(), "Wall contact is unstable");
    run(game, -dir, 12);
    check((game.player.position().x - limit) * dir < -5, "The player got stuck to the wall");
  } else if (name == "mass") {
    Level heavy(4);
    run(game, 1, 12);
    run(heavy, 1, 12);
    check(std::abs(game.player.velocity().x - 180.f) < 0.01f, "Wrong acceleration");
    check(std::abs(heavy.player.velocity().x - 90.f) < 0.01f, "Mass did not affect motion");
  } else if (name == "friction") {
    run(game, -1, 12);
    run(game, 0, 60);
    check(std::abs(game.player.velocity().x + 180.f) < 0.01f, "Unexpected drag on ice");
  } else {
    throw std::invalid_argument("Unknown test");
  }
}
}  // namespace

int main(int argc, char** argv) {
  try {
    if (argc != 2)
      throw std::invalid_argument("Expected one test name");
    test(argv[1]);
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
