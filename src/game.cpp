#include <algorithm>
#include <array>
#include <atomic>
#include <cheese/cheese.hpp>
#include <cmath>
#include <graphicCore.hpp>
#include <iostream>
#include <map>
#include <optional>
#include <stdexcept>
#include <types.hpp>
#include <utility>

namespace cheese {
namespace {
glm::vec2 vector(Vec2 v) {
  if (!std::isfinite(v.x) || !std::isfinite(v.y))
    throw std::invalid_argument("Coordinates must be finite");
  return {v.x, v.y};
}

Vec2 point(glm::vec2 v) {
  return {v.x, v.y};
}

glm::vec3 rgb(Color color) {
  return glm::vec3(color.r, color.g, color.b) / 255.f;
}

constexpr std::array keys{
  GLFW_KEY_LEFT,  GLFW_KEY_RIGHT, GLFW_KEY_UP, GLFW_KEY_DOWN, GLFW_KEY_SPACE, GLFW_KEY_ESCAPE,
  GLFW_KEY_ENTER, GLFW_KEY_A,     GLFW_KEY_B,  GLFW_KEY_C,    GLFW_KEY_D,     GLFW_KEY_E,
  GLFW_KEY_F,     GLFW_KEY_G,     GLFW_KEY_H,  GLFW_KEY_I,    GLFW_KEY_J,     GLFW_KEY_K,
  GLFW_KEY_L,     GLFW_KEY_M,     GLFW_KEY_N,  GLFW_KEY_O,    GLFW_KEY_P,     GLFW_KEY_Q,
  GLFW_KEY_R,     GLFW_KEY_S,     GLFW_KEY_T,  GLFW_KEY_U,    GLFW_KEY_V,     GLFW_KEY_W,
  GLFW_KEY_X,     GLFW_KEY_Y,     GLFW_KEY_Z};
static_assert(keys.size() == static_cast<size_t>(Key::Z) + 1);
}  // namespace

namespace detail {
using Transform = phys2d::TransformComponent;
using RigidBody = phys2d::RigidBodyComponent;

struct Item {
  entt::entity entity;
  glm::vec2 half;
  bool circle;
  Color color;
  std::optional<uint32_t> figure;
  glm::vec2 drawnAt{};
  bool recolor = false;

  size_t vertices() const {
    return circle ? CIRCLE_SEGMENTS + 1 : 4;
  }
};

struct Scene {
  Settings settings;
  entt::registry registry;
  phys2d::PhysicsSystem physics{registry};
  // Ordered IDs preserve draw order even when the registry recycles an entity.
  std::map<uint64_t, Item> items;
  uint64_t nextId = 1;
  size_t vertices = 0;
  std::unique_ptr<GraphicCore> graphics;
  std::array<bool, keys.size()> down{}, pressed{};
  bool closing = false;

  explicit Scene(Settings config) : settings(std::move(config)) {
    if (settings.width <= 0 || settings.height <= 0)
      throw std::invalid_argument("Window dimensions must be positive");
    physics.setGravity(vector(settings.gravity));
  }

  uint64_t add(Vec2 center, glm::vec2 half, bool circle, Color color, Body body) {
    const auto position = vector(center);
    if (!(half.x > 0 && half.y > 0) || !std::isfinite(half.x * 2) || !std::isfinite(half.y * 2))
      throw std::invalid_argument("Shape dimensions must be finite and positive");
    if (body.type == Body::Type::Dynamic &&
        (!(body.mass > 0) || !std::isfinite(body.mass) || !std::isfinite(1.f / body.mass) ||
         !(body.friction >= 0) || !std::isfinite(body.friction) ||
         !(body.restitution >= 0 && body.restitution <= 1)))
      throw std::invalid_argument("Invalid mass, friction or restitution");
    Item item{entt::null, half, circle, color, std::nullopt};
    if (vertices + item.vertices() > MAX_VERTICES)
      throw std::length_error("Scene exceeds the renderer vertex capacity");

    item.entity = registry.create();
    try {
      registry.emplace<Transform>(item.entity, position, 0.f, 1.f);
      if (body.type != Body::Type::None) {
        const bool fixed = body.type == Body::Type::Fixed;
        auto& rb         = registry.emplace<RigidBody>(
          item.entity, fixed ? phys2d::BodyType::Static : phys2d::BodyType::Dynamic);
        rb.invMass       = fixed ? 0.f : 1.f / body.mass;
        rb.friction      = body.friction;
        rb.restitution   = body.restitution;
        rb.linearDamping = 0;
        if (circle) {
          registry.emplace<phys2d::ColliderComponent>(item.entity, phys2d::CircleGeometry{half.x});
        } else {
          registry.emplace<phys2d::ColliderComponent>(
            item.entity,
            phys2d::PolygonGeometry{
              {{-half.x, -half.y}, {half.x, -half.y}, {half.x, half.y}, {-half.x, half.y}}});
        }
      }
      items.emplace(nextId, item);
    } catch (...) {
      registry.destroy(item.entity);
      throw;
    }
    vertices += item.vertices();
    return nextId++;
  }

  Transform& transform(const Item& item) {
    return registry.get<Transform>(item.entity);
  }

  RigidBody& dynamicBody(const Item& item) {
    auto* body = registry.try_get<RigidBody>(item.entity);
    if (!body || body->bodyType != phys2d::BodyType::Dynamic)
      throw std::logic_error("This operation requires Body::dynamic()");
    return *body;
  }

  // A pair of axis-aligned boxes/disks reduces to a point vs. a rounded box.
  bool contact(const Item& a, const Item& b, bool support = false) {
    const glm::vec2 delta = transform(b).position - transform(a).position;
    const glm::vec2 gap =
      glm::abs(delta) - (a.circle ? glm::vec2(0) : a.half) - (b.circle ? glm::vec2(0) : b.half);
    const float radius      = (a.circle ? a.half.x : 0) + (b.circle ? b.half.x : 0);
    const glm::vec2 outside = glm::max(gap, glm::vec2(0));
    if (support && (delta.y <= 0 || gap.y < gap.x))
      return false;
    return glm::length(outside) <= radius + (support ? 0.02f : 0.f);
  }

  bool grounded(const Item& player) {
    if (std::abs(dynamicBody(player).linearVelocity.y) > 0.01f)
      return false;
    for (const auto& [id, other] : items)
      if (other.entity != player.entity && registry.all_of<RigidBody>(other.entity) &&
          contact(player, other, true))
        return true;
    return false;
  }

  void tick() {
    // The solver handles normal impulses. Ground friction acts while coasting.
    for (const auto& [id, item] : items) {
      auto* body = registry.try_get<RigidBody>(item.entity);
      if (body && body->bodyType == phys2d::BodyType::Dynamic && body->friction > 0 &&
          body->force.x == 0 && grounded(item)) {
        const float brake = body->friction * std::abs(physics.getGravity().y) * Game::timeStep;
        body->linearVelocity.x -= std::clamp(body->linearVelocity.x, -brake, brake);
      }
    }
    physics.update(Game::timeStep);
  }

  void draw() {
    for (auto& [id, item] : items) {
      const auto pos = transform(item).position;
      if (!item.figure) {
        item.figure = item.circle ? graphics->addCircle({0, 0}, item.half.x, rgb(item.color))
                                  : graphics->addRectangle(-item.half, item.half.x * 2,
                                                           item.half.y * 2, rgb(item.color));
      } else {
        if (item.recolor)
          graphics->setColor(*item.figure, rgb(item.color));
        if (pos == item.drawnAt) {
          item.recolor = false;
          continue;
        }
      }
      graphics->setTransform(*item.figure, glm::translate(glm::mat4(1), glm::vec3(pos, 0)));
      item.drawnAt = pos;
      item.recolor = false;
    }
  }
};
}  // namespace detail

Shape::Shape(const std::shared_ptr<detail::Scene>& scene, uint64_t id) : scene_(scene), id_(id) {
}

bool Shape::valid() const noexcept {
  auto scene = scene_.lock();
  return scene && scene->items.contains(id_);
}

std::shared_ptr<detail::Scene> Shape::owner() const {
  auto scene = scene_.lock();
  if (!scene || !scene->items.contains(id_))
    throw std::logic_error("The shape or its game no longer exists");
  return scene;
}

void Shape::remove() {
  auto scene       = owner();
  const auto& item = scene->items.at(id_);
  if (item.figure)
    scene->graphics->removeFigure(*item.figure);
  scene->vertices -= item.vertices();
  scene->registry.destroy(item.entity);
  scene->items.erase(id_);
}

Vec2 Shape::position() const {
  auto scene = owner();
  return point(scene->transform(scene->items.at(id_)).position);
}

void Shape::setPosition(Vec2 center) {
  auto scene = owner();
  scene->transform(scene->items.at(id_)).setPosition(vector(center));
}

void Shape::move(Vec2 offset) {
  const auto pos = position();
  setPosition({pos.x + offset.x, pos.y + offset.y});
}

Color Shape::color() const {
  return owner()->items.at(id_).color;
}

void Shape::setColor(Color color) {
  auto scene = owner();
  auto& item = scene->items.at(id_);
  if (item.color != color) {
    item.color   = color;
    item.recolor = true;
  }
}

bool Shape::touches(const Shape& other) const {
  auto scene = owner();
  if (scene != other.owner() || id_ == other.id_)
    return false;
  return scene->contact(scene->items.at(id_), scene->items.at(other.id_));
}

Vec2 Shape::velocity() const {
  auto scene = owner();
  return point(scene->dynamicBody(scene->items.at(id_)).linearVelocity);
}

void Shape::setVelocity(Vec2 velocity) {
  auto scene                                              = owner();
  scene->dynamicBody(scene->items.at(id_)).linearVelocity = vector(velocity);
}

void Shape::applyForce(Vec2 force) {
  auto scene = owner();
  scene->dynamicBody(scene->items.at(id_)).force += vector(force);
}

void Shape::applyImpulse(Vec2 impulse) {
  auto scene = owner();
  auto& body = scene->dynamicBody(scene->items.at(id_));
  body.linearVelocity += vector(impulse) * body.invMass;
}

bool Shape::grounded() const {
  auto scene = owner();
  return scene->grounded(scene->items.at(id_));
}

Game::Game(Settings settings) : scene_(std::make_shared<detail::Scene>(std::move(settings))) {
}
Game::~Game() = default;

Shape Game::square(Vec2 center, float side, Color color, Body body) {
  return rectangle(center, {side, side}, color, body);
}

Shape Game::rectangle(Vec2 center, Vec2 size, Color color, Body body) {
  return Shape(scene_, scene_->add(center, vector(size) * 0.5f, false, color, body));
}

Shape Game::circle(Vec2 center, float radius, Color color, Body body) {
  return Shape(scene_, scene_->add(center, glm::vec2(radius), true, color, body));
}

void Game::setGravity(Vec2 acceleration) {
  scene_->physics.setGravity(vector(acceleration));
}

void Game::step() {
  if (scene_->graphics)
    throw std::logic_error("run() already advances physics");
  scene_->tick();
}

bool Game::down(Key key) const {
  return scene_->down.at(static_cast<size_t>(key));
}

bool Game::pressed(Key key) const {
  return scene_->pressed.at(static_cast<size_t>(key));
}

void Game::close() {
  scene_->closing = true;
}

namespace {
/// Keep the window alive until the render thread has stopped, including on exceptions.
struct WindowSession {
  detail::Scene& scene;
  static inline std::atomic_flag active{};

  explicit WindowSession(detail::Scene& scene) : scene(scene) {
    if (active.test_and_set())
      throw std::logic_error("Only one run() can own the window at a time");
    scene.closing = false;
  }

  ~WindowSession() {
    scene.graphics.reset();
    for (auto& [id, item] : scene.items) item.figure.reset();
    scene.down.fill(false);
    scene.pressed.fill(false);
    glfwTerminate();
    active.clear();
  }
};
}  // namespace

int Game::run(const std::function<void(float)>& update) {
  auto& scene = *scene_;
  WindowSession session(scene);
  glfwSetErrorCallback([](int, const char* message) { std::cerr << message << '\n'; });
  if (!glfwInit())
    return 1;
  if (!glfwVulkanSupported()) {
    std::cerr << "A Vulkan driver with window surface support is required.\n";
    return 1;
  }
  const auto& config = scene.settings;
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
  glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);
  auto* window =
    glfwCreateWindow(config.width, config.height, config.title.c_str(), nullptr, nullptr);
  if (!window)
    return 1;
  glfwSetInputMode(window, GLFW_STICKY_KEYS, GLFW_TRUE);
  int width, height;
  glfwGetFramebufferSize(window, &width, &height);
  const float zoom = std::min(float(width) / config.width, float(height) / config.height);
  scene.graphics   = std::make_unique<GraphicCore>(window, rgb(config.background), true);
  scene.graphics->setCamera({config.width * zoom / 2, config.height * zoom / 2}, zoom);
  scene.draw();
  scene.graphics->startGraphicThread();

  double last = glfwGetTime(), lag = 0;
  while (!scene.closing && !glfwWindowShouldClose(window)) {
    glfwWaitEventsTimeout(timeStep - lag);
    scene.graphics->checkError();
    const double now = glfwGetTime();
    lag += std::min(now - last, 0.1);
    last = now;
    if (lag < timeStep)
      continue;
    for (size_t i = 0; i < keys.size(); ++i) {
      const bool held  = glfwGetKey(window, keys[i]) == GLFW_PRESS;
      scene.pressed[i] = held && !scene.down[i];
      scene.down[i]    = held;
    }
    if (down(Key::Escape))
      break;
    while (lag >= timeStep && !scene.closing) {
      if (update)
        update(timeStep);
      scene.pressed.fill(false);
      if (!scene.closing)
        scene.tick();
      lag -= timeStep;
    }
    scene.draw();
  }
  scene.graphics->stopGraphicThread();
  scene.graphics->checkError();
  return 0;
}
}  // namespace cheese
