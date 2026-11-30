#!/usr/bin/env bash
set -e

# Change directory to where this make.sh script lives
cd "$(dirname "$0")"

# Root Boxer Engine directory
ENGINE_DIR="$(cd ../../.. && pwd)"
mkdir -p "$ENGINE_DIR/bin/obj"

# Include paths
INCLUDES="-I$ENGINE_DIR/lib/sdl3/include -I$ENGINE_DIR/src -I$ENGINE_DIR/modules -I."

# Compile Engine Modules into bin/obj
clang++ -std=c++20 -O2 $INCLUDES -c "$ENGINE_DIR/modules/renderer/renderer.cpp" -o "$ENGINE_DIR/bin/obj/renderer.o"
clang++ -std=c++20 -O2 $INCLUDES -c "$ENGINE_DIR/modules/renderer/texture.cpp" -o "$ENGINE_DIR/bin/obj/texture.o"
clang++ -std=c++20 -O2 $INCLUDES -c "$ENGINE_DIR/modules/physics/physics_engine.cpp" -o "$ENGINE_DIR/bin/obj/physics_engine.o"
clang++ -std=c++20 -O2 $INCLUDES -c "$ENGINE_DIR/modules/audio/audio_engine.cpp" -o "$ENGINE_DIR/bin/obj/audio_engine.o"
clang++ -std=c++20 -O2 $INCLUDES -c "$ENGINE_DIR/modules/particles/particle_system.cpp" -o "$ENGINE_DIR/bin/obj/particle_system.o"
clang++ -std=c++20 -O2 $INCLUDES -c "$ENGINE_DIR/modules/scripting/script.cpp" -o "$ENGINE_DIR/bin/obj/script.o"
clang++ -std=c++20 -O2 $INCLUDES -c "$ENGINE_DIR/src/ui.cpp" -o "$ENGINE_DIR/bin/obj/ui.o"
clang++ -std=c++20 -O2 $INCLUDES -c "$ENGINE_DIR/src/scene_serializer.cpp" -o "$ENGINE_DIR/bin/obj/scene_serializer.o"
clang++ -std=c++20 -O2 $INCLUDES -c "$ENGINE_DIR/src/editor.cpp" -o "$ENGINE_DIR/bin/obj/editor.o"
clang++ -std=c++20 -O2 $INCLUDES -c "$ENGINE_DIR/src/engine.cpp" -o "$ENGINE_DIR/bin/obj/engine.o"

# Compile Double Pendulum Game Main File
clang++ -std=c++20 -O2 $INCLUDES -c main.cpp -o "$ENGINE_DIR/bin/obj/double_pendulum_main.o"

# Link Executable in game directory
clang++ "$ENGINE_DIR/bin/obj/renderer.o" \
        "$ENGINE_DIR/bin/obj/texture.o" \
        "$ENGINE_DIR/bin/obj/physics_engine.o" \
        "$ENGINE_DIR/bin/obj/audio_engine.o" \
        "$ENGINE_DIR/bin/obj/particle_system.o" \
        "$ENGINE_DIR/bin/obj/script.o" \
        "$ENGINE_DIR/bin/obj/ui.o" \
        "$ENGINE_DIR/bin/obj/scene_serializer.o" \
        "$ENGINE_DIR/bin/obj/editor.o" \
        "$ENGINE_DIR/bin/obj/engine.o" \
        "$ENGINE_DIR/bin/obj/double_pendulum_main.o" \
        -L"$ENGINE_DIR/lib/sdl3/lib" \
        -Wl,-rpath,@executable_path/../../../lib/sdl3/lib \
        -Wl,-rpath,"$ENGINE_DIR/lib/sdl3/lib" \
        -lSDL3 \
        -o double_pendulum

# Handle running with options (e.g. -e for edit mode, -d for demo mode)
if [ "$1" == "--no-run" ]; then
    exit 0
fi

if [ "$1" == "-e" ] || [ "$1" == "--edit" ]; then
    ./double_pendulum -e
elif [ "$1" == "-d" ] || [ "$1" == "--demo" ]; then
    ./double_pendulum -d
else
    ./double_pendulum "$@"
fi
