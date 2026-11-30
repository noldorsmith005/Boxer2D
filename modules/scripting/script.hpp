#pragma once

#include "../math/vec2.hpp"
#include "../math/color.hpp"
#include <string>
#include <vector>
#include <memory>
#include <functional>
#include <unordered_map>
#include <SDL3/SDL.h>

namespace Boxer {

class Body;
class World;
class AudioEngine;

/**
 * @brief Base class for native C++ scripts attachable to scene bodies.
 */
class Script {
public:
    virtual ~Script() = default;

    /// Called once when the simulation starts or when attached
    virtual void onStart(Body* body, World* world) {}

    /// Called every physics/simulation tick
    virtual void onUpdate(Body* body, World* world, float dt) {}

    /// Called when the attached body collides with another body
    virtual void onCollision(Body* body, Body* other, const Vec2& normal, float penetration) {}

    /// Called when the body or script is destroyed
    virtual void onDestroy(Body* body, World* world) {}

    /// Unique identifier name of the script
    [[nodiscard]] virtual const char* getName() const = 0;
};

using ScriptFactory = std::function<std::unique_ptr<Script>()>;

/**
 * @brief Central registry of script factories.
 */
class ScriptRegistry {
public:
    static void registerScript(const std::string& name, ScriptFactory factory);
    static std::unique_ptr<Script> create(const std::string& name);
    static std::vector<std::string> getRegisteredNames();
    static void initBuiltinScripts();

private:
    static std::unordered_map<std::string, ScriptFactory>& getRegistry();
};

#define BOXER_REGISTER_SCRIPT(ClassName) \
    struct ClassName##Registrar { \
        ClassName##Registrar() { \
            Boxer::ScriptRegistry::registerScript(#ClassName, []() { \
                return std::make_unique<ClassName>(); \
            }); \
        } \
    }; \
    static ClassName##Registrar s_##ClassName##Registrar;

} // namespace Boxer
