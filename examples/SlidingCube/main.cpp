#include "game.hpp"

int main() {
  using cheese::Key;
  sliding::Level level;
  auto& game = level.game;
  return game.run([&](float) {
    const bool left  = game.down(Key::Left) || game.down(Key::A);
    const bool right = game.down(Key::Right) || game.down(Key::D);
    level.control(right - left, game.pressed(Key::Space));
  });
}
