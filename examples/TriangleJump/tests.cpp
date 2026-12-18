#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string_view>

#include "game.hpp"

namespace {
using namespace triangle;

void check(bool ok, const char* message) {
  if (!ok)
    throw std::runtime_error(message);
}

void tick(Level& level, int direction = 0, bool jump = false, bool restart = false) {
  level.control(direction, jump, restart);
  level.game.step();
}

void checkLanding(const Level& level, std::size_t index) {
  const auto pos = level.player.position();
  const auto& platform = platforms[index];
  check(level.checkpoint == index, "Wrong checkpoint");
  check(level.player.grounded() && std::abs(pos.y + halfHeight - platform.top) < 1 &&
          std::abs(pos.x - platform.x) < platform.width / 2,
        "Player is not standing on the expected platform");
}

void jumpTo(Level& level, std::size_t index) {
  for (int i = 0; i < 120; ++i) {
    const bool right = level.player.position().x < platforms[index].x;
    tick(level, right, i == 0);
  }
  checkLanding(level, index);
}

void fallAndRespawn(Level& level, int direction) {
  const auto checkpoint = level.checkpoint;
  for (int i = 0; i < 180 && level.player.position().y - halfHeight < height; ++i)
    tick(level, direction);
  check(level.player.position().y - halfHeight >= height, "Player did not fall fully off-screen");
  tick(level);
  checkLanding(level, checkpoint);
  check(level.player.position().x == platforms[checkpoint].x, "Respawn missed the center");
  check(level.player.velocity() == cheese::Vec2{}, "Respawn did not reset velocity");
  for (int i = 0; i < 120; ++i) tick(level);
  checkLanding(level, checkpoint);
}

void test(std::string_view name) {
  Level level;
  checkLanding(level, 0);
  if (name == "jump") {
    tick(level, 0, true);
    check(level.player.velocity().y < 0 && !level.player.grounded(), "Jump failed");
    tick(level);
    const float vy = level.player.velocity().y;
    tick(level, 0, true);
    check(level.player.velocity().y > vy, "A second jump was allowed in mid-air");
    for (int i = 0; i < 120; ++i) tick(level);
    checkLanding(level, 0);
  } else if (name == "respawn") {
    fallAndRespawn(level, -1);
    fallAndRespawn(level, 1);
    jumpTo(level, 1);
    fallAndRespawn(level, 1);
  } else if (name == "course") {
    for (std::size_t i = 1; i < platforms.size(); ++i) {
      check(!level.finished, "The finish flag changed early");
      jumpTo(level, i);
    }
    check(level.finished, "Reaching the flag did not complete the level");
    fallAndRespawn(level, 1);
    tick(level, 0, false, true);
    checkLanding(level, 0);
    check(!level.finished, "Restart did not reset the finish flag");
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
