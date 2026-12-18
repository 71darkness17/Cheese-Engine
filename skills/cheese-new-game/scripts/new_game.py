#!/usr/bin/env python3
"""Create a playable example in a Cheese Engine source tree."""

import argparse
import re
import shutil
from contextlib import ExitStack
from pathlib import Path
from tempfile import TemporaryDirectory

MAIN = """#include <cheese/cheese.hpp>

#include <algorithm>
#include <cmath>

int main() {
  using namespace cheese;
  constexpr int width = 800, height = 450;
  constexpr float radius = 20;
  Game game({.title = "@NAME@", .width = width, .height = height, .background = {24, 30, 58}});
  auto player = game.circle({width / 2.f, height / 2.f}, radius, {255, 202, 71});

  return game.run([&](float dt) {
    const int dx = game.down(Key::Right) - game.down(Key::Left);
    const int dy = game.down(Key::Down) - game.down(Key::Up);
    const float step = 240.f * dt / (dx && dy ? std::sqrt(2.f) : 1.f);
    const auto p = player.position();
    player.setPosition({std::clamp(p.x + dx * step, radius, width - radius),
                        std::clamp(p.y + dy * step, radius, height - radius)});
  });
}
"""

TARGET = """add_executable(@NAME@ main.cpp)
target_link_libraries(@NAME@ PRIVATE Cheese::CheeseEngine)
set_target_properties(@NAME@ PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
"""


def register(source, name):
    """Only insert at this project's top-level install block inside BUILD_ENGINE."""
    first = re.search(r"(?im)^[ \t]*install\s*\(", source)
    if not first or not re.match(r"\s*TARGETS\s+CheeseEngine\b", source[first.end():]):
        raise ValueError("Cannot identify the CheeseEngine install block")
    head = source[:first.start()]
    scopes = []
    for op, condition in re.findall(r"(?im)^\s*(if|else|elseif|endif)\s*\((.*)\)", head):
        if op.lower() != "if":
            if not scopes:
                raise ValueError("Unexpected CMake conditional")
            scopes.pop()
        if op.lower() != "endif":
            scopes.append(condition.strip() if op.lower() == "if" else None)
    if scopes != ["BUILD_ENGINE"]:
        raise ValueError("Expected install(TARGETS CheeseEngine ...) inside if(BUILD_ENGINE)")
    newline = "\r\n" if "\r\n" in head else "\n"
    return head + f"add_subdirectory(examples/{name})" + newline * 2 + source[first.start():]


def create(root, name):
    if not re.fullmatch(r"[A-Za-z][A-Za-z0-9_]*", name):
        raise ValueError("Use an ASCII letter followed by letters, digits or underscores")
    if name.lower() in {"all", "clean", "help", "install", "test", "package", "package_source",
                        "preinstall", "edit_cache", "rebuild_cache", "list_install_components"}:
        raise ValueError(f"Reserved CMake target: {name}")
    cmake = root / "CMakeLists.txt"
    examples = root / "examples"
    if cmake.is_symlink() or examples.is_symlink() or not examples.is_dir():
        raise ValueError("Expected a local CMakeLists.txt and examples/ in the engine root")
    game = examples / name
    if game.exists() or game.is_symlink():
        raise ValueError(f"Path already exists: {game}")
    existing = re.compile(
        r'(?im)^\s*add_(?:executable|library|custom_target|subdirectory)\s*\(\s*"?'
        rf'(?:\./)?(?:examples/)?{name}(?=[\s"/)])')
    original = cmake.read_bytes()
    for path in [cmake, *examples.rglob("CMakeLists.txt")]:
        if existing.search(path.read_text(encoding="utf-8")):
            raise ValueError(f"Target or directory already registered in {path}")
    updated = register(original.decode("utf-8"), name)
    with TemporaryDirectory(dir=root) as tmp:
        replacement = Path(tmp) / cmake.name
        replacement.write_bytes(updated.encode("utf-8"))
        shutil.copymode(cmake, replacement)
        # Roll back only the files created here if registration fails.
        with ExitStack() as rollback:
            game.mkdir()
            rollback.callback(game.rmdir)
            for path, template in ((game / "main.cpp", MAIN), (game / cmake.name, TARGET)):
                with path.open("x", encoding="utf-8") as file:
                    rollback.callback(path.unlink)
                    file.write(template.replace("@NAME@", name))
            if cmake.read_bytes() != original:
                raise ValueError("Root CMakeLists.txt changed during generation")
            replacement.replace(cmake)
            rollback.pop_all()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("name", help="New game directory and CMake target name")
    parser.add_argument("--root", type=Path, default=Path.cwd(), help="Cheese Engine source root")
    args = parser.parse_args()
    try:
        create(args.root, args.name)
    except (OSError, ValueError) as error:
        parser.error(str(error))
    print(f"Created examples/{args.name} and registered it in CMakeLists.txt")
