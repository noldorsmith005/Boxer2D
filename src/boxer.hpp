#pragma once

// Core Math Modules
#include "../modules/math/vec2.hpp"
#include "../modules/math/rect.hpp"
#include "../modules/math/color.hpp"

// Physics Module (Pure Computational Simulation)
#include "../modules/physics/physics_engine.hpp"

// Particles Module
#include "../modules/particles/particle_system.hpp"

// Audio Module (Spatial 2D & Global Audio)
#include "../modules/audio/audio_engine.hpp"

// Scripting Module (Native C++ Script Attachment)
#include "../modules/scripting/script.hpp"

// Renderer Module (Drawing & Presentation)
#include "../modules/renderer/renderer.hpp"
#include "../modules/renderer/camera.hpp"
#include "../modules/renderer/texture.hpp"
#include "../modules/renderer/sprite.hpp"

// Core Modules
#include "../modules/core/json.hpp"

// Engine Core (src/)
#include "ui.hpp"
#include "scene_serializer.hpp"
#include "editor.hpp"
#include "engine.hpp"
