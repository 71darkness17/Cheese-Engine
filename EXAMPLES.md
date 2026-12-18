# Cheese Engine · разбор примеров

[Справочник API](API.md) · [Руководство](MANUAL.md) · **Примеры**

Выбери механику, запусти игру и открой исходный файл из той же строки. В [руководстве](MANUAL.md) есть готовые `main.cpp` и `CMakeLists.txt` для собственной игры.

| Что хочется сделать | С чего начать | Запуск из корня проекта в Linux |
| --- | --- | --- |
| Нарисовать первую сцену | [Шаблон из трёх фигур](src/main.cpp) | Скопируй файл в свою игру и собери её по руководству |
| Научить героя прыгать и собирать предметы | [ThreeCoins](examples/ThreeCoins/main.cpp) | `./build/bin/ThreeCoins` |
| Добавить разгон, инерцию и трение | [SlidingCube](examples/SlidingCube/game.hpp) | `./build/bin/SlidingCube` |
| Сделать платформер с пиксельной графикой и возрождением | [TriangleJump](examples/TriangleJump/main.cpp) | `./build/bin/TriangleJump` |

Чтобы собрать все три игры и тесты, выполни в корне проекта следующие команды. В каждой игре **Esc** закрывает окно.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_ENGINE=ON -DBUILD_TESTING=ON \
  -DBUILD_THREE_COINS=ON -DBUILD_SLIDING_CUBE=ON -DBUILD_TRIANGLE_JUMP=ON
cmake --build build -j4
```

## 1. Первая сцена

Полный [src/main.cpp](src/main.cpp) помещается в десять строк. В корневой сборке у этого шаблона нет отдельной цели.

```cpp
#include <cheese/cheese.hpp>

int main() {
  using namespace cheese;
  Game game;
  game.square({200, 270}, 80, colors::blue);
  game.circle({480, 270}, 40, {255, 166, 0});
  game.rectangle({760, 270}, {160, 60}, {20, 171, 106});
  return game.run();
}
```

`Game game;` создаёт сцену размером 960 × 540. Центры всех трёх фигур лежат на одной линии при Y = 270. У квадрата сторона 80, у круга радиус 40, поэтому они одинаковой высоты. Сцена хранит фигуры до удаления или уничтожения объекта `Game`. Если планируешь двигать круг, сохрани ссылку на него в переменной `auto ball = game.circle({480, 270}, 40, {255, 166, 0});`.

В разделах 2–5 показаны **фрагменты** файлов. По ссылкам можно открыть полный код и увидеть, где объявлены переменные.

## 2. ThreeCoins · движение и сбор предметов

Открой [main.cpp](examples/ThreeCoins/main.cpp). Удерживай **←** или **→** и прыгай **пробелом**. После третьей монеты платформа станет зелёной.

### Как поставить игрока на пол

В [начале игры](examples/ThreeCoins/main.cpp#L8-L15) пол получает тело `Body::fixed()`, игрок — `Body::dynamic()`. Верхняя грань пола находится на Y = 370 − 20 / 2 = 360. Квадрат со стороной 40 встанет на пол, если поместить его центр на Y = 360 − 40 / 2 = 340.

Фрагмент [обработчика движения](examples/ThreeCoins/main.cpp#L16-L22) выполняется перед каждым шагом физики.

```cpp
const int direction = game.down(Key::Right) - game.down(Key::Left);
auto pos = player.position();
pos.x = std::clamp(pos.x + direction * 300 * dt, 80.f, 720.f);
player.setPosition(pos);
if (game.pressed(Key::Space) && player.grounded())
  player.applyImpulse({0, -620});
```

- Разность состояний клавиш даёт −1 для движения влево, 1 для движения вправо и 0, если зажаты обе клавиши или обе отпущены.
- При скорости 300 пикселей в секунду за 1/120 секунды игрок проходит 2,5 пикселя. Пол занимает участок от X = 60 до X = 740. `std::clamp` из `<algorithm>` удерживает центр игрока на расстоянии хотя бы 20 пикселей от краёв пола.
- `pressed()` срабатывает один раз за нажатие, а `grounded()` проверяет опору. Отрицательный импульс по Y направлен вверх.

### Как засчитать каждую монету ровно один раз

В [цикле сбора](examples/ThreeCoins/main.cpp#L24-L30) игра обходит массив `std::array<Shape, 3>`. Круги созданы без физического тела, поэтому через них можно прыгать. Метод `touches()` всё равно обнаруживает касание.

```cpp
for (auto& coin : coins) {
  if (coin.valid() && player.touches(coin)) {
    coin.remove();
    if (--remaining == 0)
      floor.setColor({20, 171, 106});
  }
}
```

После `remove()` элемент массива по-прежнему существует. При следующем проходе `valid()` вернёт `false`, и C++ пропустит правую часть `&&`. Поэтому счётчик `remaining` уменьшится только один раз за каждую монету. Когда он достигнет нуля, `setColor()` перекрасит пол.

**Попробуй изменить игру.** Скопируй `examples/ThreeCoins/main.cpp` в свою папку и замени [создание монет и счётчика](examples/ThreeCoins/main.cpp#L11-L15) следующим фрагментом. Получится пять монет на высоте прыжка. Последняя окажется на X = 680.

```cpp
constexpr int count = 5;
std::array<Shape, count> coins;
for (int i = 0; i < count; ++i)
  coins[i] = game.circle({120.f + 140 * i, 225}, 14, {255, 166, 0});
int remaining = count;
```

## 3. SlidingCube · движение с инерцией

Удерживай **A/D** или **←/→**, затем отпусти клавишу. Куб продолжит скользить и постепенно остановится. Для прыжка нажми **пробел**.

[main.cpp](examples/SlidingCube/main.cpp) переводит клавиши в направление и команду прыжка. [Метод Level::control](examples/SlidingCube/game.hpp#L22-L37) получает эти два значения. Такой же вызов можно повторить в тесте без клавиатуры.

В конце `control()` игра ограничивает скорость и прикладывает силу на один шаг.

```cpp
constexpr float maxSpeed = 360;
const float force        = onFloor ? 3600.f : 1600.f;
auto velocity            = player.velocity();
const float dv           = force * cheese::Game::timeStep / mass;
if (direction * velocity.x + dv > maxSpeed)
  player.setVelocity({direction * (maxSpeed - dv), velocity.y});
player.applyForce({direction * force, 0});
```

При массе 2 сила 3600 увеличивает скорость на 3600 / 2 / 120 = 15 пикселей в секунду за шаг. Переменная `dv` позволяет заранее учесть этот прирост. В вызов `setVelocity()` передают текущее значение `velocity.y`, чтобы ограничение разгона не прерывало прыжок.

Когда направление равно нулю, `control()` сразу возвращается после проверки прыжка. На опоре куб замедляется из-за трения. Для опыта замени `sliding::Level level;` в своей копии `main.cpp` на `sliding::Level level(2, 0.f);`. Без трения куб докатится до стены. В [тестах массы и трения](examples/SlidingCube/tests.cpp#L67-L76) этот эффект проверяется по скорости.

## 4. TriangleJump · платформы, возрождение и графика

Двигайся **A/D** или **←/→**, прыгай **пробелом**, **W** или **↑**. Доберись до платформы с флагом. Клавиша **R** возвращает на старт.

### Где заданы платформы и точка возрождения

[Массив platforms](examples/TriangleJump/game.hpp#L10-L20) описывает каждую платформу тремя числами. Запись `{110, 472, 124}` задаёт центр по X, верхнюю грань по Y и ширину. [Конструктор Level](examples/TriangleJump/game.hpp#L29-L37) помещает центр опоры высотой 20 на 10 пикселей ниже верхней грани. [Функция island](examples/TriangleJump/main.cpp#L113-L133) берёт координаты из той же записи. Чтобы передвинуть опору вместе с её рисунком, достаточно изменить массив.

[Код управления](examples/TriangleJump/game.hpp#L39-L72) проверяет `grounded()`, а затем находит платформу под игроком через `touches()` и сравнение высот. Её индекс сохраняется в `checkpoint`. Активную платформу можно узнать по золотому краю. При сходе с края у игрока остаётся около 0,08 секунды на прыжок. Если нажать кнопку чуть раньше приземления, `jumpBuffer` запомнит нажатие примерно на 0,1 секунды.

Условие `pos.y - halfHeight >= height` означает, что даже верхняя точка игрока ушла за нижнюю границу окна. Тогда управление переходит к [методу respawn](examples/TriangleJump/game.hpp#L78-L83).

```cpp
void respawn() {
  const auto& p = platforms[checkpoint];
  player.setPosition({p.x, p.top - halfHeight});
  player.setVelocity({});
  jumpBuffer = grace = 0;
}
```

`setPosition()` сохраняет скорость. Отдельный вызов `setVelocity({})` гасит падение. Сброс таймеров защищает от случайного прыжка сразу после возвращения. При ручном перезапуске игра сначала обнуляет `checkpoint` и снимает признак победы.

### Как нарисован треугольник

[Порядок создания сцены](examples/TriangleJump/main.cpp#L210-L235) определяет, что увидит игрок. Поздние фигуры перекрывают ранние.

1. `Level` создаёт прямоугольники для столкновений. Размер тела героя равен 44 × 40 пикселей.
2. [landscape](examples/TriangleJump/main.cpp#L18-L102) закрывает их непрозрачным фоном. Горизонтальные полосы высотой 4 пикселя постепенно меняют цвет от ночного неба к закату.
3. [Triangle](examples/TriangleJump/main.cpp#L176-L207) собирает персонажа из десяти рядов прямоугольников. Ширина рядов увеличивается от 4 пикселей на вершине до 44 у основания. Поверх контура добавляются цветная заливка, глаза и щёки. Каждый элемент хранит фигуру и смещение от центра героя.

Фрагмент `Triangle::place()` переносит уже созданные детали вместе с телом игрока.

```cpp
for (auto& [shape, offset] : parts)
  shape.setPosition({std::round(pos.x) + offset.x, std::round(pos.y) + offset.y});
```

Для своего персонажа поменяй рисунок в конструкторе `Triangle`. При изменении габаритов подстрой `halfWidth` и `halfHeight` в `game.hpp`. Проверь, что низ рисунка касается платформы и герой по-прежнему проходит уровень.

## 5. Как проверить изменение без окна

[Тесты TriangleJump](examples/TriangleJump/tests.cpp#L16-L19) воспроизводят порядок действий внутри `game.run()`. Сначала передают управление игре, затем вручную выполняют один шаг физики.

```cpp
void tick(Level& level, int direction = 0, bool jump = false, bool restart = false) {
  level.control(direction, jump, restart);
  level.game.step();
}
```

В [сценарии падения](examples/TriangleJump/tests.cpp#L38-L49) тест ведёт игрока за край, дожидается полного выхода за экран и делает ещё один шаг. Он проверяет точку возрождения, нулевую скорость и устойчивость в течение следующих 120 шагов. [Сценарий прохождения](examples/TriangleJump/tests.cpp#L68-L77) проверяет достижимость всех платформ и перезапуск после победы.

После изменения `game.hpp` пересобери игру и тесты. Первая команда CTest проверит только возрождение, вторая выполнит все зарегистрированные тесты.

```bash
cmake --build build -j4
ctest --test-dir build -R '^TriangleJump\.respawn$' --output-on-failure
ctest --test-dir build --output-on-failure
```

### Где искать примеры CMake

- [Корневой CMakeLists.txt](CMakeLists.txt#L95-L105) объявляет цель `ThreeCoins` прямо в корне и подключает две папки через `add_subdirectory()`.
- [CMakeLists.txt игры TriangleJump](examples/TriangleJump/CMakeLists.txt) собирает `main.cpp` и `tests.cpp` в разные программы. У каждой своя функция `main()`. Цикл `foreach` регистрирует три теста. Например, имя `TriangleJump.respawn` соответствует запуску `TriangleJumpTests` с аргументом `respawn`.
- [CMakeLists.txt игры SlidingCube](examples/SlidingCube/CMakeLists.txt) и [её тесты](examples/SlidingCube/tests.cpp) показывают, как расширить набор проверок. Дополнительные примеры работы с фигурами, силами и столкновениями есть в [tests/api.cpp](tests/api.cpp).

## 6. Свой тест для MyGame

Если ты создал игру в `examples/MyGame/` по [руководству](MANUAL.md), попробуй добавить проверку физики. Этот тест можно запустить без графической сессии. Сохрани код целиком в `examples/MyGame/tests.cpp`.

```cpp
#include <cheese/cheese.hpp>
#include <cmath>

int main() {
  using namespace cheese;
  Game game;
  auto ball = game.circle({0, 0}, 10, colors::red, Body::dynamic(2));
  ball.applyImpulse({240, 0});
  game.step();
  return std::abs(ball.position().x - 1.f) < 0.001f ? 0 : 1;
}
```

Импульс 240 при массе 2 даёт скорость 120 пикселей в секунду. За один шаг длительностью 1/120 секунды мяч сместится по X на один пиксель. Программа вернёт 0, если результат совпадёт с расчётом с точностью до 0,001 пикселя. Другой код завершения сообщит CTest об ошибке.

Дополни `examples/MyGame/CMakeLists.txt` этим блоком. У теста есть собственный `main()`, поэтому ему нужна отдельная цель.

```cmake
if(BUILD_TESTING)
    add_executable(MyGameTests tests.cpp)
    target_link_libraries(MyGameTests PRIVATE Cheese::CheeseEngine)
    add_test(NAME MyGame.impulse COMMAND MyGameTests)
endif()
```

Выполни команды из корня движка.

```bash
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build --target MyGameTests -j4
ctest --test-dir build -R '^MyGame\.impulse$' --output-on-failure
```

Ожидаемый результат — `MyGame.impulse` со статусом `Passed`. Этот тест проверяет действие импульса. Для проверки собственных правил игры передавай управление уровню перед каждым `step()`, как в разделе 5.
