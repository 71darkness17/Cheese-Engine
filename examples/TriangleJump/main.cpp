#include "game.hpp"

#include <cmath>
#include <random>
#include <vector>

namespace {
using namespace cheese;
using namespace triangle;

constexpr Color ink{31, 18, 59}, gold{255, 222, 86}, mint{110, 255, 221}, pink{242, 64, 117};

Color blend(Color a, Color b, float t) {
  auto channel = [t](int x, int y) { return static_cast<std::uint8_t>(x + (y - x) * t); };
  return {channel(a.r, b.r), channel(a.g, b.g), channel(a.b, b.b)};
}

void landscape(Game& game) {
  std::minstd_rand random(31);
  constexpr float horizon = 424, sunX = 268;
  constexpr Color night{30, 20, 77}, dusk{105, 53, 161}, rose{246, 108, 159};
  for (float y = 0; y < horizon; y += 4) {
    const Color sky = y < 160 ? blend(night, dusk, y / 160)
                    : y < 296 ? blend(dusk, rose, (y - 160) / 136)
                              : blend(rose, {255, 195, 129}, (y - 296) / 128);
    game.rectangle({width / 2, y + 2}, {width, 4}, sky);

    // Draw the glow and the striped setting sun in the same four-pixel bands.
    const float dy = y + 2 - 200;
    for (float radius : {140.f, 112.f, 92.f, 76.f}) {
      if (std::abs(dy) >= radius)
        continue;
      const float span = 4 * std::round(std::sqrt(radius * radius - dy * dy) / 4);
      Color color = blend(sky, {255, 144, 126}, (164 - radius) / 230);
      if (radius == 76) {
        if (dy > 8 && int(y) % 16 == 0)
          continue;
        color = blend({255, 251, 187}, {255, 151, 110}, (dy + radius) / (2 * radius));
      }
      game.rectangle({sunX, y + 2}, {2 * span, 4}, color);
    }
  }
  for (int i = 0; i < 95; ++i) {
    const Vec2 p{float(random() % width), float(random() % 192)};
    if (std::hypot(p.x - sunX, p.y - 200) < 120)
      continue;
    if (i % 9 == 0) {
      game.rectangle(p, {10, 2}, {255, 215, 193});
      game.rectangle(p, {2, 10}, {255, 245, 212});
    } else {
      game.square(p, 2, i % 2 ? Color{178, 149, 242} : colors::white);
    }
  }

  for (Vec2 p : {Vec2{430, 180}, Vec2{462, 160}, Vec2{490, 190}}) {
    game.rectangle(p, {4, 4}, ink);
    for (float side : {-1.f, 1.f}) {
      game.rectangle({p.x + side * 4, p.y - 3}, {4, 4}, ink);
      game.rectangle({p.x + side * 8, p.y - 5}, {4, 2}, ink);
    }
  }

  // Successive ridgelines meet at the lake.
  auto ridge = [&](std::array<int, 17> peaks, Color color) {
    for (int x = 0; x < width; x += 8) {
      const int i = x / 64;
      const int y = peaks[i] + (peaks[i + 1] - peaks[i]) * (x % 64) / 64;
      const float h = horizon - (y / 4 + int(random() % 3)) * 4;
      game.rectangle({x + 4.f, horizon - h / 2}, {8, h}, color);
    }
  };
  ridge({262, 228, 300, 278, 328, 292, 244, 314, 276, 320, 248, 304, 332, 276, 234, 296, 258},
        {180, 82, 147});
  ridge({312, 280, 336, 368, 350, 376, 332, 364, 310, 280, 332, 386, 350, 320, 286, 256, 308},
        {119, 62, 146});
  ridge({314, 346, 360, 396, 412, 400, 380, 392, 364, 346, 390, 376, 368, 340, 376, 336, 304},
        {72, 46, 118});

  // Pines along the shore, with an opening below the sun.
  constexpr Color pine{47, 33, 91};
  for (float x = 0; x < width; x += 14) {
    const float slope = std::min(1.f, std::abs(x - sunX) / 320);
    const float size = (1 + random() % 5) * slope + (x < 100 || x > 900 ? 4 : 0);
    if (size < 1)
      continue;
    for (int row = 0; row < 12; ++row) {
      const float w = 1 + row / 4 + row % 4;
      game.rectangle({x, horizon - (11.5f - row) * size}, {w * size, size}, pine);
    }
  }

  for (float y = horizon; y < height; y += 4) {
    const float depth = (y - horizon) / (height - horizon);
    const Color water = blend({157, 83, 169}, {30, 23, 73}, depth);
    game.rectangle({width / 2, y + 2}, {width, 4}, water);
    const float x = sunX + int(random() % 48) - 24;
    game.rectangle({x, y + 2}, {float(24 + random() % 92), 4}, blend({255, 170, 143}, water, depth));
    for (int i = 0; i < 3; ++i)
      game.rectangle({float(random() % width), y + 1}, {float(8 + random() % 52), 2},
                     blend(water, {235, 138, 197}, 0.26f));
  }
}

struct Grass {
  Shape top, base;

  void highlight(bool active) {
    top.setColor(active ? gold : mint);
    base.setColor(active ? Color{251, 136, 49} : Color{36, 180, 159});
  }
};

Grass island(Game& game, Platform p) {
  std::minstd_rand random(static_cast<unsigned>(p.x));
  const float left = p.x - p.width / 2;
  game.rectangle({p.x, p.top + 10}, {p.width, 20}, ink);
  for (float x = left + 10; x < left + p.width - 6; x += 12) {
    const float depth = 20 + 4 * (random() % 4) + 20 * (1 - 2 * std::abs(x - p.x) / p.width);
    game.rectangle({x, p.top + depth / 2}, {12, depth}, ink);
    game.rectangle({x, p.top + 13}, {12, 14}, {79, 45, 114});
    game.rectangle({x, p.top + 22}, {8, float(6 + random() % 12)}, {53, 32, 90});
    if (random() % 3 == 0)
      game.rectangle({x - 3, p.top + 12}, {6, 12}, {28, 148, 143});
  }
  auto base = game.rectangle({p.x, p.top + 7}, {p.width, 6});
  for (float side : {-1.f, 1.f}) {
    const float x = p.x + side * (p.width / 2 - 10);
    game.rectangle({x, p.top - 4}, {4, 10}, {42, 190, 163});
    game.square({x + side * 4, p.top - 2}, 6, mint);
    game.square({x, p.top - 10}, 6, {255, 138, 178});
  }
  return {game.rectangle({p.x, p.top + 2}, {p.width, 4}), base};
}

Shape flag(Game& game) {
  const auto& p = platforms.back();
  const float x = p.x + 14;
  game.rectangle({x, p.top - 36}, {6, 72}, ink);
  game.rectangle({x - 1, p.top - 36}, {2, 72}, {241, 208, 242});
  game.square({x, p.top - 74}, 10, gold);
  auto cloth = game.rectangle({x + 22, p.top - 52}, {40, 24}, pink);
  for (int row = 0; row < 3; ++row)
    for (int col = row % 2; col < 5; col += 2)
      game.square({x + 6 + 8 * col, p.top - 60 + 8 * row}, 8, colors::white);
  return cloth;
}

struct Confetti {
  std::array<Shape, 28> pieces;
  float elapsed = 0;

  explicit Confetti(Game& game) {
    constexpr std::array colors{gold, pink, mint, cheese::colors::white};
    for (std::size_t i = 0; i < pieces.size(); ++i)
      pieces[i] = game.square({-10, -10}, 4 + i % 3, colors[i % colors.size()]);
  }

  void update(bool finished, float dt) {
    if ((!finished && elapsed == 0) || (finished && elapsed >= 1))
      return;
    elapsed = finished ? elapsed + dt : 0;
    const auto& goal = platforms.back();
    for (std::size_t i = 0; i < pieces.size(); ++i) {
      const float vx = float(i * 83 % 440) - 260;
      const float vy = float(i * 59 % 140) - 360;
      const float y = goal.top - 10 + (vy + 300 * elapsed) * elapsed;
      if (elapsed == 0 || elapsed >= 1 || y >= goal.top)
        pieces[i].setPosition({-10, -10});
      else
        pieces[i].setPosition({goal.x + vx * elapsed, y});
    }
  }
};

// Each run of pixels stays at a fixed offset from the same physics body.
struct Triangle {
  struct Part {
    Shape shape;
    Vec2 offset;
  };
  std::vector<Part> parts;

  explicit Triangle(Game& game) {
    auto add = [&](float x, float y, float w, float h, Color color) {
      parts.push_back({game.rectangle({}, {w, h}, color), {x, y}});
    };
    for (int row = 0; row < 10; ++row) {
      const float w = 4.f * (row + 1) + (row >= 5 ? 4 : 0);
      const float y = -halfHeight + 2 + 4 * row;
      add(0, y, w, 4, ink);
      if (row > 0 && row < 9) {
        add(0, y, w - 4, 4, {255, 139, 43});
        if (row > 1 && row < 8)
          add(-2, y, w - 8, 4, gold);
      }
    }
    for (float side : {-1.f, 1.f}) {
      add(side * 5, 5, 4, 8, ink);
      add(side * 10, 10, 4, 2, {249, 102, 61});
    }
  }

  void place(Vec2 pos) {
    for (auto& [shape, offset] : parts)
      shape.setPosition({std::round(pos.x) + offset.x, std::round(pos.y) + offset.y});
  }
};
}  // namespace

int main() {
  Level level;
  auto& game = level.game;
  // The opaque scenery covers the collision boxes. Only the pixel art is visible.
  landscape(game);
  std::array<Grass, platforms.size()> edges;
  for (std::size_t i = 0; i < platforms.size(); ++i)
    edges[i] = island(game, platforms[i]);
  auto finish = flag(game);
  Confetti confetti(game);
  Triangle hero(game);
  auto draw = [&] {
    for (std::size_t i = 0; i < edges.size(); ++i)
      edges[i].highlight(i == level.checkpoint);
    finish.setColor(level.finished ? Color{0, 187, 139} : pink);
    hero.place(level.player.position());
  };
  draw();

  return game.run([&](float dt) {
    const bool left = game.down(Key::Left) || game.down(Key::A);
    const bool right = game.down(Key::Right) || game.down(Key::D);
    const bool jump = game.pressed(Key::Space) || game.pressed(Key::Up) || game.pressed(Key::W);
    level.control(right - left, jump, game.pressed(Key::R));
    confetti.update(level.finished, dt);
    draw();
  });
}
