#include <cheese/cheese.hpp>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string_view>

namespace {
using namespace cheese;

void check(bool condition, const char* message) {
  if (!condition)
    throw std::runtime_error(message);
}

template <class Error, class Action>
void expectError(Action action, const char* message) {
  try {
    action();
  } catch (const Error&) {
    return;
  }
  throw std::runtime_error(message);
}

void primitives() {
  Game game({.gravity = {0, 1500}});
  auto square = game.square({40, 20}, 8, {255, 0, 5});
  auto rect   = game.rectangle({50, 80}, {20, 10}, {12, 34, 56});
  auto circle = game.circle({100, 120}, 15, {0, 128, 255});
  check(square.position() == Vec2{40, 20} && square.color() == Color{255, 0, 5}, "Invalid square");
  check(rect.position() == Vec2{50, 80} && rect.color() == Color{12, 34, 56}, "Invalid rectangle");
  check(circle.position() == Vec2{100, 120} && circle.color() == Color{0, 128, 255},
        "Invalid circle");
  circle.setPosition({30, 50});
  circle.move({-10, 4});
  rect.setColor({7, 0, 255});
  game.step();
  check(circle.position() == Vec2{20, 54}, "Incorrect move or gravity applied to a visual shape");
  check(rect.color() == Color{7, 0, 255}, "Rectangle color change was lost");
  check(circle.color() == Color{0, 128, 255}, "Color change affected another shape");
}

void lifetime() {
  Game game;
  check(!Shape{}.valid(), "Default handle unexpectedly owns a shape");
  auto original = game.square({30, 30}, 12);
  auto copy     = original;
  copy.setColor({1, 2, 3});
  check(original.color() == Color{1, 2, 3}, "Handle copy did not reference the same shape");
  copy.remove();
  auto replacement = game.square({30, 30}, 12);
  Game another;
  auto foreign = another.square({30, 30}, 12);
  check(!foreign.touches(replacement), "Different games shared a collision");
  check(!copy.valid() && !original.valid(), "Removing a shape left a valid handle");
  expectError<std::logic_error>([&] { original.move({1, 2}); }, "Stale handle accepted a move");
  check(replacement.valid() && replacement.position() == Vec2{30, 30}, "Replacement was corrupted");

  auto expired = [] {
    Game temporary;
    return temporary.circle({20, 20}, 10);
  }();
  check(!expired.valid(), "Handle survived its game");
  expectError<std::logic_error>([&] { (void)expired.position(); }, "Expired shape is readable");
  check(replacement.valid(), "Destroying a different game removed a live shape");
}

void validation() {
  Game game;
  const float nan = std::numeric_limits<float>::quiet_NaN();
  const float inf = std::numeric_limits<float>::infinity();
  expectError<std::invalid_argument>([&] { (void)game.square({}, 0); }, "Accepted a zero side");
  expectError<std::invalid_argument>([&] { (void)game.circle({}, -1); },
                                     "Accepted a negative radius");
  expectError<std::invalid_argument>([&] { (void)game.rectangle({}, {3, inf}); },
                                     "Accepted infinite height");
  expectError<std::invalid_argument>([&] { (void)game.circle({nan, 0}, 5); },
                                     "Accepted a NaN center");
  expectError<std::invalid_argument>([&] { (void)game.square({}, 10, {}, Body::dynamic(0, 0, 0)); },
                                     "Accepted a zero dynamic mass");
  auto visual = game.square({12, 20}, 8);
  auto fixed  = game.rectangle({0, 40}, {40, 5}, {}, Body::fixed());
  expectError<std::invalid_argument>([&] { visual.setPosition({1, nan}); },
                                     "Accepted NaN on update");
  check(visual.position() == Vec2{12, 20}, "Failed update mutated the shape");
  expectError<std::logic_error>([&] { visual.setVelocity({1, 0}); },
                                "Visual shape accepted velocity");
  expectError<std::logic_error>([&] { fixed.setVelocity({1, 0}); },
                                "Fixed shape accepted velocity");
}

void forces() {
  Game game({.gravity = {0, 0}});
  auto ball = game.circle({20, 30}, 5, {}, Body::dynamic(2, 0, 0));
  ball.applyImpulse({8, -4});
  check(ball.velocity() == Vec2{4, -2}, "Impulse must immediately change velocity by J / mass");
  ball.applyForce({240, 0});
  ball.applyForce({0, 480});
  game.step();
  check(std::abs(ball.velocity().x - 5) < 0.001f && std::abs(ball.velocity().y) < 0.001f,
        "Forces should accumulate and change velocity by F / mass / 120");
  const auto afterForce = ball.velocity();
  game.step();
  check(ball.velocity() == afterForce, "Force was applied more than once");
  ball.setVelocity({120, -240});
  const auto before = ball.position();
  game.step();
  check(std::abs(ball.position().x - before.x - 1) < 0.001f &&
          std::abs(ball.position().y - before.y + 2) < 0.001f,
        "Unexpected distance per tick");
  game.setGravity({0, 1200});
  game.step();
  check(std::abs(ball.velocity().y + 230) < 0.001f,
        "Changing gravity did not affect the next tick");
}

void contacts() {
  Game game;
  auto box    = game.square({50, 50}, 20);
  auto circle = game.circle({64, 64}, 5);
  check(!box.touches(circle) && !circle.touches(box), "Circle's bounding box hit a corner");
  circle.move({-1, 0});
  check(box.touches(circle) && circle.touches(box), "Missing circle-corner tangency");
  auto other = game.circle({71, 72}, 5);
  check(!circle.touches(other), "Overlapping bounding boxes are not enough for two circles");
  other.move({-2, -2});
  check(circle.touches(other), "Overlapping circles were missed");
  auto bar = game.rectangle({62, 50}, {6, 2});
  check(box.touches(bar), "Overlapping boxes were missed");
  bar.move({2, 0});
  check(!box.touches(bar), "Separated boxes still touch");
}

void landing(bool floorFirst) {
  Game game({.gravity = {0, 1500}});
  auto addFloor  = [&] { return game.rectangle({200, 300}, {300, 20}, {}, Body::fixed()); };
  auto addBall   = [&] { return game.circle({200, 200}, 10, {}, Body::dynamic(1, 0, 0)); };
  auto first     = floorFirst ? addFloor() : addBall();
  auto second    = floorFirst ? addBall() : addFloor();
  auto& ball     = floorFirst ? second : first;
  auto& platform = floorFirst ? first : second;
  check(!ball.grounded(), "Ball was grounded before landing");
  for (int tick = 0; tick < 240; ++tick) game.step();
  check(ball.grounded() && ball.touches(platform), "Ball did not rest on the platform");
  check(std::abs(ball.position().y - 280) < 0.5f && std::abs(ball.velocity().y) < 0.01f,
        "Wrong contact position or speed");
  check(platform.position() == Vec2{200, 300}, "The platform moved on impact");
  platform.remove();
  for (int tick = 0; tick < 20; ++tick) game.step();
  check(!ball.grounded() && ball.position().y > 290, "Removed platform still supports the ball");
}

void capacity() {
  Game game;
  // 1008 disks of 65 vertices and 4 quads fill the 65536-vertex budget.
  for (int i = 0; i < 1008; ++i) game.circle({}, 2);
  Shape last;
  for (int i = 0; i < 4; ++i) last = game.square({}, 2);
  expectError<std::length_error>([&] { game.square({}, 2); }, "Exceeded the scene capacity");
  last.remove();
  check(game.rectangle({}, {2, 2}).valid(), "Removing a shape did not release its capacity");
}

void bounce() {
  Game game;
  auto wall = game.rectangle({100, 50}, {10, 100}, {}, Body::fixed());
  auto ball = game.circle({84, 50}, 10, {}, Body::dynamic(1, 0, 0.5f));
  ball.setVelocity({240, 0});
  game.step();
  check(std::abs(ball.velocity().x + 120) < 0.01f, "Restitution did not halve reflected speed");
  game.step();
  check(!ball.touches(wall), "The ball should move clear of the wall after bouncing");
}

void test(std::string_view name) {
  if (name == "capacity")
    return capacity();
  if (name == "bounce")
    return bounce();
  if (name == "primitives")
    return primitives();
  if (name == "lifetime")
    return lifetime();
  if (name == "validation")
    return validation();
  if (name == "forces")
    return forces();
  if (name == "contacts")
    return contacts();
  if (name == "floor_first")
    return landing(true);
  if (name == "circle_first")
    return landing(false);
  throw std::invalid_argument("Unknown API test");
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
