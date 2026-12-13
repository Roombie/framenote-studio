#!/bin/bash
set -e

echo "============================================"
echo " Framenote Studio - Dependency Setup"
echo " Mascot: Nibbit the Pixel Bunny 🐰"
echo "============================================"
echo

# Dear ImGui
echo "[1/4] Cloning Dear ImGui..."
if [ ! -d "third_party/imgui" ]; then
    git clone --depth=1 --branch docking https://github.com/ocornut/imgui.git third_party/imgui
else
    echo "      Already exists, skipping."
fi

# stb
echo ""
echo "[2/4] Downloading stb headers..."
mkdir -p third_party/stb
[ -f third_party/stb/stb_image.h ] || curl -fSL https://raw.githubusercontent.com/nothings/stb/master/stb_image.h       -o third_party/stb/stb_image.h
[ -f third_party/stb/stb_image_write.h ] || curl -fSL https://raw.githubusercontent.com/nothings/stb/master/stb_image_write.h -o third_party/stb/stb_image_write.h
echo "      Done."

# nlohmann/json
echo ""
echo "[3/4] Downloading nlohmann/json..."
mkdir -p third_party/nlohmann
[ -f third_party/nlohmann/json.hpp ] || curl -fSL https://raw.githubusercontent.com/nlohmann/json/develop/single_include/nlohmann/json.hpp -o third_party/nlohmann/json.hpp
echo "      Done."

# gif-h
echo ""
echo "[4/4] Downloading gif-h..."
mkdir -p third_party/gif-h
[ -f third_party/gif-h/gif.h ] || curl -fSL https://raw.githubusercontent.com/charlietangora/gif-h/master/gif.h -o third_party/gif-h/gif.h
if ! grep -q 'GIF_INPUT_ALPHA' third_party/gif-h/gif.h; then
    git apply patches/gif-h-framenote.patch
fi
echo "      Done."

echo ""
echo "============================================"
echo " Header/source dependencies are ready."
echo ""
echo " SDL3 is not installed by this script."
echo ""
echo " Next steps:"
echo "   1. Install SDL3 development files with your package manager"
echo "      or download SDL3 and pass SDL3_DIR to CMake."
echo ""
echo "   Linux example:"
echo "      cmake -B build -S . -DSDL3_DIR=/path/to/SDL3/cmake"
echo "      cmake --build build"
echo "      ./build/bin/FramenoteStudio"
echo ""
echo "   macOS example:"
echo "      cmake -B build -S . -DSDL3_DIR=/path/to/SDL3/cmake"
echo "      cmake --build build"
echo "      ./build/bin/FramenoteStudio"
echo "============================================"
