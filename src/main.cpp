#include <cheese/cheese.hpp>

int main() {
  using namespace cheese;
  Game game;
  game.square({200, 270}, 80, colors::blue);
  game.circle({480, 270}, 40, {255, 166, 0});
  game.rectangle({760, 270}, {160, 60}, {20, 171, 106});
  return game.run();
}
