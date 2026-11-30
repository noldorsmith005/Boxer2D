#pragma once

#include "../modules/physics/physics_engine.hpp"
#include "../modules/particles/particle_system.hpp"
#include "../modules/core/json.hpp"
#include <string>

namespace Boxer {

class SceneSerializer {
public:
    static bool saveToFile(const World& world, const std::string& filepath, int indent = 2,
                           const ParticleSystem* ps = nullptr);
    static bool loadFromFile(World& world, const std::string& filepath, std::string* errorMsg = nullptr,
                             ParticleSystem* ps = nullptr);
    static bool applyJsonToWorld(World& world, const std::string& filepath, std::string* errorMsg = nullptr);

    static JsonValue serializeWorld(const World& world, const ParticleSystem* ps = nullptr);
    static bool deserializeWorld(World& world, const JsonValue& json, std::string* errorMsg = nullptr,
                                 ParticleSystem* ps = nullptr);
    static bool mergeJsonWithWorld(World& world, const JsonValue& json, std::string* errorMsg = nullptr,
                                   ParticleSystem* ps = nullptr);

    // Shape / Type helpers
    static std::string shapeToString(BodyShapeType shape);
    static BodyShapeType stringToShape(const std::string& str);

    static std::string renderObjectTypeToString(RenderObjectType type);
    static RenderObjectType stringToRenderObjectType(const std::string& str);

    static std::string emitterPresetToString(EmitterPreset preset);
    static EmitterPreset stringToEmitterPreset(const std::string& str);

    static JsonValue serializeColor(const Color& color);
    static Color deserializeColor(const JsonValue& json, const Color& def = Color::White());

    static JsonValue serializeVec2(const Vec2& vec);
    static Vec2 deserializeVec2(const JsonValue& json, const Vec2& def = Vec2{0.0f, 0.0f});

    static JsonValue serializeRect(const Rect& rect);
    static Rect deserializeRect(const JsonValue& json, const Rect& def = Rect{0.0f, 0.0f, 0.0f, 0.0f});
};

} // namespace Boxer
