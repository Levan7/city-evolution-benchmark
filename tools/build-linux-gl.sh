#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build-gl/assets
# For systems with just the SDL2 runtime. SDL2 is only a window/input library.
if command -v pkg-config >/dev/null && pkg-config --exists sdl2; then
  read -ra SDL_CFLAGS <<< "$(pkg-config --cflags sdl2)"
  read -ra SDL_LIBS <<< "$(pkg-config --libs sdl2)"
else
  SDL_CFLAGS=()
  SDL_LIBS=(-Wl,-l:libSDL2-2.0.so.0)
fi
"${CXX:-g++}" -O2 -DNDEBUG -std=c++17 -Wall -Wextra "${SDL_CFLAGS[@]}" src/main.cpp src/world.cpp src/gl.cpp "${SDL_LIBS[@]}" -o build-gl/cebenchmark
cp assets/models.cebm build-gl/assets/
