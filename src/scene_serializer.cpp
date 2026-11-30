#include "scene_serializer.hpp"
#include <iostream>

namespace Boxer {

std::string SceneSerializer::shapeToString(BodyShapeType shape) {
    switch (shape) {
        case BodyShapeType::Circle: return "Circle";
        case BodyShapeType::Rectangle: return "Rectangle";
        case BodyShapeType::RoundedRectangle: return "RoundedRectangle";
        case BodyShapeType::Triangle: return "Triangle";
        case BodyShapeType::Star: return "Star";
        case BodyShapeType::Capsule: return "Capsule";
    }
    return "Circle";
}

BodyShapeType SceneSerializer::stringToShape(const std::string& str) {
    if (str == "Rectangle" || str == "rect" || str == "box" || str == "Rect") return BodyShapeType::Rectangle;
    if (str == "RoundedRectangle" || str == "rounded_rect" || str == "Round") return BodyShapeType::RoundedRectangle;
    if (str == "Triangle" || str == "triangle" || str == "Tri") return BodyShapeType::Triangle;
    if (str == "Star" || str == "star") return BodyShapeType::Star;
    if (str == "Capsule" || str == "capsule") return BodyShapeType::Capsule;
    return BodyShapeType::Circle;
}

std::string SceneSerializer::renderObjectTypeToString(RenderObjectType type) {
    switch (type) {
        case RenderObjectType::Line: return "Line";
        case RenderObjectType::Arrow: return "Arrow";
        case RenderObjectType::Rect: return "Rect";
        case RenderObjectType::FilledRect: return "FilledRect";
        case RenderObjectType::RoundedRect: return "RoundedRect";
        case RenderObjectType::FilledRoundedRect: return "FilledRoundedRect";
        case RenderObjectType::Circle: return "Circle";
        case RenderObjectType::FilledCircle: return "FilledCircle";
        case RenderObjectType::Ring: return "Ring";
        case RenderObjectType::Glow: return "Glow";
        case RenderObjectType::Trail: return "Trail";
        case RenderObjectType::Triangle: return "Triangle";
        case RenderObjectType::FilledTriangle: return "FilledTriangle";
        case RenderObjectType::Polygon: return "Polygon";
        case RenderObjectType::FilledPolygon: return "FilledPolygon";
        case RenderObjectType::Text: return "Text";
    }
    return "Line";
}

RenderObjectType SceneSerializer::stringToRenderObjectType(const std::string& str) {
    if (str == "Arrow") return RenderObjectType::Arrow;
    if (str == "Rect") return RenderObjectType::Rect;
    if (str == "FilledRect") return RenderObjectType::FilledRect;
    if (str == "RoundedRect") return RenderObjectType::RoundedRect;
    if (str == "FilledRoundedRect") return RenderObjectType::FilledRoundedRect;
    if (str == "Circle") return RenderObjectType::Circle;
    if (str == "FilledCircle") return RenderObjectType::FilledCircle;
    if (str == "Ring") return RenderObjectType::Ring;
    if (str == "Glow") return RenderObjectType::Glow;
    if (str == "Trail") return RenderObjectType::Trail;
    if (str == "Triangle") return RenderObjectType::Triangle;
    if (str == "FilledTriangle") return RenderObjectType::FilledTriangle;
    if (str == "Polygon") return RenderObjectType::Polygon;
    if (str == "FilledPolygon") return RenderObjectType::FilledPolygon;
    if (str == "Text") return RenderObjectType::Text;
    return RenderObjectType::Line;
}

std::string SceneSerializer::emitterPresetToString(EmitterPreset preset) {
    switch (preset) {
        case EmitterPreset::Explosion: return "Explosion";
        case EmitterPreset::Sparks: return "Sparks";
        case EmitterPreset::Smoke: return "Smoke";
        case EmitterPreset::Fire: return "Fire";
        case EmitterPreset::MagicStars: return "MagicStars";
        case EmitterPreset::Custom: return "Custom";
    }
    return "Sparks";
}

EmitterPreset SceneSerializer::stringToEmitterPreset(const std::string& str) {
    if (str == "Explosion") return EmitterPreset::Explosion;
    if (str == "Sparks") return EmitterPreset::Sparks;
    if (str == "Smoke") return EmitterPreset::Smoke;
    if (str == "Fire") return EmitterPreset::Fire;
    if (str == "MagicStars") return EmitterPreset::MagicStars;
    return EmitterPreset::Custom;
}

JsonValue SceneSerializer::serializeColor(const Color& color) {
    JsonValue obj = JsonValue::object();
    obj["r"] = static_cast<int>(color.r);
    obj["g"] = static_cast<int>(color.g);
    obj["b"] = static_cast<int>(color.b);
    obj["a"] = static_cast<int>(color.a);
    return obj;
}

Color SceneSerializer::deserializeColor(const JsonValue& json, const Color& def) {
    if (json.isObject()) {
        uint8_t r = static_cast<uint8_t>(json["r"].asInt(def.r));
        uint8_t g = static_cast<uint8_t>(json["g"].asInt(def.g));
        uint8_t b = static_cast<uint8_t>(json["b"].asInt(def.b));
        uint8_t a = static_cast<uint8_t>(json["a"].asInt(def.a));
        return Color(r, g, b, a);
    } else if (json.isArray() && json.size() >= 3) {
        uint8_t r = static_cast<uint8_t>(json[0].asInt(def.r));
        uint8_t g = static_cast<uint8_t>(json[1].asInt(def.g));
        uint8_t b = static_cast<uint8_t>(json[2].asInt(def.b));
        uint8_t a = (json.size() >= 4) ? static_cast<uint8_t>(json[3].asInt(255)) : static_cast<uint8_t>(255);
        return Color(r, g, b, a);
    }
    return def;
}

JsonValue SceneSerializer::serializeVec2(const Vec2& vec) {
    JsonValue obj = JsonValue::object();
    obj["x"] = vec.x;
    obj["y"] = vec.y;
    return obj;
}

Vec2 SceneSerializer::deserializeVec2(const JsonValue& json, const Vec2& def) {
    if (json.isObject()) {
        return Vec2{json["x"].asFloat(def.x), json["y"].asFloat(def.y)};
    } else if (json.isArray() && json.size() >= 2) {
        return Vec2{json[0].asFloat(def.x), json[1].asFloat(def.y)};
    }
    return def;
}

JsonValue SceneSerializer::serializeRect(const Rect& rect) {
    JsonValue obj = JsonValue::object();
    obj["x"] = rect.x;
    obj["y"] = rect.y;
    obj["w"] = rect.w;
    obj["h"] = rect.h;
    return obj;
}

Rect SceneSerializer::deserializeRect(const JsonValue& json, const Rect& def) {
    if (json.isObject()) {
        return Rect{
            json["x"].asFloat(def.x),
            json["y"].asFloat(def.y),
            json["w"].asFloat(def.w),
            json["h"].asFloat(def.h)
        };
    } else if (json.isArray() && json.size() >= 4) {
        return Rect{json[0].asFloat(def.x), json[1].asFloat(def.y), json[2].asFloat(def.w), json[3].asFloat(def.h)};
    }
    return def;
}

JsonValue SceneSerializer::serializeWorld(const World& world, const ParticleSystem* ps) {
    JsonValue root = JsonValue::object();

    // 1. World Settings
    JsonValue worldObj = JsonValue::object();
    worldObj["gravity"] = serializeVec2(world.gravity);
    worldObj["drag"] = world.drag;
    worldObj["gravitationalConstant"] = world.gravitationalConstant;
    worldObj["bounds"] = serializeRect(world.bounds);
    worldObj["boundsEnabled"] = world.boundsEnabled;
    worldObj["boundsRestitution"] = world.boundsRestitution;
    worldObj["floorFriction"] = world.floorFriction;
    worldObj["subSteps"] = world.subSteps;
    worldObj["timeScale"] = world.timeScale;
    root["world"] = worldObj;

    // 2. Static Bodies
    JsonValue staticArray = JsonValue::array();
    for (const auto& sb : world.getStaticBodies()) {
        JsonValue bObj = JsonValue::object();
        bObj["id"] = sb->id;
        bObj["shape"] = shapeToString(sb->shapeType);
        bObj["x"] = sb->x_pos;
        bObj["y"] = sb->y_pos;
        bObj["rx"] = sb->x_rad;
        bObj["ry"] = sb->y_rad;
        bObj["rotation"] = sb->rotation;
        bObj["friction"] = sb->friction;
        if (!sb->scriptName.empty()) {
            bObj["script"] = sb->scriptName;
        }
        bObj["color"] = serializeColor(sb->color);
        bObj["outlineColor"] = serializeColor(sb->outlineColor);
        bObj["outlineThickness"] = sb->outlineThickness;
        staticArray.push_back(bObj);
    }
    root["staticBodies"] = staticArray;

    // 3. Kinematic Bodies
    JsonValue kinematicArray = JsonValue::array();
    for (const auto& kb : world.getKinematicBodies()) {
        JsonValue bObj = JsonValue::object();
        bObj["id"] = kb->id;
        bObj["shape"] = shapeToString(kb->shapeType);
        bObj["x"] = kb->x_pos;
        bObj["y"] = kb->y_pos;
        bObj["rx"] = kb->x_rad;
        bObj["ry"] = kb->y_rad;
        bObj["vx"] = kb->x_vel;
        bObj["vy"] = kb->y_vel;
        bObj["mass"] = kb->mass;
        bObj["density"] = kb->density;
        bObj["gravity"] = kb->gravity;
        bObj["rigidity"] = kb->rigidity;
        bObj["colliding"] = kb->colliding;
        bObj["isFixed"] = kb->isFixed;
        bObj["rotSpeed"] = kb->rotSpeed;
        bObj["rotation"] = kb->rotation;
        if (!kb->scriptName.empty()) {
            bObj["script"] = kb->scriptName;
        }
        if (kb->trailLifetime > 0.0f) bObj["trailLifetime"] = kb->trailLifetime;
        bObj["color"] = serializeColor(kb->color);
        bObj["outlineColor"] = serializeColor(kb->outlineColor);
        bObj["outlineThickness"] = kb->outlineThickness;
        kinematicArray.push_back(bObj);
    }
    root["kinematicBodies"] = kinematicArray;

    // 4. Render Objects
    JsonValue renderArray = JsonValue::array();
    for (const auto& ro : world.getRenderObjects()) {
        JsonValue roObj = JsonValue::object();
        roObj["type"] = renderObjectTypeToString(ro.type);
        if (ro.targetBodyId > 0) roObj["targetBodyId"] = static_cast<int>(ro.targetBodyId);
        roObj["x"] = ro.position.x;
        roObj["y"] = ro.position.y;
        roObj["p1"] = serializeVec2(ro.p1);
        roObj["p2"] = serializeVec2(ro.p2);
        roObj["p3"] = serializeVec2(ro.p3);
        roObj["size"] = serializeVec2(ro.size);
        roObj["radius"] = ro.radius;
        roObj["innerRadius"] = ro.innerRadius;
        roObj["outerRadius"] = ro.outerRadius;
        if (ro.maxRadius > 0.0f) roObj["maxRadius"] = ro.maxRadius;
        if (ro.thickness != 2.5f) roObj["thickness"] = ro.thickness;
        roObj["cornerRadius"] = ro.cornerRadius;
        roObj["rotation"] = ro.rotation;
        roObj["color"] = serializeColor(ro.color);
        roObj["secondaryColor"] = serializeColor(ro.secondaryColor);
        roObj["tertiaryColor"] = serializeColor(ro.tertiaryColor);
        if (!ro.text.empty()) {
            roObj["text"] = ro.text;
            roObj["textScale"] = ro.textScale;
        }
        roObj["lifetime"] = ro.lifetime;
        if (ro.maxLifetime > 0.0f) roObj["maxLifetime"] = ro.maxLifetime;
        if (ro.expanding) roObj["expanding"] = ro.expanding;
        if (ro.fadeAlpha) roObj["fadeAlpha"] = ro.fadeAlpha;
        if (ro.pulseSpeed > 0.0f) roObj["pulseSpeed"] = ro.pulseSpeed;
        renderArray.push_back(roObj);
    }
    root["renderObjects"] = renderArray;

    // 5. Distance Joints
    JsonValue jointArray = JsonValue::array();
    for (const auto& j : world.getDistanceJoints()) {
        JsonValue jObj = JsonValue::object();
        jObj["id"] = j.id;
        jObj["bodyAId"] = j.bodyAId;
        jObj["bodyBId"] = j.bodyBId;
        jObj["localAnchorA"] = serializeVec2(j.localAnchorA);
        jObj["localAnchorB"] = serializeVec2(j.localAnchorB);
        jObj["length"] = j.length;
        jObj["stiffness"] = j.stiffness;
        jObj["damping"] = j.damping;
        jObj["compliance"] = j.compliance;
        jObj["color"] = serializeColor(j.color);
        jObj["thickness"] = j.thickness;
        jObj["visible"] = j.visible;
        jointArray.push_back(jObj);
    }
    root["joints"] = jointArray;

    // 6. Particle Emitters
    if (ps) {
        JsonValue emitterArray = JsonValue::array();
        for (const auto& e : ps->getEmitters()) {
            JsonValue eObj = JsonValue::object();
            eObj["id"] = e.id;
            if (e.targetBodyId > 0) eObj["targetBodyId"] = static_cast<int>(e.targetBodyId);
            eObj["x"] = e.position.x;
            eObj["y"] = e.position.y;
            eObj["dirX"] = e.direction.x;
            eObj["dirY"] = e.direction.y;
            eObj["spread"] = e.spreadAngle;
            eObj["preset"] = emitterPresetToString(e.preset);
            eObj["continuous"] = e.continuous;
            eObj["spawnRate"] = e.spawnRate;
            eObj["burstCount"] = e.burstCount;
            eObj["minSpeed"] = e.minSpeed;
            eObj["maxSpeed"] = e.maxSpeed;
            eObj["minLifetime"] = e.minLifetime;
            eObj["maxLifetime"] = e.maxLifetime;
            eObj["startSize"] = e.startSize;
            eObj["endSize"] = e.endSize;
            eObj["startColor"] = serializeColor(e.startColor);
            eObj["endColor"] = serializeColor(e.endColor);
            eObj["gravity"] = serializeVec2(e.gravity);
            emitterArray.push_back(eObj);
        }
        root["particleEmitters"] = emitterArray;
    }

    return root;
}

bool SceneSerializer::deserializeWorld(World& world, const JsonValue& root, std::string* errorMsg, ParticleSystem* ps) {
    if (!root.isObject()) {
        if (errorMsg) *errorMsg = "Root JSON must be an object";
        return false;
    }

    world.clear();
    return mergeJsonWithWorld(world, root, errorMsg, ps);
}

bool SceneSerializer::mergeJsonWithWorld(World& world, const JsonValue& root, std::string* errorMsg, ParticleSystem* ps) {
    if (!root.isObject()) {
        if (errorMsg) *errorMsg = "Root JSON must be an object";
        return false;
    }

    // 1. World settings
    if (root.contains("world")) {
        const auto& worldObj = root["world"];
        world.gravity = deserializeVec2(worldObj["gravity"], world.gravity);
        world.drag = worldObj["drag"].asFloat(world.drag);
        world.gravitationalConstant = worldObj["gravitationalConstant"].asFloat(world.gravitationalConstant);
        world.bounds = deserializeRect(worldObj["bounds"], world.bounds);
        world.boundsEnabled = worldObj["boundsEnabled"].asBool(world.boundsEnabled);
        world.boundsRestitution = worldObj["boundsRestitution"].asFloat(world.boundsRestitution);
        world.floorFriction = worldObj["floorFriction"].asFloat(world.floorFriction);
        world.subSteps = worldObj["subSteps"].asInt(world.subSteps);
        world.timeScale = worldObj["timeScale"].asFloat(world.timeScale);
    }

    // 2. Static Bodies - update existing or add new
    if (root.contains("staticBodies") && root["staticBodies"].isArray()) {
        const auto& sArr = root["staticBodies"];
        auto& existingStatic = world.getStaticBodies();

        for (size_t i = 0; i < sArr.size(); ++i) {
            const auto& bObj = sArr[i];
            if (i < existingStatic.size()) {
                auto* sb = existingStatic[i].get();
                if (bObj.contains("shape")) sb->shapeType = stringToShape(bObj["shape"].asString());
                if (bObj.contains("x")) sb->x_pos = bObj["x"].asFloat(sb->x_pos);
                if (bObj.contains("y")) sb->y_pos = bObj["y"].asFloat(sb->y_pos);
                if (bObj.contains("rx")) sb->x_rad = bObj["rx"].asFloat(sb->x_rad);
                if (bObj.contains("ry")) sb->y_rad = bObj["ry"].asFloat(sb->y_rad);
                if (bObj.contains("rotation")) sb->rotation = bObj["rotation"].asFloat(sb->rotation);
                if (bObj.contains("friction")) sb->friction = bObj["friction"].asFloat(sb->friction);
                if (bObj.contains("script")) sb->attachScript(bObj["script"].asString());
                if (bObj.contains("color")) sb->color = deserializeColor(bObj["color"], sb->color);
                if (bObj.contains("outlineColor")) sb->outlineColor = deserializeColor(bObj["outlineColor"], sb->outlineColor);
                if (bObj.contains("outlineThickness")) sb->outlineThickness = bObj["outlineThickness"].asFloat(sb->outlineThickness);
            } else {
                StaticBody sb;
                sb.shapeType = stringToShape(bObj["shape"].asString("Rectangle"));
                sb.x_pos = bObj["x"].asFloat(0.0f);
                sb.y_pos = bObj["y"].asFloat(0.0f);
                sb.x_rad = bObj["rx"].asFloat(40.0f);
                sb.y_rad = bObj["ry"].asFloat(16.0f);
                sb.rotation = bObj["rotation"].asFloat(0.0f);
                sb.friction = bObj["friction"].asFloat(0.25f);
                if (bObj.contains("script")) sb.attachScript(bObj["script"].asString());
                sb.color = deserializeColor(bObj["color"], Color(60, 80, 110));
                sb.outlineColor = deserializeColor(bObj["outlineColor"], Color::CornflowerBlue());
                sb.outlineThickness = bObj["outlineThickness"].asFloat(0.0f);
                world.addStaticBody(sb);
            }
        }
    }

    // 3. Kinematic Bodies - update existing or add new
    if (root.contains("kinematicBodies") && root["kinematicBodies"].isArray()) {
        const auto& kArr = root["kinematicBodies"];
        auto& existingKinematic = world.getKinematicBodies();

        for (size_t i = 0; i < kArr.size(); ++i) {
            const auto& bObj = kArr[i];
            if (i < existingKinematic.size()) {
                auto* kb = existingKinematic[i].get();
                if (bObj.contains("shape")) kb->shapeType = stringToShape(bObj["shape"].asString());
                if (bObj.contains("x")) kb->x_pos = bObj["x"].asFloat(kb->x_pos);
                if (bObj.contains("y")) kb->y_pos = bObj["y"].asFloat(kb->y_pos);
                if (bObj.contains("rx")) kb->x_rad = bObj["rx"].asFloat(kb->x_rad);
                if (bObj.contains("ry")) kb->y_rad = bObj["ry"].asFloat(kb->y_rad);
                if (bObj.contains("rotation")) kb->rotation = bObj["rotation"].asFloat(kb->rotation);
                if (bObj.contains("color")) kb->color = deserializeColor(bObj["color"], kb->color);
                if (bObj.contains("outlineColor")) kb->outlineColor = deserializeColor(bObj["outlineColor"], kb->outlineColor);
                if (bObj.contains("rigidity")) kb->rigidity = bObj["rigidity"].asFloat(kb->rigidity);
                if (bObj.contains("mass")) kb->mass = bObj["mass"].asFloat(kb->mass);
                if (bObj.contains("density")) kb->density = bObj["density"].asFloat(kb->density);
                if (bObj.contains("colliding")) kb->colliding = bObj["colliding"].asBool(kb->colliding);
                if (bObj.contains("isFixed")) kb->isFixed = bObj["isFixed"].asBool(kb->isFixed);
                if (bObj.contains("script")) kb->attachScript(bObj["script"].asString());
                if (bObj.contains("trailLifetime")) kb->trailLifetime = bObj["trailLifetime"].asFloat(kb->trailLifetime);
                if (bObj.contains("gravity")) kb->gravity = bObj["gravity"].asFloat(kb->gravity);
                if (bObj.contains("outlineThickness")) kb->outlineThickness = bObj["outlineThickness"].asFloat(kb->outlineThickness);
            } else {
                KinematicBody kb;
                kb.shapeType = stringToShape(bObj["shape"].asString("Circle"));
                kb.x_pos = bObj["x"].asFloat(0.0f);
                kb.y_pos = bObj["y"].asFloat(0.0f);
                kb.x_rad = bObj["rx"].asFloat(20.0f);
                kb.y_rad = bObj["ry"].asFloat(20.0f);
                kb.x_vel = bObj["vx"].asFloat(0.0f);
                kb.y_vel = bObj["vy"].asFloat(0.0f);
                kb.mass = bObj["mass"].asFloat(3.0f);
                kb.density = bObj["density"].asFloat(1.0f);
                kb.gravity = bObj["gravity"].asFloat(0.0f);
                kb.rigidity = bObj["rigidity"].asFloat(0.85f);
                kb.colliding = bObj["colliding"].asBool(true);
                kb.isFixed = bObj["isFixed"].asBool(false);
                if (bObj.contains("script")) kb.attachScript(bObj["script"].asString());
                kb.trailLifetime = bObj["trailLifetime"].asFloat(0.0f);
                kb.color = deserializeColor(bObj["color"], Color::Cyan());
                kb.outlineColor = deserializeColor(bObj["outlineColor"], Color::White());
                kb.outlineThickness = bObj["outlineThickness"].asFloat(0.0f);
                world.addKinematicBody(kb);
            }
        }
    }

    // 4. Render Objects
    if (root.contains("renderObjects") && root["renderObjects"].isArray()) {
        const auto& roArr = root["renderObjects"];
        if (world.getRenderObjects().empty()) {
            for (size_t i = 0; i < roArr.size(); ++i) {
                const auto& roObj = roArr[i];
                RenderObject ro;
                ro.type = stringToRenderObjectType(roObj["type"].asString("Line"));
                ro.targetBodyId = static_cast<uint32_t>(roObj["targetBodyId"].asInt(0));
                ro.position = Vec2{roObj["x"].asFloat(0.0f), roObj["y"].asFloat(0.0f)};
                ro.p1 = deserializeVec2(roObj["p1"]);
                ro.p2 = deserializeVec2(roObj["p2"]);
                ro.p3 = deserializeVec2(roObj["p3"]);
                ro.size = deserializeVec2(roObj["size"]);
                ro.radius = roObj["radius"].asFloat(0.0f);
                ro.innerRadius = roObj["innerRadius"].asFloat(0.0f);
                ro.outerRadius = roObj["outerRadius"].asFloat(0.0f);
                ro.maxRadius = roObj["maxRadius"].asFloat(0.0f);
                ro.thickness = roObj["thickness"].asFloat(2.5f);
                ro.cornerRadius = roObj["cornerRadius"].asFloat(4.0f);
                ro.rotation = roObj["rotation"].asFloat(0.0f);
                ro.color = deserializeColor(roObj["color"], Color::White());
                ro.secondaryColor = deserializeColor(roObj["secondaryColor"], Color::White());
                ro.tertiaryColor = deserializeColor(roObj["tertiaryColor"], Color::White());
                ro.text = roObj["text"].asString("");
                ro.textScale = roObj["textScale"].asFloat(1.0f);
                ro.lifetime = roObj["lifetime"].asFloat(-1.0f);
                ro.maxLifetime = roObj["maxLifetime"].asFloat(-1.0f);
                ro.expanding = roObj["expanding"].asBool(false);
                ro.fadeAlpha = roObj["fadeAlpha"].asBool(false);
                ro.pulseSpeed = roObj["pulseSpeed"].asFloat(0.0f);
                world.addRenderObject(ro);
            }
        }
    }

    // 5. Distance Joints
    if (root.contains("joints") && root["joints"].isArray()) {
        const auto& jArr = root["joints"];
        auto& existingJoints = world.getDistanceJoints();
        for (size_t i = 0; i < jArr.size(); ++i) {
            const auto& jObj = jArr[i];
            if (i < existingJoints.size()) {
                auto& j = existingJoints[i];
                if (jObj.contains("length")) j.length = jObj["length"].asFloat(j.length);
                if (jObj.contains("stiffness")) j.stiffness = jObj["stiffness"].asFloat(j.stiffness);
                if (jObj.contains("damping")) j.damping = jObj["damping"].asFloat(j.damping);
                if (jObj.contains("compliance")) j.compliance = jObj["compliance"].asFloat(j.compliance);
                if (jObj.contains("thickness")) j.thickness = jObj["thickness"].asFloat(j.thickness);
                if (jObj.contains("visible")) j.visible = jObj["visible"].asBool(j.visible);
                if (jObj.contains("color")) j.color = deserializeColor(jObj["color"], j.color);
            } else {
                DistanceJoint j;
                j.id = static_cast<uint32_t>(jObj["id"].asInt(0));
                j.bodyAId = static_cast<uint32_t>(jObj["bodyAId"].asInt(0));
                j.bodyBId = static_cast<uint32_t>(jObj["bodyBId"].asInt(0));
                j.localAnchorA = deserializeVec2(jObj["localAnchorA"]);
                j.localAnchorB = deserializeVec2(jObj["localAnchorB"]);
                j.length = jObj["length"].asFloat(100.0f);
                j.stiffness = jObj["stiffness"].asFloat(1.0f);
                j.damping = jObj["damping"].asFloat(0.0f);
                j.compliance = jObj["compliance"].asFloat(0.0f);
                j.color = deserializeColor(jObj["color"], Color(180, 195, 215, 220));
                j.thickness = jObj["thickness"].asFloat(3.5f);
                j.visible = jObj["visible"].asBool(true);
                world.addDistanceJoint(j);
            }
        }
    }

    // 6. Particle Emitters
    if (ps && root.contains("particleEmitters") && root["particleEmitters"].isArray()) {
        ps->clear();
        const auto& eArr = root["particleEmitters"];
        for (size_t i = 0; i < eArr.size(); ++i) {
            const auto& eObj = eArr[i];
            ParticleEmitter pe;
            pe.id = static_cast<uint32_t>(eObj["id"].asInt(0));
            pe.targetBodyId = static_cast<uint32_t>(eObj["targetBodyId"].asInt(0));
            pe.position = Vec2{eObj["x"].asFloat(0.0f), eObj["y"].asFloat(0.0f)};
            pe.direction = Vec2{eObj["dirX"].asFloat(0.0f), eObj["dirY"].asFloat(-1.0f)};
            pe.spreadAngle = eObj["spread"].asFloat(45.0f);
            pe.preset = stringToEmitterPreset(eObj["preset"].asString("Sparks"));
            pe.continuous = eObj["continuous"].asBool(true);
            pe.spawnRate = eObj["spawnRate"].asFloat(40.0f);
            pe.burstCount = eObj["burstCount"].asInt(25);
            pe.minSpeed = eObj["minSpeed"].asFloat(60.0f);
            pe.maxSpeed = eObj["maxSpeed"].asFloat(160.0f);
            pe.minLifetime = eObj["minLifetime"].asFloat(0.4f);
            pe.maxLifetime = eObj["maxLifetime"].asFloat(0.9f);
            pe.startSize = eObj["startSize"].asFloat(4.0f);
            pe.endSize = eObj["endSize"].asFloat(1.0f);
            pe.startColor = deserializeColor(eObj["startColor"], Color(255, 200, 50));
            pe.endColor = deserializeColor(eObj["endColor"], Color(255, 50, 20, 0));
            pe.gravity = deserializeVec2(eObj["gravity"], Vec2{0.0f, 150.0f});
            ps->addEmitter(pe);
        }
    }

    return true;
}

bool SceneSerializer::saveToFile(const World& world, const std::string& filepath, int indent, const ParticleSystem* ps) {
    JsonValue json = serializeWorld(world, ps);
    return json.saveToFile(filepath, indent);
}

bool SceneSerializer::loadFromFile(World& world, const std::string& filepath, std::string* errorMsg, ParticleSystem* ps) {
    std::string err;
    JsonValue json = JsonValue::loadFromFile(filepath, &err);
    if (json.isNull() || !json.isObject()) {
        if (errorMsg) *errorMsg = err.empty() ? "Invalid JSON file" : err;
        return false;
    }
    return deserializeWorld(world, json, errorMsg, ps);
}

bool SceneSerializer::applyJsonToWorld(World& world, const std::string& filepath, std::string* errorMsg) {
    std::string err;
    JsonValue json = JsonValue::loadFromFile(filepath, &err);
    if (json.isNull() || !json.isObject()) {
        if (errorMsg) *errorMsg = err.empty() ? "Invalid JSON file" : err;
        return false;
    }
    return mergeJsonWithWorld(world, json, errorMsg);
}

} // namespace Boxer
