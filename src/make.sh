#!/usr/bin/env bash
set -e

cd "$(dirname "$0")"
mkdir -p ../bin/obj

# Compile source files into bin/obj
clang++ -std=c++20 -O2 -I../lib/sdl3/include -I../modules -I. -c main.cpp -o ../bin/obj/main.o
clang++ -std=c++20 -O2 -I../lib/sdl3/include -I../modules -I. -c ../modules/renderer/renderer.cpp -o ../bin/obj/renderer.o
clang++ -std=c++20 -O2 -I../lib/sdl3/include -I../modules -I. -c ../modules/renderer/texture.cpp -o ../bin/obj/texture.o
clang++ -std=c++20 -O2 -I../lib/sdl3/include -I../modules -I. -c ../modules/physics/physics_engine.cpp -o ../bin/obj/physics_engine.o
clang++ -std=c++20 -O2 -I../lib/sdl3/include -I../modules -I. -c ../modules/audio/audio_engine.cpp -o ../bin/obj/audio_engine.o
clang++ -std=c++20 -O2 -I../lib/sdl3/include -I../modules -I. -c ../modules/particles/particle_system.cpp -o ../bin/obj/particle_system.o
clang++ -std=c++20 -O2 -I../lib/sdl3/include -I../modules -I. -c ../modules/scripting/script.cpp -o ../bin/obj/script.o
clang++ -std=c++20 -O2 -I../lib/sdl3/include -I../modules -I. -c ui.cpp -o ../bin/obj/ui.o
clang++ -std=c++20 -O2 -I../lib/sdl3/include -I../modules -I. -c scene_serializer.cpp -o ../bin/obj/scene_serializer.o
clang++ -std=c++20 -O2 -I../lib/sdl3/include -I../modules -I. -c editor.cpp -o ../bin/obj/editor.o
clang++ -std=c++20 -O2 -I../lib/sdl3/include -I../modules -I. -c engine.cpp -o ../bin/obj/engine.o

# Link into bin/boxer
clang++ ../bin/obj/renderer.o \
        ../bin/obj/texture.o \
        ../bin/obj/physics_engine.o \
        ../bin/obj/audio_engine.o \
        ../bin/obj/particle_system.o \
        ../bin/obj/script.o \
        ../bin/obj/ui.o \
        ../bin/obj/scene_serializer.o \
        ../bin/obj/editor.o \
        ../bin/obj/engine.o \
        ../bin/obj/main.o \
        -L../lib/sdl3/lib \
        -Wl,-rpath,@executable_path/../lib/sdl3/lib \
        -lSDL3 \
        -o ../bin/boxer

if [ "$1" == "--no-run" ]; then
    exit 0
fi

# Launch executable
../bin/boxer "$@"
