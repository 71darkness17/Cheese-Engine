#include <cheese/cheese.hpp>

#include <algorithm>
#include <array>

int main() {
  using namespace cheese;
  Game game({.title = "Three Coins", .width = 800, .height = 450, .gravity = {0, 1500}});
  auto floor = game.rectangle({400, 370}, {680, 20}, {31, 44, 66}, Body::fixed());
  auto player = game.square({100, 340}, 40, {32, 118, 243}, Body::dynamic());
  std::array<Shape, 3> coins;
  for (int i = 0; i < 3; ++i)
    coins[i] = game.circle({220.f + 200 * i, 225}, 14, {255, 166, 0});

  int remaining = 3;
  return game.run([&](float dt) {
    const int direction = game.down(Key::Right) - game.down(Key::Left);
    auto pos = player.position();
    pos.x = std::clamp(pos.x + direction * 300 * dt, 80.f, 720.f);
    player.setPosition(pos);
    if (game.pressed(Key::Space) && player.grounded())
      player.applyImpulse({0, -620});

    for (auto& coin : coins) {
      if (coin.valid() && player.touches(coin)) {
        coin.remove();
        if (--remaining == 0)
          floor.setColor({20, 171, 106});
      }
    }
  });
}
