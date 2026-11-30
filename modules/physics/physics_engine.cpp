#include "physics_engine.hpp"
#include "../scripting/script.hpp"

#include <algorithm>
#include <cmath>
#include <unordered_set>

namespace Boxer {

Body::~Body() {
    if (scriptInstance) {
        scriptInstance->onDestroy(this, nullptr);
    }
}

Body::Body(const Body& other)
    : id(other.id), type(other.type), x_pos(other.x_pos), y_pos(other.y_pos),
      x_rad(other.x_rad), y_rad(other.y_rad), shapeType(other.shapeType),
      color(other.color), outlineColor(other.outlineColor),
      outlineThickness(other.outlineThickness), rotation(other.rotation),
      scriptName(other.scriptName), scriptStarted(false) {
    if (!scriptName.empty()) {
        scriptInstance = ScriptRegistry::create(scriptName);
    }
}

Body& Body::operator=(const Body& other) {
    if (this != &other) {
        id = other.id;
        type = other.type;
        x_pos = other.x_pos;
        y_pos = other.y_pos;
        x_rad = other.x_rad;
        y_rad = other.y_rad;
        shapeType = other.shapeType;
        color = other.color;
        outlineColor = other.outlineColor;
        outlineThickness = other.outlineThickness;
        rotation = other.rotation;
        scriptName = other.scriptName;
        scriptStarted = false;
        if (!scriptName.empty()) {
            scriptInstance = ScriptRegistry::create(scriptName);
        } else {
            scriptInstance = nullptr;
        }
    }
    return *this;
}

Body::Body(Body&&) noexcept = default;
Body& Body::operator=(Body&&) noexcept = default;

void Body::attachScript(const std::string& name) {
    if (scriptName == name && scriptInstance) return;
    if (scriptInstance) {
        scriptInstance->onDestroy(this, nullptr);
        scriptInstance = nullptr;
    }
    scriptName = name;
    scriptStarted = false;
    if (!name.empty()) {
        scriptInstance = ScriptRegistry::create(name);
    }
}

void Body::detachScript() {
    if (scriptInstance) {
        scriptInstance->onDestroy(this, nullptr);
        scriptInstance = nullptr;
    }
    scriptName.clear();
    scriptStarted = false;
}

struct CollisionManifold {
    bool hasCollision = false;
    Vec2 normal = Vec2{0.0f, -1.0f};
    float penetration = 0.0f;
};

// Accurate shape-aware collision test between StaticBody and KinematicBody
static CollisionManifold testStaticCollision(const StaticBody& sb, const KinematicBody& kb) {
    CollisionManifold manifold;
    Vec2 kPos = kb.getPosition();
    float kRad = std::max(kb.x_rad, kb.y_rad);

    if (sb.shapeType == BodyShapeType::Rectangle || sb.shapeType == BodyShapeType::RoundedRectangle) {
        // Oriented / Axis-Aligned Box Collision
        float rotRad = sb.rotation * (3.14159265358979323846f / 180.0f);
        Vec2 localKPos = kPos - sb.getPosition();
        if (std::abs(sb.rotation) > 0.001f) {
            localKPos = localKPos.rotated(-rotRad);
        }

        // Closest point on AABB in local space
        float clampX = std::clamp(localKPos.x, -sb.x_rad, sb.x_rad);
        float clampY = std::clamp(localKPos.y, -sb.y_rad, sb.y_rad);
        Vec2 localClosest{clampX, clampY};

        Vec2 localDiff = localKPos - localClosest;
        float distSq = localDiff.lengthSquared();

        if (distSq > 0.00001f) {
            // Circle center is outside rectangle
            float dist = std::sqrt(distSq);
            if (dist < kRad) {
                manifold.hasCollision = true;
                manifold.penetration = kRad - dist;
                Vec2 localNormal = localDiff / dist;
                manifold.normal = (std::abs(sb.rotation) > 0.001f) ? localNormal.rotated(rotRad) : localNormal;
            }
        } else {
            // Circle center is inside rectangle: resolve along the closest face (minimum penetration)
            float dLeft   = localKPos.x - (-sb.x_rad);  // Distance to left face
            float dRight  = sb.x_rad - localKPos.x;     // Distance to right face
            float dTop    = localKPos.y - (-sb.y_rad);   // Distance to top face
            float dBottom = sb.y_rad - localKPos.y;     // Distance to bottom face

            float minD = dTop;
            Vec2 localNormal{0.0f, -1.0f};

            if (dBottom < minD) {
                minD = dBottom;
                localNormal = Vec2{0.0f, 1.0f};
            }
            if (dLeft < minD) {
                minD = dLeft;
                localNormal = Vec2{-1.0f, 0.0f};
            }
            if (dRight < minD) {
                minD = dRight;
                localNormal = Vec2{1.0f, 0.0f};
            }

            manifold.hasCollision = true;
            manifold.penetration = kRad + minD;
            manifold.normal = (std::abs(sb.rotation) > 0.001f) ? localNormal.rotated(rotRad) : localNormal;
        }
    } else {
        // Circle / Ellipse Collision
        Vec2 diff = kPos - sb.getPosition();
        float dist = diff.length();
        float minDist = kRad + std::max(sb.x_rad, sb.y_rad);

        if (dist < minDist) {
            manifold.hasCollision = true;
            manifold.penetration = minDist - dist;
            manifold.normal = (dist > 0.0001f) ? (diff / dist) : Vec2{0.0f, -1.0f};
        }
    }

    return manifold;
}

World::World() {
    subSteps = 4;
    m_collisionField.gridStep = 2;
}

World::World(const World& other) {
    *this = other;
}

World& World::operator=(const World& other) {
    if (this == &other) return *this;
    clear();
    gravity = other.gravity;
    drag = other.drag;
    gravitationalConstant = other.gravitationalConstant;
    bounds = other.bounds;
    boundsEnabled = other.boundsEnabled;
    boundsRestitution = other.boundsRestitution;
    floorFriction = other.floorFriction;
    subSteps = other.subSteps;
    timeScale = other.timeScale;
    onKinematicCollision = other.onKinematicCollision;
    m_renderObjects = other.m_renderObjects;

    for (const auto& sb : other.m_staticBodies) {
        auto copy = std::make_unique<StaticBody>(*sb);
        m_staticBodies.push_back(std::move(copy));
    }
    for (const auto& kb : other.m_kinematicBodies) {
        auto copy = std::make_unique<KinematicBody>(*kb);
        m_kinematicBodies.push_back(std::move(copy));
    }
    constraintIterations = other.constraintIterations;
    m_distanceJoints = other.m_distanceJoints;
    m_nextJointId = other.m_nextJointId;
    m_nextId = other.m_nextId;
    rebuildCollisionField();
    return *this;
}

StaticBody* World::addStaticBody(const StaticBody& body) {
    auto sb = std::make_unique<StaticBody>(body);
    sb->id = m_nextId++;
    sb->type = BodyType::Static;
    StaticBody* ptr = sb.get();
    if (m_stepping) {
        m_deferredStaticAdds.push_back(std::move(sb));
    } else {
        m_staticBodies.push_back(std::move(sb));
    }
    return ptr;
}

KinematicBody* World::addKinematicBody(const KinematicBody& body) {
    auto kb = std::make_unique<KinematicBody>(body);
    kb->id = m_nextId++;
    kb->type = BodyType::Kinematic;
    KinematicBody* ptr = kb.get();
    if (m_stepping) {
        m_deferredKinematicAdds.push_back(std::move(kb));
    } else {
        m_kinematicBodies.push_back(std::move(kb));
    }
    return ptr;
}

KinematicBody* World::addKinematicBody(const KinematicBody& body, const Color& trailColor) {
    KinematicBody* ptr = addKinematicBody(body);
    if (ptr) {
        if (ptr->trailLifetime <= 0.0f) {
            ptr->trailLifetime = 10.0f;
        }
        addBodyTrail(ptr->id, trailColor);
    }
    return ptr;
}

KinematicBody* World::addKinematicBody(const KinematicBody& body, const BodyAttachments& attachments) {
    KinematicBody* ptr = addKinematicBody(body);
    if (ptr) {
        if (attachments.hasTrail) {
            if (ptr->trailLifetime <= 0.0f) {
                ptr->trailLifetime = 10.0f;
            }
            addBodyTrail(ptr->id, attachments.trailColor);
        }
        if (attachments.hasGlow) {
            addRenderGlow(ptr->id, attachments.glowInner, attachments.glowOuter, attachments.glowColor, attachments.glowPulse);
        }
        for (const auto& ring : attachments.rings) {
            addBodyRing(ptr->id, ring.innerRadius, ring.outerRadius, ring.color);
        }
    }
    return ptr;
}

Body* World::findBody(uint32_t id) const {
    if (id == 0) return nullptr;
    for (const auto& kb : m_kinematicBodies) {
        if (kb->id == id) return kb.get();
    }
    for (const auto& sb : m_staticBodies) {
        if (sb->id == id) return sb.get();
    }
    return nullptr;
}

KinematicBody* World::findKinematicBody(uint32_t id) const {
    if (id == 0) return nullptr;
    for (const auto& kb : m_kinematicBodies) {
        if (kb->id == id) return kb.get();
    }
    return nullptr;
}

StaticBody* World::findStaticBody(uint32_t id) const {
    if (id == 0) return nullptr;
    for (const auto& sb : m_staticBodies) {
        if (sb->id == id) return sb.get();
    }
    return nullptr;
}

DistanceJoint* World::findDistanceJoint(uint32_t id) {
    if (id == 0) return nullptr;
    for (auto& j : m_distanceJoints) {
        if (j.id == id) return &j;
    }
    return nullptr;
}

const DistanceJoint* World::findDistanceJoint(uint32_t id) const {
    if (id == 0) return nullptr;
    for (const auto& j : m_distanceJoints) {
        if (j.id == id) return &j;
    }
    return nullptr;
}

Vec2 World::getJointAnchorAWorld(const DistanceJoint& joint) const {
    if (joint.bodyAId == 0) {
        return joint.localAnchorA;
    }
    const Body* b = findBody(joint.bodyAId);
    if (!b) return joint.localAnchorA;
    if (std::abs(b->rotation) > 0.001f) {
        float rotRad = b->rotation * (3.14159265358979323846f / 180.0f);
        return b->getPosition() + joint.localAnchorA.rotated(rotRad);
    }
    return b->getPosition() + joint.localAnchorA;
}

Vec2 World::getJointAnchorBWorld(const DistanceJoint& joint) const {
    if (joint.bodyBId == 0) {
        return joint.localAnchorB;
    }
    const Body* b = findBody(joint.bodyBId);
    if (!b) return joint.localAnchorB;
    if (std::abs(b->rotation) > 0.001f) {
        float rotRad = b->rotation * (3.14159265358979323846f / 180.0f);
        return b->getPosition() + joint.localAnchorB.rotated(rotRad);
    }
    return b->getPosition() + joint.localAnchorB;
}

DistanceJoint* World::addDistanceJoint(const DistanceJoint& joint) {
    DistanceJoint j = joint;
    j.id = m_nextJointId++;
    if (j.length <= 0.0f) {
        Vec2 pA = getJointAnchorAWorld(j);
        Vec2 pB = getJointAnchorBWorld(j);
        j.length = (pB - pA).length();
    }
    if (m_stepping) {
        m_deferredJointAdds.push_back(j);
        return nullptr;
    } else {
        m_distanceJoints.push_back(j);
        return &m_distanceJoints.back();
    }
}

DistanceJoint* World::addDistanceJoint(uint32_t bodyAId, uint32_t bodyBId, float length) {
    DistanceJoint j;
    j.bodyAId = bodyAId;
    j.bodyBId = bodyBId;
    j.length = length;
    return addDistanceJoint(j);
}

DistanceJoint* World::addDistanceJoint(const Vec2& worldAnchor, uint32_t bodyBId, float length) {
    DistanceJoint j;
    j.bodyAId = 0;
    j.localAnchorA = worldAnchor;
    j.bodyBId = bodyBId;
    j.length = length;
    return addDistanceJoint(j);
}

void World::removeDistanceJoint(uint32_t id) {
    if (m_stepping) {
        m_deferredJointRemovals.push_back(id);
        return;
    }
    m_distanceJoints.erase(
        std::remove_if(m_distanceJoints.begin(), m_distanceJoints.end(),
                       [id](const DistanceJoint& j) { return j.id == id; }),
        m_distanceJoints.end());
}

void World::clearDistanceJoints() {
    m_distanceJoints.clear();
    m_deferredJointRemovals.clear();
    m_deferredJointAdds.clear();
}

void World::addRenderObject(const RenderObject& object) {
    m_renderObjects.push_back(object);
}

void World::addRenderLine(const Vec2& p1, const Vec2& p2, const Color& color, float lifetime) {
    RenderObject obj;
    obj.type = RenderObjectType::Line;
    obj.p1 = p1;
    obj.p2 = p2;
    obj.color = color;
    obj.lifetime = lifetime;
    obj.maxLifetime = lifetime;
    m_renderObjects.push_back(obj);
}

void World::addRenderCircle(const Vec2& center, float radius, const Color& color, bool filled, float lifetime) {
    RenderObject obj;
    obj.type = filled ? RenderObjectType::FilledCircle : RenderObjectType::Circle;
    obj.position = center;
    obj.radius = radius;
    obj.color = color;
    obj.lifetime = lifetime;
    obj.maxLifetime = lifetime;
    m_renderObjects.push_back(obj);
}

void World::addRenderRect(const Rect& rect, const Color& color, bool filled, float lifetime) {
    RenderObject obj;
    obj.type = filled ? RenderObjectType::FilledRect : RenderObjectType::Rect;
    obj.position = Vec2{rect.x, rect.y};
    obj.size = Vec2{rect.w, rect.h};
    obj.color = color;
    obj.lifetime = lifetime;
    obj.maxLifetime = lifetime;
    m_renderObjects.push_back(obj);
}

void World::addRenderRing(const Vec2& center, float innerRadius, float outerRadius, const Color& color, float lifetime) {
    RenderObject obj;
    obj.type = RenderObjectType::Ring;
    obj.position = center;
    obj.innerRadius = innerRadius;
    obj.outerRadius = outerRadius;
    obj.color = color;
    obj.lifetime = lifetime;
    obj.maxLifetime = lifetime;
    m_renderObjects.push_back(obj);
}

void World::addRenderGlow(uint32_t targetBodyId, float innerRadius, float outerRadius, const Color& color, float pulseSpeed) {
    RenderObject obj;
    obj.type = RenderObjectType::Glow;
    obj.targetBodyId = targetBodyId;
    obj.innerRadius = innerRadius;
    obj.outerRadius = outerRadius;
    obj.color = color;
    obj.pulseSpeed = pulseSpeed;
    m_renderObjects.push_back(obj);
}

void World::addBodyRing(uint32_t targetBodyId, float innerRadius, float outerRadius, const Color& color) {
    RenderObject obj;
    obj.type = RenderObjectType::Ring;
    obj.targetBodyId = targetBodyId;
    obj.innerRadius = innerRadius;
    obj.outerRadius = outerRadius;
    obj.color = color;
    m_renderObjects.push_back(obj);
}

void World::addBodyTrail(uint32_t targetBodyId, const Color& color) {
    RenderObject obj;
    obj.type = RenderObjectType::Trail;
    obj.targetBodyId = targetBodyId;
    obj.color = color;
    m_renderObjects.push_back(obj);

    KinematicBody* kb = findKinematicBody(targetBodyId);
    if (kb && kb->trailLifetime <= 0.0f) {
        kb->trailLifetime = 10.0f;
    }
}

void World::addShockwave(const Vec2& center, float maxRadius, const Color& color, float lifetime, float thickness) {
    RenderObject obj;
    obj.type = RenderObjectType::Ring;
    obj.position = center;
    obj.innerRadius = 0.0f;
    obj.outerRadius = 2.0f;
    obj.maxRadius = maxRadius;
    obj.thickness = thickness;
    obj.color = color;
    obj.lifetime = lifetime;
    obj.maxLifetime = lifetime;
    obj.expanding = true;
    obj.fadeAlpha = true;
    m_renderObjects.push_back(obj);
}

void World::addRenderText(const std::string& text, const Vec2& pos, const Color& color, float scale, float lifetime) {
    RenderObject obj;
    obj.type = RenderObjectType::Text;
    obj.position = pos;
    obj.text = text;
    obj.color = color;
    obj.textScale = scale;
    obj.lifetime = lifetime;
    obj.maxLifetime = lifetime;
    m_renderObjects.push_back(obj);
}

void World::removeBody(uint32_t id) {
    if (m_stepping) {
        m_deferredKinematicAdds.erase(
            std::remove_if(m_deferredKinematicAdds.begin(), m_deferredKinematicAdds.end(),
                           [id](const std::unique_ptr<KinematicBody>& b) { return b->id == id; }),
            m_deferredKinematicAdds.end());
        m_deferredStaticAdds.erase(
            std::remove_if(m_deferredStaticAdds.begin(), m_deferredStaticAdds.end(),
                           [id](const std::unique_ptr<StaticBody>& b) { return b->id == id; }),
            m_deferredStaticAdds.end());
        m_deferredJointAdds.erase(
            std::remove_if(m_deferredJointAdds.begin(), m_deferredJointAdds.end(),
                           [id](const DistanceJoint& j) { return j.bodyAId == id || j.bodyBId == id; }),
            m_deferredJointAdds.end());
        m_deferredRemovals.push_back(id);
        return;
    }

    m_staticBodies.erase(
        std::remove_if(m_staticBodies.begin(), m_staticBodies.end(),
                       [id](const std::unique_ptr<StaticBody>& b) { return b->id == id; }),
        m_staticBodies.end());

    m_kinematicBodies.erase(
        std::remove_if(m_kinematicBodies.begin(), m_kinematicBodies.end(),
                       [id](const std::unique_ptr<KinematicBody>& b) { return b->id == id; }),
        m_kinematicBodies.end());

    m_renderObjects.erase(
        std::remove_if(m_renderObjects.begin(), m_renderObjects.end(),
                       [id](const RenderObject& o) { return o.targetBodyId == id; }),
        m_renderObjects.end());

    m_distanceJoints.erase(
        std::remove_if(m_distanceJoints.begin(), m_distanceJoints.end(),
                       [id](const DistanceJoint& j) { return j.bodyAId == id || j.bodyBId == id; }),
        m_distanceJoints.end());
}

void World::clear() {
    m_staticBodies.clear();
    m_kinematicBodies.clear();
    m_distanceJoints.clear();
    m_renderObjects.clear();
    m_collisionField.clear();
    m_deferredRemovals.clear();
    m_deferredKinematicAdds.clear();
    m_deferredStaticAdds.clear();
    m_deferredJointRemovals.clear();
    m_deferredJointAdds.clear();
    m_nextId = 1;
    m_nextJointId = 1;
    m_stepping = false;
}

void World::clearRenderObjects() {
    m_renderObjects.clear();
}

void World::rebuildCollisionField() {
    m_collisionField.clear();
    const int step = std::max(1, m_collisionField.gridStep);

    // 1. Populate Static Bodies in Collision Field
    for (const auto& sb : m_staticBodies) {
        float rotRad = sb->rotation * (3.14159265358979323846f / 180.0f);
        float cosA = std::abs(std::cos(rotRad));
        float sinA = std::abs(std::sin(rotRad));
        float boundX = sb->x_rad * cosA + sb->y_rad * sinA;
        float boundY = sb->x_rad * sinA + sb->y_rad * cosA;

        const int minX = static_cast<int>(std::floor(sb->x_pos - boundX));
        const int maxX = static_cast<int>(std::ceil(sb->x_pos + boundX));
        const int minY = static_cast<int>(std::floor(sb->y_pos - boundY));
        const int maxY = static_cast<int>(std::ceil(sb->y_pos + boundY));

        for (int x = minX; x <= maxX; x += step) {
            for (int y = minY; y <= maxY; y += step) {
                if (sb->containsPoint(static_cast<float>(x), static_cast<float>(y))) {
                    m_collisionField.setBodyAt(x, y, sb.get());
                }
            }
        }
    }

    // 2. Populate Colliding Kinematic Bodies in Collision Field
    for (const auto& kb : m_kinematicBodies) {
        if (!kb->colliding) continue;

        float rotRad = kb->rotation * (3.14159265358979323846f / 180.0f);
        float cosA = std::abs(std::cos(rotRad));
        float sinA = std::abs(std::sin(rotRad));
        float boundX = kb->x_rad * cosA + kb->y_rad * sinA;
        float boundY = kb->x_rad * sinA + kb->y_rad * cosA;

        const int minX = static_cast<int>(std::floor(kb->x_pos - boundX));
        const int maxX = static_cast<int>(std::ceil(kb->x_pos + boundX));
        const int minY = static_cast<int>(std::floor(kb->y_pos - boundY));
        const int maxY = static_cast<int>(std::ceil(kb->y_pos + boundY));

        for (int x = minX; x <= maxX; x += step) {
            for (int y = minY; y <= maxY; y += step) {
                if (kb->containsPoint(static_cast<float>(x), static_cast<float>(y))) {
                    m_collisionField.setBodyAt(x, y, kb.get());
                }
            }
        }
    }
}

void World::integrateForcesAndVelocity(float dt) {
    const size_t numKinematic = m_kinematicBodies.size();

    // 1. Apply World Gravity, Drag, and Force Accumulators
    for (size_t i = 0; i < numKinematic; ++i) {
        auto& kb = m_kinematicBodies[i];
        if (kb->isFixed) {
            continue;
        }
        if (kb->mass <= 0.0001f) continue;

        Vec2 totalForce = gravity * kb->mass + kb->forceAccumulator;
        Vec2 accel = totalForce / kb->mass;
        kb->x_vel += accel.x * dt;
        kb->y_vel += accel.y * dt;

        // Unconditionally stable drag damping
        if (drag > 0.0f && kb->density > 0.0f) {
            float dragFactor = std::clamp(1.0f - (drag * kb->density * dt), 0.0f, 1.0f);
            kb->x_vel *= dragFactor;
            kb->y_vel *= dragFactor;
        }
    }

    // 2. Mutual Gravity between Kinematic Bodies
    for (size_t i = 0; i < numKinematic; ++i) {
        auto& bodyA = m_kinematicBodies[i];

        for (size_t j = i + 1; j < numKinematic; ++j) {
            auto& bodyB = m_kinematicBodies[j];

            if (bodyA->gravity <= 0.0f && bodyB->gravity <= 0.0f) {
                continue;
            }

            Vec2 diff = bodyB->getPosition() - bodyA->getPosition();
            float distSq = diff.lengthSquared();
            float actualDist = std::sqrt(distSq);
            if (actualDist < 0.001f) {
                continue;
            }
            Vec2 normal = diff / actualDist;

            // Small softening threshold to avoid division by zero at point centers while preserving accurate 1/r^2 gravity
            const float softeningSq = 4.0f;
            float effectiveDistSq = std::max(distSq, softeningSq);

            if (bodyA->gravity > 0.0f && bodyB->mass > 0.0001f && !bodyB->isFixed) {
                float forceA = (gravitationalConstant * bodyA->gravity * bodyB->mass) / effectiveDistSq;
                Vec2 forceOnB = -normal * forceA;
                Vec2 accelB = forceOnB / bodyB->mass;
                bodyB->x_vel += accelB.x * dt;
                bodyB->y_vel += accelB.y * dt;
            }

            if (bodyB->gravity > 0.0f && bodyA->mass > 0.0001f && !bodyA->isFixed) {
                float forceB = (gravitationalConstant * bodyB->gravity * bodyA->mass) / effectiveDistSq;
                Vec2 forceOnA = normal * forceB;
                Vec2 accelA = forceOnA / bodyA->mass;
                bodyA->x_vel += accelA.x * dt;
                bodyA->y_vel += accelA.y * dt;
            }
        }
    }
}

void World::resolveCollisions(float dt) {
    (void)dt;

    // Helper: check if a body ID has been deferred for removal
    auto isDeferred = [this](uint32_t bodyId) -> bool {
        for (uint32_t rid : m_deferredRemovals) {
            if (rid == bodyId) return true;
        }
        return false;
    };

    // 1. Static Body Collisions
    for (auto& kb : m_kinematicBodies) {
        if (!kb->colliding || isDeferred(kb->id)) continue;

        for (const auto& sb : m_staticBodies) {
            CollisionManifold manifold = testStaticCollision(*sb, *kb);

            if (manifold.hasCollision && manifold.penetration > 0.0f) {
                if (!kb->isFixed) {
                    kb->setPosition(kb->getPosition() + manifold.normal * manifold.penetration);

                    Vec2 vel = kb->getVelocity();
                    float vDotN = vel.dot(manifold.normal);
                    Vec2 normalVel = manifold.normal * vDotN;
                    Vec2 tangentVel = vel - normalVel;

                    if (vDotN < 0.0f) {
                        float reboundSpeed = -vDotN * kb->rigidity;
                        if (reboundSpeed < 20.0f) {
                            normalVel = Vec2{0.0f, 0.0f};
                        } else {
                            normalVel = -manifold.normal * (vDotN * kb->rigidity);
                        }
                    }

                    float frictionFactor = std::clamp(1.0f - sb->friction, 0.0f, 1.0f);
                    tangentVel *= frictionFactor;

                    if (tangentVel.lengthSquared() < 0.25f) {
                        tangentVel = Vec2{0.0f, 0.0f};
                    }

                    if (kb->x_rad > 0.0f) {
                        float rollSign = (manifold.normal.x * tangentVel.y - manifold.normal.y * tangentVel.x >= 0.0f) ? 1.0f : -1.0f;
                        kb->rotSpeed = rollSign * (tangentVel.length() / kb->x_rad) * (180.0f / 3.14159265f);
                    }

                    kb->setVelocity(normalVel + tangentVel);

                    // Script callbacks
                    if (sb->scriptInstance) sb->scriptInstance->onCollision(sb.get(), kb.get(), manifold.normal, manifold.penetration);
                    if (kb->scriptInstance) kb->scriptInstance->onCollision(kb.get(), sb.get(), -manifold.normal, manifold.penetration);
                }
            }
        }
    }

    // 2. Kinematic-Kinematic Collisions (Direct broadphase + exact narrowphase)
    const size_t numKinematic = m_kinematicBodies.size();
    for (size_t i = 0; i < numKinematic; ++i) {
        auto* kbA = m_kinematicBodies[i].get();
        if (!kbA->colliding || isDeferred(kbA->id)) continue;

        float maxRadA = std::max(kbA->x_rad, kbA->y_rad);

        for (size_t j = i + 1; j < numKinematic; ++j) {
            auto* kbB = m_kinematicBodies[j].get();
            if (!kbB->colliding || isDeferred(kbB->id)) continue;

            float maxRadB = std::max(kbB->x_rad, kbB->y_rad);
            float minDist = maxRadA + maxRadB;

            // Broadphase AABB rejection
            if (std::abs(kbA->x_pos - kbB->x_pos) > minDist ||
                std::abs(kbA->y_pos - kbB->y_pos) > minDist) {
                continue;
            }

            // Narrowphase distance check
            Vec2 diff = kbA->getPosition() - kbB->getPosition();
            float distSq = diff.lengthSquared();
            if (distSq >= minDist * minDist) continue;

            float dist = std::sqrt(distSq);
            Vec2 normal = (dist > 0.0001f) ? (diff / dist) : Vec2{0.0f, -1.0f};
            float penetration = minDist - dist;

            // Custom Collision Hook (e.g. Ingestion, Shatter)
            if (onKinematicCollision) {
                CollisionPair pair;
                pair.bodyA = kbA;
                pair.bodyB = kbB;
                pair.contactPoint = (kbA->getPosition() + kbB->getPosition()) * 0.5f;
                pair.normal = normal;
                pair.penetration = penetration;
                if (onKinematicCollision(pair)) {
                    if (isDeferred(kbA->id)) break;
                    continue;
                }
            }

            // Standard Elastic/Inelastic Collision Resolution
            float m1 = kbA->mass;
            float m2 = kbB->mass;
            float invM1 = kbA->isFixed ? 0.0f : (1.0f / m1);
            float invM2 = kbB->isFixed ? 0.0f : (1.0f / m2);
            float totalInvMass = invM1 + invM2;

            if (totalInvMass > 0.00001f) {
                float moveRatio1 = invM1 / totalInvMass;
                float moveRatio2 = invM2 / totalInvMass;

                if (!kbA->isFixed) {
                    kbA->setPosition(kbA->getPosition() + normal * (penetration * moveRatio1 + 0.05f));
                }
                if (!kbB->isFixed) {
                    kbB->setPosition(kbB->getPosition() - normal * (penetration * moveRatio2 + 0.05f));
                }

                Vec2 relVel = kbA->getVelocity() - kbB->getVelocity();
                float vDotN = relVel.dot(normal);

                if (vDotN < 0.0f) {
                    float restitution = (kbA->rigidity + kbB->rigidity) * 0.5f;
                    float impulseMag = (-(1.0f + restitution) * vDotN) / totalInvMass;

                    Vec2 impulse = normal * impulseMag;
                    if (!kbA->isFixed) kbA->applyImpulse(impulse);
                    if (!kbB->isFixed) kbB->applyImpulse(-impulse);

                    // Script callbacks
                    if (kbA->scriptInstance) kbA->scriptInstance->onCollision(kbA, kbB, normal, penetration);
                    if (kbB->scriptInstance) kbB->scriptInstance->onCollision(kbB, kbA, -normal, penetration);
                }
            }
        }
    }
}

void World::integratePositions(float dt) {
    for (auto& kb : m_kinematicBodies) {
        if (kb->isFixed) continue;

        kb->x_pos += kb->x_vel * dt;
        kb->y_pos += kb->y_vel * dt;
        kb->rotation += kb->rotSpeed * dt;

        // World Boundary Constraints
        if (boundsEnabled) {
            float minX = bounds.x + kb->x_rad;
            float maxX = std::max(minX, bounds.x + bounds.w - kb->x_rad);
            float minY = bounds.y + kb->y_rad;
            float maxY = std::max(minY, bounds.y + bounds.h - kb->y_rad);

            if (kb->x_pos < minX) {
                kb->x_pos = minX;
                kb->x_vel = std::abs(kb->x_vel) * kb->rigidity * boundsRestitution;
                kb->y_vel *= std::clamp(1.0f - floorFriction * 0.5f, 0.0f, 1.0f);
            } else if (kb->x_pos > maxX) {
                kb->x_pos = maxX;
                kb->x_vel = -std::abs(kb->x_vel) * kb->rigidity * boundsRestitution;
                kb->y_vel *= std::clamp(1.0f - floorFriction * 0.5f, 0.0f, 1.0f);
            }

            if (kb->y_pos < minY) {
                kb->y_pos = minY;
                kb->y_vel = std::abs(kb->y_vel) * kb->rigidity * boundsRestitution;
                kb->x_vel *= std::clamp(1.0f - floorFriction * 0.5f, 0.0f, 1.0f);
            } else if (kb->y_pos >= maxY) {
                kb->y_pos = maxY;
                if (kb->y_vel > 0.0f) {
                    kb->y_vel = -std::abs(kb->y_vel) * kb->rigidity * boundsRestitution;
                }
                float floorFrictionFactor = std::clamp(1.0f - floorFriction, 0.0f, 1.0f);
                kb->x_vel *= floorFrictionFactor;

                if (std::abs(kb->x_vel) < 0.5f && std::abs(kb->y_vel) < 3.0f) {
                    kb->x_vel = 0.0f;
                }

                if (kb->x_rad > 0.0f) {
                    kb->rotSpeed = (kb->x_vel / kb->x_rad) * (180.0f / 3.14159265f);
                }
            }
        }
    }
}

void World::updateRenderObjects(float dt) {
    for (auto& obj : m_renderObjects) {
        if (obj.lifetime > 0.0f) {
            obj.lifetime -= dt;

            if (obj.expanding && obj.maxLifetime > 0.0f) {
                float progress = std::clamp(1.0f - (obj.lifetime / obj.maxLifetime), 0.0f, 1.0f);
                obj.outerRadius = obj.maxRadius * progress;
                obj.innerRadius = std::max(0.0f, obj.outerRadius - obj.thickness);
            }
        }
    }

    m_renderObjects.erase(
        std::remove_if(m_renderObjects.begin(), m_renderObjects.end(),
                       [](const RenderObject& o) { return o.maxLifetime > 0.0f && o.lifetime <= 0.0f; }),
        m_renderObjects.end());
}

void World::solveDistanceConstraints(float dt) {
    if (m_distanceJoints.empty() || dt <= 0.0f) return;

    auto getInverseMass = [](const Body* b) -> float {
        if (!b) return 0.0f; // Fixed world anchor
        if (b->type == BodyType::Static) return 0.0f;
        const auto* kb = static_cast<const KinematicBody*>(b);
        if (kb->isFixed || kb->mass <= 0.0001f) return 0.0f;
        return 1.0f / kb->mass;
    };

    for (const auto& joint : m_distanceJoints) {
        Body* bA = (joint.bodyAId == 0) ? nullptr : findBody(joint.bodyAId);
        Body* bB = (joint.bodyBId == 0) ? nullptr : findBody(joint.bodyBId);

        if (joint.bodyBId != 0 && !bB) continue;
        if (joint.bodyAId != 0 && !bA) continue;

        Vec2 pA = getJointAnchorAWorld(joint);
        Vec2 pB = getJointAnchorBWorld(joint);

        Vec2 delta = pB - pA;
        float dist = delta.length();
        if (dist < 1e-5f) continue;

        Vec2 n = delta / dist;
        float targetLen = joint.length > 0.0f ? joint.length : dist;
        float error = dist - targetLen;

        float wA = getInverseMass(bA);
        float wB = getInverseMass(bB);
        float wSum = wA + wB;
        if (wSum < 1e-7f) continue; // Both anchors fixed

        // 1. Position Projection (XPBD / PBD constraint correction)
        float alpha = joint.compliance / (dt * dt);
        float lambda = (error * std::clamp(joint.stiffness, 0.0f, 1.0f)) / (wSum + alpha);
        Vec2 posCorrection = n * lambda;

        if (wA > 0.0f && bA) {
            bA->setPosition(bA->getPosition() + posCorrection * wA);
        }
        if (wB > 0.0f && bB) {
            bB->setPosition(bB->getPosition() - posCorrection * wB);
        }

        // 2. Velocity Projection along constraint normal (inextensibility & damping)
        Vec2 vA = (bA && bA->type == BodyType::Kinematic) ? static_cast<KinematicBody*>(bA)->getVelocity() : Vec2{0.0f, 0.0f};
        Vec2 vB = (bB && bB->type == BodyType::Kinematic) ? static_cast<KinematicBody*>(bB)->getVelocity() : Vec2{0.0f, 0.0f};
        float relVel = (vB - vA).dot(n);

        float velCorrection = relVel * std::clamp(joint.stiffness, 0.0f, 1.0f);
        if (joint.damping > 0.0f) {
            velCorrection += relVel * std::clamp(joint.damping * dt, 0.0f, 1.0f);
        }
        float velImpulse = velCorrection / wSum;

        if (wA > 0.0f && bA && bA->type == BodyType::Kinematic) {
            static_cast<KinematicBody*>(bA)->applyImpulse(n * velImpulse);
        }
        if (wB > 0.0f && bB && bB->type == BodyType::Kinematic) {
            static_cast<KinematicBody*>(bB)->applyImpulse(-n * velImpulse);
        }
    }
}

void World::updateScripts(float dt) {
    auto updateBodyScript = [this, dt](Body* b) {
        if (!b) return;
        if (!b->scriptName.empty() && !b->scriptInstance) {
            b->scriptInstance = ScriptRegistry::create(b->scriptName);
        }
        if (b->scriptInstance) {
            if (!b->scriptStarted) {
                b->scriptInstance->onStart(b, this);
                b->scriptStarted = true;
            }
            b->scriptInstance->onUpdate(b, this, dt);
        }
    };

    for (auto& sb : m_staticBodies) {
        updateBodyScript(sb.get());
    }
    for (auto& kb : m_kinematicBodies) {
        updateBodyScript(kb.get());
    }
}

void World::step(float deltaTime) {
    if (deltaTime <= 0.0f) return;

    updateScripts(deltaTime * timeScale);

    m_stepping = true;

    int steps = std::max(1, subSteps);
    float subDt = (deltaTime * timeScale) / static_cast<float>(steps);

    for (int s = 0; s < steps; ++s) {
        integrateForcesAndVelocity(subDt);
        integratePositions(subDt);
        for (int it = 0; it < constraintIterations; ++it) {
            solveDistanceConstraints(subDt);
        }
        rebuildCollisionField();
        resolveCollisions(subDt);
        for (int it = 0; it < constraintIterations; ++it) {
            solveDistanceConstraints(subDt);
        }

        // Apply deferred body mutations after collision resolution each substep
        processDeferredMutations();
    }

    // Clear force accumulators after all substeps so externally applied
    // forces (e.g. thrust) persist across the full integration window
    for (auto& kb : m_kinematicBodies) {
        kb->forceAccumulator = Vec2{0.0f, 0.0f};
    }

    m_stepping = false;

    // Update Motion Trail Position Histories
    for (auto& kb : m_kinematicBodies) {
        if (kb->trailLifetime > 0.0f) {
            Vec2 currentPos = kb->getPosition();
            if (kb->trailHistory.empty() || kb->trailHistory.back().position.distanceSquaredTo(currentPos) >= (kb->trailMinDistance * kb->trailMinDistance)) {
                TrailPoint pt;
                pt.position = currentPos;
                pt.currentLifetime = kb->trailLifetime;
                pt.maxLifetime = kb->trailLifetime;
                kb->trailHistory.push_back(pt);
            }

            for (auto& pt : kb->trailHistory) {
                pt.currentLifetime -= deltaTime * timeScale;
            }

            while (!kb->trailHistory.empty() && kb->trailHistory.front().currentLifetime <= 0.0f) {
                kb->trailHistory.pop_front();
            }
        } else if (!kb->trailHistory.empty()) {
            kb->trailHistory.clear();
        }
    }

    updateRenderObjects(deltaTime * timeScale);
}

void World::processDeferredMutations() {
    // Temporarily disable stepping so removal runs immediately
    m_stepping = false;

    // Process removals first
    for (uint32_t id : m_deferredRemovals) {
        removeBody(id);
    }
    m_deferredRemovals.clear();

    for (uint32_t jid : m_deferredJointRemovals) {
        removeDistanceJoint(jid);
    }
    m_deferredJointRemovals.clear();

    // Move deferred additions into main vectors
    for (auto& sb : m_deferredStaticAdds) {
        m_staticBodies.push_back(std::move(sb));
    }
    m_deferredStaticAdds.clear();

    for (auto& kb : m_deferredKinematicAdds) {
        m_kinematicBodies.push_back(std::move(kb));
    }
    m_deferredKinematicAdds.clear();

    for (const auto& j : m_deferredJointAdds) {
        m_distanceJoints.push_back(j);
    }
    m_deferredJointAdds.clear();

    // Re-enable stepping flag for remaining substeps
    m_stepping = true;
}

} // namespace Boxer
