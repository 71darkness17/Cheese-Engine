#include <cheese/cheese.hpp>

#include <algorithm>
#include <array>
#include <cmath>

int main() {
  using namespace cheese;
  constexpr int width = 800, height = 450;
  constexpr float halfSide = 18;

  // Лазурное небо: светлее у горизонта, насыщеннее вверху
  const Color skyTop{80, 170, 235};
  const Color skyBottom{190, 230, 250};

  Game game({.title = "Cloud Hopper", .width = width, .height = height,
             .background = skyBottom, .gravity = {0, 1300}});

  // --- Градиентное небо из горизонтальных полос ---
  constexpr int stripes = 45;
  for (int i = 0; i < stripes; ++i) {
    const float t = static_cast<float>(i) / (stripes - 1);
    const Color c{
        static_cast<std::uint8_t>(skyTop.r + (skyBottom.r - skyTop.r) * t),
        static_cast<std::uint8_t>(skyTop.g + (skyBottom.g - skyTop.g) * t),
        static_cast<std::uint8_t>(skyTop.b + (skyBottom.b - skyTop.b) * t)};
    const float y = (i + 0.5f) * height / stripes;
    game.rectangle({width / 2.f, y}, {static_cast<float>(width),
                                       static_cast<float>(height) / stripes + 1},
                   c);
  }

  // --- Солнце в правом верхнем углу ---
  game.circle({700, 80}, 46, {255, 240, 170});
  game.circle({700, 80}, 30, {255, 250, 220});

  // --- Далёкие декоративные облака (без тел, только фон) ---
  auto puff = [&](Vec2 c, float scale, Color col) {
    game.circle({c.x, c.y}, 26 * scale, col);
    game.circle({c.x - 24 * scale, c.y + 6 * scale}, 20 * scale, col);
    game.circle({c.x + 26 * scale, c.y + 8 * scale}, 22 * scale, col);
    game.circle({c.x + 8 * scale, c.y - 12 * scale}, 18 * scale, col);
  };
  puff({130, 90}, 1.6f, {235, 245, 255});
  puff({420, 60}, 1.3f, {240, 248, 255});
  puff({610, 150}, 1.0f, {225, 240, 252});

  // --- Платформы-облака (физические) ---
  // {центр X, верхняя грань Y, ширина}
  constexpr std::array<std::array<float, 3>, 7> clouds{{
      {120, 420, 170},  // старт
      {330, 370, 140},
      {560, 320, 130},
      {400, 250, 120},
      {200, 200, 110},
      {420, 140, 110},
      {640, 100, 120},  // финиш
  }};

  const Color cloudBody{255, 255, 255};
  const Color cloudShade{225, 236, 250};
  const float cloudHeight = 18;

  std::array<Shape, clouds.size()> platforms;
  for (std::size_t i = 0; i < clouds.size(); ++i) {
    const float cx = clouds[i][0];
    const float top = clouds[i][1];
    const float w = clouds[i][2];
    const float cy = top + cloudHeight / 2.f;
    // Основа облака — физическая платформа
    platforms[i] = game.rectangle({cx, cy}, {w, cloudHeight}, cloudBody,
                                  Body::fixed());
    // Пушистые бока (декор, рисуются поверх)
    game.circle({cx - w / 2.f + 10, cy}, cloudHeight * 0.9f, cloudBody);
    game.circle({cx + w / 2.f - 10, cy}, cloudHeight * 0.9f, cloudBody);
    game.circle({cx - w / 4.f, cy - 6}, cloudHeight * 0.75f, cloudBody);
    game.circle({cx + w / 4.f, cy - 6}, cloudHeight * 0.75f, cloudBody);
    // Тень снизу
    game.rectangle({cx, cy + cloudHeight * 0.55f}, {w * 0.9f, 5}, cloudShade);
  }

  // --- Игрок ---
  const Vec2 start{clouds[0][0], clouds[0][1] - halfSide};
  auto player = game.square(start, 2 * halfSide, colors::blue, Body::dynamic());

  // --- Финишная звезда ---
  const Vec2 goalPos{clouds.back()[0], clouds.back()[1] - 26};
  auto goal = game.circle(goalPos, 16, {255, 200, 40});
  auto goalInner = game.circle(goalPos, 9, {255, 240, 150});

  // --- Счётчик облаков ---
  int reached = 0;
  bool won = false;

  const Color platformIdle = cloudBody;
  const Color platformPassed{180, 230, 180};

  return game.run([&](float dt) {
    auto pos = player.position();

    // Перезапуск по R или падение за экран
    if (game.pressed(Key::R) || pos.y - halfSide >= height) {
      player.setPosition(start);
      player.setVelocity({});
      for (auto& p : platforms) p.setColor(platformIdle);
      reached = 0;
      won = false;
      goal.setColor({255, 200, 40});
      return;
    }

    // Горизонтальное управление
    const int direction = game.down(Key::Right) - game.down(Key::Left);
    pos.x = std::clamp(pos.x + direction * 280.f * dt,
                       halfSide, width - halfSide);
    player.setPosition(pos);

    // Прыжок
    if (game.pressed(Key::Space) && player.grounded())
      player.applyImpulse({0, -560});

    // Отметка посещённых облаков
    if (player.grounded()) {
      for (std::size_t i = 0; i < platforms.size(); ++i) {
        if (player.touches(platforms[i]) && !won) {
          // Проверяем, что игрок стоит на этом облаке, а не касается боком
          auto p = player.position();
          if (p.y < clouds[i][1] + 4) {
            if (reached < static_cast<int>(i) + 1) {
              reached = static_cast<int>(i) + 1;
              platforms[i].setColor(platformPassed);
            }
          }
        }
      }
    }

    // Победа
    if (!won && player.touches(goal)) {
      won = true;
      goal.setColor(colors::green);
      goalInner.setColor({150, 255, 150});
      platforms.back().setColor({120, 220, 120});
    }
  });
}