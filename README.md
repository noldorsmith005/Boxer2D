# Boxer 2D Engine

A modular, hardware-accelerated 2D game and physics simulation engine written in modern **C++20** using **SDL3**.

Boxer is built around a clean separation of concerns: pure computational simulation lives in decoupled, reusable modules (`modules/`), while the application orchestrator, interactive visual editor, scene serialization, and runtime loop live in `src/`.

---

## Architecture Overview

```
                          +---------------------------------------+
                          |             Boxer::Engine             |
                          |         (src/engine.cpp/.hpp)         |
                          +-------------------+-------------------+
                                              |
            +------------------+--------------+-------------+------------------+
            |                  |                            |                  |
    +-------v-------+  +-------v-------+            +-------v-------+  +-------v-------+
    |    Physics    |  |   Renderer    |            | Audio Engine  |  |   Particles   |
    | (World/Bodies)|  |  (SDL3 / 2D)  |            | (Spatial 2D)  |  |  (Emitters)   |
    +-------+-------+  +-------+-------+            +-------+-------+  +-------+-------+
            |                  |                            |                  |
            +------------------+--------------+-------------+------------------+
                                              |
                          +-------------------+-------------------+
                          |         Editor / UI / Tooling         |
                          |  (src/editor.cpp, ui.cpp, scene_*)    |
                          +---------------------------------------+
```

### Module Structure

| Directory | Subsystem | Description |
| :--- | :--- | :--- |
| `modules/physics/` | **Physics Engine** | Pure computational 2D rigid/kinematic physics simulation, collision detection, XPBD constraint/joint solver, and spatial hash field. Independent of rendering. |
| `modules/renderer/`| **2D Renderer** | Hardware-accelerated SDL3 renderer supporting camera transforms, logical presentation scaling, textured primitives, and immediate geometric drawing. |
| `modules/audio/` | **Audio Engine** | Multi-channel 48kHz audio mixer with real-time 2D spatialization (distance attenuation and stereo pan), streaming music, and procedural sound synthesis. |
| `modules/particles/`| **Particle System** | Configurable particle emitters with presets (Explosion, Sparks, Smoke, Fire, MagicStars) and physical boundary collision. |
| `modules/scripting/`| **Native Scripting**| Dynamic C++ script attachment registry with lifecycle callbacks (`onStart`, `onUpdate`, `onCollision`, `onDestroy`). |
| `modules/math/` | **Core Math** | 2D vector (`Vec2`), axis-aligned bounding box (`Rect`), and RGBA color (`Color`) structures. |
| `modules/core/` | **Core / JSON** | Lightweight JSON parser and serializer for scene persistence. |
| `src/` | **Engine & Editor** | High-level engine coordinator (`Engine`), visual editor (`Editor`), lightweight immediate UI (`UIContext`), and scene serializer (`SceneSerializer`). |
| `demos/` | **Showcase Demos** | Standalone sample games and physical simulations demonstrating engine capabilities. |

---

## Core Engine Loop

The engine's lifecycle is orchestrated inside `Engine::step()` (`src/engine.cpp`), executed every frame:

```
+--------------------------------------------------------------------------------+
|                             Boxer Engine Frame Loop                            |
+--------------------------------------------------------------------------------+
| 1. Compute & Clamp Delta Time (dt)                                             |
| 2. Process Input & Events (SDL_PollEvent -> Logical Viewport -> Editor -> App) |
| 3. Update Audio Listener (Position synchronized with 2D Camera)                |
| 4. Run Game Update Hook (engine.onUpdate(dt))                                  |
| 5. Step Physics World & Particle System (Substepping + XPBD Constraints)      |
| 6. Render Frame:                                                               |
|    * Apply Camera Transform (World -> Screen)                                  |
|    * Draw World Bodies, Bounds, Joints & RenderObjects                         |
|    * Render Particle System                                                    |
|    * Trigger Custom onRender(renderer) Hook                                    |
|    * Render Editor Gizmos / Toolbar / Inspector (if in Edit Mode)              |
|    * Present Frame Buffer (SDL_RenderPresent)                                  |
+--------------------------------------------------------------------------------+
```

1. **Delta Time**: Measured via `SDL_GetTicksNS()` and clamped (max 0.1s) to prevent physics tunneling during stalls.
2. **Event Dispatching**: SDL events pass through `Renderer::convertEvent()` (normalizing window pixel coords to logical resolution), then feed the interactive editor (if enabled) before calling the user's `onEvent` hook.
3. **Audio Listener Synchronization**: Automatically synchronizes spatial audio listening position and hearing/panning radius with the camera.
4. **Physics Stepping**: Advances kinematics, forces, constraints, collisions, and particle behaviors.
5. **Rendering Phase**: Applies letterboxing and camera zoom/offset, draws the physical world state (`drawWorld`), particle layers, custom game UI overlays, and editor widgets.

---

## Physics Engine (`World` & Bodies)

The physics subsystem (`modules/physics/`) is fully decoupled from rendering and window management:

### Body Types
* **`StaticBody`**: Stationary colliders (rectangles, rounded rectangles, circles, triangles). Unaffected by forces, but imparts friction and restitution onto moving bodies.
* **`KinematicBody`**: Dynamic physical entity featuring mass, velocity, acceleration, mutual gravitational pull, restitution/rigidity, surface rolling rotation, drag susceptibility, and motion trail tracking (`trailHistory`).

### Substepping & Constraint Pipeline
1. **Substepping**: Divides frame `dt` into discrete sub-steps (`subSteps = 4` default) for numerical stability.
2. **Force & Velocity Integration**:
   $$\vec{v} \leftarrow \vec{v} + \left(\frac{\vec{F}_{\text{accum}}}{m} + \vec{g}\right) \Delta t$$
3. **Position Integration**:
   $$\vec{x} \leftarrow \vec{x} + \vec{v} \Delta t$$
4. **XPBD Distance Constraints**: Solves `DistanceJoint` constraints between bodies or fixed world anchors using iterative position projection (rest length, stiffness, and compliance).
5. **Collision Detection & Resolution**:
   * **Broadphase**: Spatial hashing (`CollisionBodyField`) and AABB bounds rejection.
   * **Narrowphase**: Accurate circle-to-circle and circle-to-OBB (oriented bounding box) intersection with contact manifolds.
   * **Impulse Resolution**: Conserves linear momentum, resolves elastic/inelastic bounces, and applies surface friction rolling.
   * **Custom Collision Hooks**: `onKinematicCollision` allows intercepting contacts (e.g. planetary accretion or destruction).
6. **Deferred Mutations**: Body additions and deletions triggered during collisions are queued and safely resolved at the end of the physics sub-step.

---

## 2D Renderer & Camera

Built on **SDL3** hardware acceleration (`modules/renderer/`):

* **Logical Presentation**: Automatically handles resolution-independent scaling (e.g. 1280x720 logical canvas letterboxed to arbitrary screen sizes).
* **2D Camera (`Camera2D`)**: Provides bi-directional screen-to-world and world-to-screen coordinate mapping, zoom, panning, and target tracking.
* **Immediate-Style Primitives**:
  * Points, lines, thick lines, and polygons.
  * Rectangles and rounded rectangles (filled or outlined).
  * Circles, ellipses, and rings.
  * Linear color gradients and checkerboard textures.
  * Rotated and flipped textured quads (`SDL_RenderGeometry`).
* **Visual Annotations (`RenderObject`)**: In-world visual effects including animated expanding shockwaves, glowing pulses, motion trails, text labels, and directional arrows.

---

## Audio Subsystem

The audio engine (`modules/audio/`) delivers 48kHz multi-channel mixing:

* **2D Spatial Audio**: Sound positions in world space are dynamically panned and attenuated based on the camera listener's position.
* **Procedural Synthesizer**: Built-in procedural sound generator (`playSynth`) producing retro game effects without external assets (Click, Select, Jump, Explosion, Coin, Laser, Hit, Bounce).
* **Music & Stream Playback**: Background audio streaming with looping and volume fading.

---

## Native Scripting

Boxer provides a macro-based script registry (`modules/scripting/`):

```cpp
#include <boxer.hpp>

class BouncerScript : public Boxer::Script {
public:
    void onStart(Boxer::Body* body, Boxer::World* world) override {
        // Initialization logic
    }

    void onUpdate(Boxer::Body* body, Boxer::World* world, float dt) override {
        // Per-frame logic
    }

    void onCollision(Boxer::Body* body, Boxer::Body* other, const Boxer::Vec2& normal, float penetration) override {
        // Collision response
    }

    const char* getName() const override { return "Bouncer"; }
};

BOXER_REGISTER_SCRIPT(BouncerScript);
```

Scripts can be attached to any body dynamically or defined inside scene JSON files.

---

## Interactive Editor Mode

Boxer features an integrated scene editor built with a lightweight immediate-mode GUI (`src/editor.cpp`, `src/ui.cpp`):

* **Launch with Editor**: Run any Boxer application with `-e` or `--editor`:
  ```bash
  ./bin/boxer --editor
  # or load a specific scene:
  ./bin/boxer --editor path/to/scene.json
  ```
* **Editor Features**:
  * **Interactive Manipulation**: Translate, scale (8 corner/edge handles), and rotate entities with gizmos.
  * **Inspector Panel**: Live-tune mass, restitution, friction, colors, shapes, velocities, and attached scripts.
  * **Entity Creation**: Add static bodies, kinematic bodies, render objects, distance joints, and particle emitters.
  * **Simulation Control**: Spacebar toggles Play/Pause; `R` resets the scene to initial state; `F1` toggles collision debug fields.
  * **Scene Persistence**: Save and reload scenes directly to and from JSON (`src/scene_serializer.cpp`).

---

## Demos & Simulations

The repository includes ready-to-run demos showcasing different capabilities:

| Demo | Path | Description |
| :--- | :--- | :--- |
| **Geometry Dash** | `demos/geodash/` | Full platformer clone with calibrated jump curves, particle trails, and procedural chiptune synth music. |
| **Tetris** | `demos/tetris/` | Complete Tetris clone featuring SRS (Super Rotation System) wall kicks, ghost pieces, line clear animations, and hold queues. |
| **Planetary Orbits**| `demos/simulations/planets/` | N-body gravitational orbital simulation with particle trails, body glowing, and accretion on collision. |
| **Double Pendulum** | `demos/simulations/pendulum/`| Chaotic double pendulum using Boxer's XPBD distance constraint solver. |
| **Bouncy Balls** | `demos/simulations/balls/` | Elastic collision simulation over deflector ramps and catch funnels with attached scripts. |

---

## Building & Running

### Requirements
* macOS (Darwin) or Linux
* C++20 compatible compiler (`clang++` or `g++`)
* SDL3 (pre-bundled under `lib/sdl3` for macOS)

### Quick Build (Core Engine)
```bash
# Build and run the Boxer engine
./src/make.sh

# Run with the interactive editor enabled
./src/make.sh -e

# Compile without running
./src/make.sh --no-run
```

### Running Demos
Each demo has its own compilation script in its folder:
```bash
# Run Geometry Dash
cd demos/geodash && ./make.sh

# Run Tetris
cd demos/tetris && ./make.sh

# Run Planetary Simulation
cd demos/simulations/planets && ./make.sh
```
