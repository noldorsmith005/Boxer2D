#pragma once

#include "../math/vec2.hpp"
#include "../math/rect.hpp"
#include "../math/color.hpp"
#include "../scripting/script.hpp"

#include <vector>
#include <deque>
#include <memory>
#include <unordered_map>
#include <string>
#include <cstdint>
#include <cmath>
#include <functional>

namespace Boxer {

/**
 * @brief Single historical point along a kinematic body's path.
 */
struct TrailPoint {
    Vec2 position = Vec2{0.0f, 0.0f};
    float currentLifetime = 0.0f;
    float maxLifetime = 0.0f;
};

/**
 * @brief Identifies whether a physics body is Static or Kinematic.
 */
enum class BodyType {
    Static,
    Kinematic
};

/**
 * @brief Visual shape representation for physics bodies.
 */
enum class BodyShapeType {
    Circle = 0,
    Rectangle = 1,
    RoundedRectangle = 2,
    Triangle = 3,
    Star = 4,
    Capsule = 5
};

/**
 * @brief Base physical body in the 2D world.
 */
struct Body {
    uint32_t id = 0;
    BodyType type = BodyType::Static;

    // Center position
    float x_pos = 0.0f;
    float y_pos = 0.0f;

    // Area radius (half-dimensions for elliptical / rectangular bounds)
    float x_rad = 16.0f;
    float y_rad = 16.0f;

    // Visual attributes
    BodyShapeType shapeType = BodyShapeType::Circle;
    Color color = Color::White();
    Color outlineColor = Color::Transparent();
    float outlineThickness = 0.0f;
    float rotation = 0.0f;      // in degrees

    // Script attachment
    std::string scriptName;
    std::unique_ptr<class Script> scriptInstance;
    bool scriptStarted = false;

    Body() = default;
    virtual ~Body();

    Body(const Body& other);
    Body& operator=(const Body& other);
    Body(Body&&) noexcept;
    Body& operator=(Body&&) noexcept;

    void attachScript(const std::string& name);
    void detachScript();

    // Convenient Vec2 accessors
    [[nodiscard]] Vec2 getPosition() const { return Vec2{x_pos, y_pos}; }
    void setPosition(const Vec2& pos) { x_pos = pos.x; y_pos = pos.y; }
    void setPosition(float x, float y) { x_pos = x; y_pos = y; }

    [[nodiscard]] Vec2 getRadius() const { return Vec2{x_rad, y_rad}; }
    void setRadius(float rx, float ry) { x_rad = rx; y_rad = ry; }
    void setRadius(float r) { x_rad = r; y_rad = r; }

    [[nodiscard]] Rect getBoundingBox() const {
        return Rect{x_pos - x_rad, y_pos - y_rad, x_rad * 2.0f, y_rad * 2.0f};
    }

    [[nodiscard]] bool containsPoint(float px, float py) const {
        if (shapeType == BodyShapeType::Rectangle || shapeType == BodyShapeType::RoundedRectangle) {
            float dx = px - x_pos;
            float dy = py - y_pos;
            if (std::abs(rotation) > 0.001f) {
                float rotRad = rotation * (3.14159265358979323846f / 180.0f);
                float cosA = std::cos(-rotRad);
                float sinA = std::sin(-rotRad);
                float ldx = dx * cosA - dy * sinA;
                float ldy = dx * sinA + dy * cosA;
                return (ldx >= -x_rad && ldx <= x_rad && ldy >= -y_rad && ldy <= y_rad);
            }
            return (px >= x_pos - x_rad && px <= x_pos + x_rad &&
                    py >= y_pos - y_rad && py <= y_pos + y_rad);
        }
        // Default elliptical/circular test
        float dx = (px - x_pos) / (x_rad > 0.0001f ? x_rad : 1.0f);
        float dy = (py - y_pos) / (y_rad > 0.0001f ? y_rad : 1.0f);
        return (dx * dx + dy * dy) <= 1.0f;
    }
};

/**
 * @brief Stationary shape unaffected by forces.
 */
struct StaticBody : public Body {
    float friction = 0.25f; // Friction level affecting bodies moving on it

    StaticBody() {
        type = BodyType::Static;
    }

    StaticBody(float x, float y, float rx, float ry) {
        type = BodyType::Static;
        x_pos = x;
        y_pos = y;
        x_rad = rx;
        y_rad = ry;
    }

    StaticBody(float x, float y, float rx, float ry, float frictionLevel) {
        type = BodyType::Static;
        x_pos = x;
        y_pos = y;
        x_rad = rx;
        y_rad = ry;
        friction = frictionLevel;
    }

    StaticBody(float x, float y, float radius)
        : StaticBody(x, y, radius, radius) {}

    // Builder-pattern setters for chained construction
    StaticBody& withColor(const Color& c, const Color& outline = Color::Transparent(), float thick = 0.0f) {
        color = c; outlineColor = outline; outlineThickness = thick; return *this;
    }
    StaticBody& withFriction(float f) { friction = f; return *this; }
    StaticBody& withShape(BodyShapeType s) { shapeType = s; return *this; }
    StaticBody& withRotation(float degrees) { rotation = degrees; return *this; }
};

/**
 * @brief Kinematic physical body.
 */
struct KinematicBody : public Body {
    float gravity = 0.0f;    // Gravitational pull exerted on other kinematic bodies
    float x_vel = 0.0f;      // Velocity X
    float y_vel = 0.0f;      // Velocity Y
    float density = 1.0f;    // Drag susceptibility multiplier
    float mass = 1.0f;       // Mass for force / impulse calculations
    bool colliding = true;   // Whether it collides or phases through objects
    float rigidity = 0.8f;   // Restitution / rebound factor [0.0 - 1.0+]

    bool isFixed = false;   // Immovable anchor (unaffected by forces/impulses, but exerts gravity & collides)

    // Additional kinematic state
    float rotSpeed = 0.0f;   // Angular speed in degrees per second
    Vec2 forceAccumulator = Vec2{0.0f, 0.0f};

    // Motion trail positional tracking (pure coordinates & lifetime history)
    float trailLifetime = 0.0f;     // > 0 enables positional tracking
    float trailMinDistance = 0.8f;  // Minimum delta distance before recording next position
    std::deque<TrailPoint> trailHistory;

    KinematicBody() {
        type = BodyType::Kinematic;
    }

    KinematicBody(float x, float y, float rx, float ry) {
        type = BodyType::Kinematic;
        x_pos = x;
        y_pos = y;
        x_rad = rx;
        y_rad = ry;
    }

    KinematicBody(float x, float y, float radius)
        : KinematicBody(x, y, radius, radius) {}

    [[nodiscard]] Vec2 getVelocity() const { return Vec2{x_vel, y_vel}; }
    void setVelocity(const Vec2& vel) { x_vel = vel.x; y_vel = vel.y; }
    void setVelocity(float vx, float vy) { x_vel = vx; y_vel = vy; }

    void applyForce(const Vec2& force) { forceAccumulator += force; }
    void applyImpulse(const Vec2& impulse) {
        if (mass > 0.0001f && !isFixed) {
            x_vel += impulse.x / mass;
            y_vel += impulse.y / mass;
        }
    }

    // Builder-pattern setters for chained construction
    KinematicBody& withColor(const Color& c, const Color& outline = Color::Transparent(), float thick = 0.0f) {
        color = c; outlineColor = outline; outlineThickness = thick; return *this;
    }
    KinematicBody& withPhysics(float m, float rig = 0.8f, float dens = 1.0f) {
        mass = m; rigidity = rig; density = dens; return *this;
    }
    KinematicBody& withGravity(float g) { gravity = g; return *this; }
    KinematicBody& withVelocity(float vx, float vy) { setVelocity(vx, vy); return *this; }
    KinematicBody& withVelocity(const Vec2& vel) { setVelocity(vel); return *this; }
    KinematicBody& withTrail(float lifetime, float minDist = 0.8f) {
        trailLifetime = lifetime; trailMinDistance = minDist; return *this;
    }
    KinematicBody& withShape(BodyShapeType s) { shapeType = s; return *this; }
    KinematicBody& withRotation(float degrees) { rotation = degrees; return *this; }
    KinematicBody& withRotSpeed(float speed) { rotSpeed = speed; return *this; }
    KinematicBody& withColliding(bool coll) { colliding = coll; return *this; }
    KinematicBody& fixed(bool fix = true) { isFixed = fix; return *this; }
};

/**
 * @brief Visual annotations and objects in world space.
 */
enum class RenderObjectType {
    Line,
    Arrow,
    Rect,
    FilledRect,
    RoundedRect,
    FilledRoundedRect,
    Circle,
    FilledCircle,
    Ring,
    Glow,
    Trail,
    Triangle,
    FilledTriangle,
    Polygon,
    FilledPolygon,
    Text
};

struct RenderObject {
    RenderObjectType type = RenderObjectType::Line;
    uint32_t targetBodyId = 0;   // 0 = static world space; > 0 = attached to kinematic body
    Vec2 position = Vec2{0.0f, 0.0f};
    Vec2 p1 = Vec2{0.0f, 0.0f};
    Vec2 p2 = Vec2{0.0f, 0.0f};
    Vec2 p3 = Vec2{0.0f, 0.0f};
    Vec2 size = Vec2{0.0f, 0.0f};
    float radius = 0.0f;
    float innerRadius = 0.0f;
    float outerRadius = 0.0f;
    float maxRadius = 0.0f;
    float thickness = 2.5f;
    float cornerRadius = 4.0f;
    float rotation = 0.0f;
    Color color = Color::White();
    Color secondaryColor = Color::White();
    Color tertiaryColor = Color::White();
    std::string text;
    float textScale = 1.0f;
    std::vector<Vec2> points;
    float lifetime = -1.0f;      // < 0 means permanent
    float maxLifetime = -1.0f;
    bool expanding = false;      // Animates radius expansion over lifetime
    bool fadeAlpha = false;      // Fades color.a over lifetime
    float pulseSpeed = 0.0f;     // Sinusoidal pulse rate for glows
};

/**
 * @brief 2D General Collision Body Field.
 */
class CollisionBodyField {
public:
    CollisionBodyField() = default;

    static constexpr uint64_t encodeCoord(int32_t x, int32_t y) noexcept {
        return (static_cast<uint64_t>(static_cast<uint32_t>(x)) << 32) |
               static_cast<uint64_t>(static_cast<uint32_t>(y));
    }

    static constexpr void decodeCoord(uint64_t key, int32_t& x, int32_t& y) noexcept {
        x = static_cast<int32_t>(key >> 32);
        y = static_cast<int32_t>(key & 0xFFFFFFFF);
    }

    void clear() {
        m_field.clear();
    }

    void setBodyAt(int32_t x, int32_t y, Body* body) {
        auto& vec = m_field[encodeCoord(x, y)];
        for (Body* existing : vec) {
            if (existing == body) return; // Avoid duplicates
        }
        vec.push_back(body);
    }

    [[nodiscard]] Body* getBodyAt(int32_t x, int32_t y) const {
        auto it = m_field.find(encodeCoord(x, y));
        if (it != m_field.end() && !it->second.empty()) {
            return it->second.front();
        }
        return nullptr;
    }

    [[nodiscard]] const std::vector<Body*>* getBodiesAt(int32_t x, int32_t y) const {
        auto it = m_field.find(encodeCoord(x, y));
        if (it != m_field.end() && !it->second.empty()) {
            return &it->second;
        }
        return nullptr;
    }

    [[nodiscard]] bool hasCollisionAt(int32_t x, int32_t y) const {
        return getBodyAt(x, y) != nullptr;
    }

    [[nodiscard]] size_t size() const noexcept {
        return m_field.size();
    }

    [[nodiscard]] const std::unordered_map<uint64_t, std::vector<Body*>>& getField() const noexcept {
        return m_field;
    }

    int gridStep = 2; // Discretization step in pixels

private:
    std::unordered_map<uint64_t, std::vector<Body*>> m_field;
};

/**
 * @brief Contact event between two colliding KinematicBodies.
 */
struct CollisionPair {
    KinematicBody* bodyA = nullptr;
    KinematicBody* bodyB = nullptr;
    Vec2 contactPoint = Vec2{0.0f, 0.0f};
    Vec2 normal = Vec2{0.0f, -1.0f};
    float penetration = 0.0f;
};

/**
 * @brief Visual attachments bound to a KinematicBody upon creation.
 */
struct BodyAttachments {
    bool hasTrail = false;
    Color trailColor = Color::White();

    bool hasGlow = false;
    float glowInner = 0.0f;
    float glowOuter = 0.0f;
    Color glowColor = Color::White();
    float glowPulse = 2.5f;

    struct RingDef {
        float innerRadius = 0.0f;
        float outerRadius = 0.0f;
        Color color = Color::White();
    };
    std::vector<RingDef> rings;

    BodyAttachments& withTrail(const Color& color) {
        hasTrail = true;
        trailColor = color;
        return *this;
    }
    BodyAttachments& withGlow(float inner, float outer, const Color& color, float pulse = 2.5f) {
        hasGlow = true;
        glowInner = inner;
        glowOuter = outer;
        glowColor = color;
        glowPulse = pulse;
        return *this;
    }
    BodyAttachments& withRing(float inner, float outer, const Color& color) {
        rings.push_back({inner, outer, color});
        return *this;
    }
};

/**
 * @brief Distance constraint/joint connecting two bodies or a body and a world anchor.
 * Maintains a specified rest length using iterative constraint projection.
 */
struct DistanceJoint {
    uint32_t id = 0;
    uint32_t bodyAId = 0;   // 0 indicates localAnchorA is a fixed world-space coordinate
    uint32_t bodyBId = 0;   // Connected body ID
    Vec2 localAnchorA = Vec2{0.0f, 0.0f}; // Anchor offset on body A (or world pos if bodyAId == 0)
    Vec2 localAnchorB = Vec2{0.0f, 0.0f}; // Anchor offset on body B
    float length = 100.0f;               // Rest distance between anchor points
    float stiffness = 1.0f;              // 1.0 = completely rigid inextensible rod; < 1.0 = spring-like
    float damping = 0.0f;                // Damping along joint axis
    float compliance = 0.0f;             // XPBD compliance parameter (0 = rigid)
    Color color = Color(180, 195, 215, 220); // Joint visual color
    float thickness = 3.5f;              // Visual rod thickness
    bool visible = true;                 // Whether drawn in Renderer::drawWorld

    // Builder methods
    DistanceJoint& withLength(float l) { length = l; return *this; }
    DistanceJoint& withStiffness(float s) { stiffness = s; return *this; }
    DistanceJoint& withDamping(float d) { damping = d; return *this; }
    DistanceJoint& withCompliance(float c) { compliance = c; return *this; }
    DistanceJoint& withColor(const Color& c, float thick = 3.5f) { color = c; thickness = thick; return *this; }
    DistanceJoint& withVisible(bool v) { visible = v; return *this; }
    DistanceJoint& withAnchors(const Vec2& aA, const Vec2& aB) { localAnchorA = aA; localAnchorB = aB; return *this; }
    DistanceJoint& withBodies(uint32_t a, uint32_t b) { bodyAId = a; bodyBId = b; return *this; }
};

/**
 * @brief Physics World managing physical simulation of bodies and collisions.
 */
class World {
public:
    World();
    World(const World& other);
    World& operator=(const World& other);
    ~World() = default;

    // World Constants
    Vec2 gravity = Vec2{0.0f, 250.0f};          // World gravitational acceleration
    float drag = 0.02f;                         // World atmospheric drag coefficient
    float gravitationalConstant = 1200.0f;      // G constant for mutual KinematicBody gravity
    Rect bounds = Rect{-600.0f, -340.0f, 1200.0f, 680.0f}; // World bounding area
    bool boundsEnabled = true;                  // Whether bodies bounce off world bounds
    float boundsRestitution = 0.8f;             // Restitution of world boundary walls
    float floorFriction = 0.25f;                // Floor friction level
    int subSteps = 4;                           // Physics substeps per frame
    float timeScale = 1.0f;                     // Simulation speed multiplier
    int constraintIterations = 4;               // Passes per substep for distance constraint solving

    // Custom Collision Callback: return true to indicate the collision was handled customly
    // (skips default impulse resolution), or false to let physics engine resolve impulse.
    std::function<bool(const CollisionPair&)> onKinematicCollision;

    // Body Management
    StaticBody* addStaticBody(const StaticBody& body);
    KinematicBody* addKinematicBody(const KinematicBody& body);
    KinematicBody* addKinematicBody(const KinematicBody& body, const Color& trailColor);
    KinematicBody* addKinematicBody(const KinematicBody& body, const BodyAttachments& attachments);
    void addRenderObject(const RenderObject& object);

    // Joint Management
    DistanceJoint* addDistanceJoint(const DistanceJoint& joint);
    DistanceJoint* addDistanceJoint(uint32_t bodyAId, uint32_t bodyBId, float length = -1.0f);
    DistanceJoint* addDistanceJoint(const Vec2& worldAnchor, uint32_t bodyBId, float length = -1.0f);
    void removeDistanceJoint(uint32_t id);
    void clearDistanceJoints();

    // Convenience RenderObject helpers
    void addRenderLine(const Vec2& p1, const Vec2& p2, const Color& color, float lifetime = -1.0f);
    void addRenderCircle(const Vec2& center, float radius, const Color& color, bool filled = true, float lifetime = -1.0f);
    void addRenderRect(const Rect& rect, const Color& color, bool filled = true, float lifetime = -1.0f);
    void addRenderRing(const Vec2& center, float innerRadius, float outerRadius, const Color& color, float lifetime = -1.0f);
    void addRenderGlow(uint32_t targetBodyId, float innerRadius, float outerRadius, const Color& color, float pulseSpeed = 2.5f);
    void addBodyRing(uint32_t targetBodyId, float innerRadius, float outerRadius, const Color& color);
    void addBodyTrail(uint32_t targetBodyId, const Color& color);
    void addShockwave(const Vec2& center, float maxRadius, const Color& color, float lifetime = 0.75f, float thickness = 3.0f);
    void addRenderText(const std::string& text, const Vec2& pos, const Color& color, float scale = 1.0f, float lifetime = -1.0f);

    void removeBody(uint32_t id);
    void clear();
    void clearRenderObjects();

    // Pure Physics Step - computes forces, velocities, collisions, next positions
    void step(float deltaTime);

    // Collision Field Queries
    [[nodiscard]] Body* getBodyAt(int32_t x, int32_t y) const {
        return m_collisionField.getBodyAt(x, y);
    }
    [[nodiscard]] Body* getBodyAt(const Vec2& point) const {
        return m_collisionField.getBodyAt(static_cast<int32_t>(std::round(point.x)),
                                          static_cast<int32_t>(std::round(point.y)));
    }
    [[nodiscard]] const CollisionBodyField& getCollisionField() const noexcept {
        return m_collisionField;
    }
    CollisionBodyField& getCollisionField() noexcept {
        return m_collisionField;
    }

    // Collections Access
    [[nodiscard]] const std::vector<std::unique_ptr<StaticBody>>& getStaticBodies() const noexcept {
        return m_staticBodies;
    }
    [[nodiscard]] std::vector<std::unique_ptr<StaticBody>>& getStaticBodies() noexcept {
        return m_staticBodies;
    }

    [[nodiscard]] const std::vector<std::unique_ptr<KinematicBody>>& getKinematicBodies() const noexcept {
        return m_kinematicBodies;
    }
    [[nodiscard]] std::vector<std::unique_ptr<KinematicBody>>& getKinematicBodies() noexcept {
        return m_kinematicBodies;
    }

    [[nodiscard]] const std::vector<DistanceJoint>& getDistanceJoints() const noexcept {
        return m_distanceJoints;
    }
    [[nodiscard]] std::vector<DistanceJoint>& getDistanceJoints() noexcept {
        return m_distanceJoints;
    }

    [[nodiscard]] const std::vector<RenderObject>& getRenderObjects() const noexcept {
        return m_renderObjects;
    }
    [[nodiscard]] std::vector<RenderObject>& getRenderObjects() noexcept {
        return m_renderObjects;
    }

    [[nodiscard]] Vec2 getJointAnchorAWorld(const DistanceJoint& joint) const;
    [[nodiscard]] Vec2 getJointAnchorBWorld(const DistanceJoint& joint) const;

    [[nodiscard]] Body* findBody(uint32_t id) const;
    [[nodiscard]] KinematicBody* findKinematicBody(uint32_t id) const;
    [[nodiscard]] StaticBody* findStaticBody(uint32_t id) const;
    [[nodiscard]] DistanceJoint* findDistanceJoint(uint32_t id);
    [[nodiscard]] const DistanceJoint* findDistanceJoint(uint32_t id) const;

    // Constraint Solver Pass
    void solveDistanceConstraints(float dt);

    // Script Updates
    void updateScripts(float dt);

private:
    void rebuildCollisionField();
    void integrateForcesAndVelocity(float dt);
    void resolveCollisions(float dt);
    void integratePositions(float dt);
    void updateRenderObjects(float dt);
    void processDeferredMutations();

    std::vector<std::unique_ptr<StaticBody>> m_staticBodies;
    std::vector<std::unique_ptr<KinematicBody>> m_kinematicBodies;
    std::vector<DistanceJoint> m_distanceJoints;
    std::vector<RenderObject> m_renderObjects;
    CollisionBodyField m_collisionField;

    uint32_t m_nextId = 1;
    uint32_t m_nextJointId = 1;
    bool m_stepping = false;  // True while inside World::step()

    // Deferred mutation queues (buffered during physics step)
    std::vector<uint32_t> m_deferredRemovals;
    std::vector<std::unique_ptr<KinematicBody>> m_deferredKinematicAdds;
    std::vector<std::unique_ptr<StaticBody>> m_deferredStaticAdds;
    std::vector<uint32_t> m_deferredJointRemovals;
    std::vector<DistanceJoint> m_deferredJointAdds;
};

} // namespace Boxer
