#include <boxer.hpp>
#include <iostream>

using namespace Boxer;

// Setup the balls simulation scene
void setupBallsScene(World& world) {
    world.clear();

    // World Constants
    world.gravity = Vec2{0.0f, 200.0f};
    world.drag = 0.015f;
    world.bounds = Rect{-600.0f, -340.0f, 1200.0f, 680.0f};
    world.boundsEnabled = true;
    world.boundsRestitution = 0.85f;
    world.floorFriction = 0.20f;
    world.subSteps = 4;

    // =========================================================================
    // 1. THREE STATIC RECTANGLES (Inclined ramps and catch platform)
    // =========================================================================

    // 1a. Left inclined deflector ramp
    world.addStaticBody(
        StaticBody(-260.0f, 40.0f, 110.0f, 14.0f)
            .withShape(BodyShapeType::Rectangle)
            .withRotation(-18.0f)
            .withFriction(0.20f)
            .withColor(Color(55, 75, 105), Color::CornflowerBlue())
    );

    // 1b. Right inclined deflector ramp
    world.addStaticBody(
        StaticBody(260.0f, 40.0f, 110.0f, 14.0f)
            .withShape(BodyShapeType::Rectangle)
            .withRotation(18.0f)
            .withFriction(0.20f)
            .withColor(Color(55, 75, 105), Color::CornflowerBlue())
    );

    // 1c. Center catch/funnel barrier
    world.addStaticBody(
        StaticBody(0.0f, 210.0f, 180.0f, 16.0f)
            .withShape(BodyShapeType::Rectangle)
            .withRotation(0.0f)
            .withFriction(0.35f)
            .withColor(Color(75, 55, 95), Color::Magenta().withAlpha(180))
    );

    // =========================================================================
    // 2. TEN COLLIDING BALLS (Built with distinct physical attributes)
    // =========================================================================

    // Ball 1: Super Bouncy Ball (Equipped with Bouncer script)
    world.addKinematicBody(
        KinematicBody(-280.0f, -240.0f, 22.0f)
            .withColor(Color(50, 220, 100), Color::White())
            .withPhysics(3.0f, 0.96f, 0.8f)
            .withVelocity(100.0f, 40.0f)
    );
    if (!world.getKinematicBodies().empty()) {
        world.getKinematicBodies().back()->attachScript("Bouncer");
    }

    // Ball 2: Heavy Bowling Ball
    world.addKinematicBody(
        KinematicBody(-190.0f, -260.0f, 34.0f)
            .withColor(Color(80, 100, 140), Color::Cyan())
            .withPhysics(22.0f, 0.45f, 2.6f)
            .withVelocity(40.0f, -10.0f)
    );

    // Ball 3: Ping-Pong Ball
    world.addKinematicBody(
        KinematicBody(-100.0f, -220.0f, 12.0f)
            .withColor(Color(255, 230, 60), Color::White())
            .withPhysics(1.0f, 0.92f, 0.3f)
            .withVelocity(140.0f, -60.0f)
    );

    // Ball 4: Tennis Ball
    world.addKinematicBody(
        KinematicBody(-20.0f, -250.0f, 18.0f)
            .withColor(Color(180, 240, 50), Color::White())
            .withPhysics(3.2f, 0.82f, 1.0f)
            .withVelocity(-70.0f, 30.0f)
    );

    // Ball 5: Soft Foam Absorbing Ball
    world.addKinematicBody(
        KinematicBody(60.0f, -230.0f, 28.0f)
            .withColor(Color(235, 90, 60), Color(255, 160, 140))
            .withPhysics(4.5f, 0.28f, 0.6f)
            .withVelocity(-50.0f, 60.0f)
    );

    // Ball 6: Tiny Hyper Marble
    world.addKinematicBody(
        KinematicBody(140.0f, -270.0f, 10.0f)
            .withColor(Color(30, 230, 240), Color::White())
            .withPhysics(1.4f, 0.90f, 1.6f)
            .withVelocity(-160.0f, -80.0f)
    );

    // Ball 7: Dense Cannonball
    world.addKinematicBody(
        KinematicBody(210.0f, -250.0f, 24.0f)
            .withColor(Color(160, 70, 220), Color::White())
            .withPhysics(16.0f, 0.62f, 3.0f)
            .withVelocity(60.0f, 20.0f)
    );

    // Ball 8: Floating Aeroball
    world.addKinematicBody(
        KinematicBody(290.0f, -230.0f, 30.0f)
            .withColor(Color(255, 90, 180), Color::White())
            .withPhysics(1.2f, 0.75f, 0.2f)
            .withVelocity(-80.0f, -100.0f)
    );

    // Ball 9: Bocce Ball
    world.addKinematicBody(
        KinematicBody(-60.0f, -170.0f, 20.0f)
            .withColor(Color(220, 140, 40), Color::White())
            .withPhysics(7.0f, 0.58f, 1.4f)
            .withVelocity(90.0f, -30.0f)
    );

    // Ball 10: Crystal Orb
    world.addKinematicBody(
        KinematicBody(80.0f, -170.0f, 16.0f)
            .withColor(Color(70, 210, 170), Color::White())
            .withPhysics(4.0f, 0.88f, 1.9f)
            .withVelocity(-110.0f, 50.0f)
    );

    // Apply any scene configuration / layout overrides from JSON file
    std::string err;
    if (SceneSerializer::applyJsonToWorld(world, "balls.json", &err)) {
        std::cout << "[Balls Demo] Applied scene overrides from balls.json" << std::endl;
    }
}

int main(int argc, char* argv[]) {
    // 1. Initialize Boxer Engine Library
    Engine engine;
    if (!engine.init(argc, argv, "Boxer 2D - Balls Simulation", 1280, 720, "balls.json")) {
        std::cerr << "Failed to initialize Boxer Engine!" << std::endl;
        return 1;
    }

    // 2. Create the World and populate bodies
    World world;
    setupBallsScene(world);

    // 3. Dynamic audio & particle response on kinematic collisions
    world.onKinematicCollision = [&engine](const CollisionPair& pair) -> bool {
        if (pair.bodyA && pair.bodyB) {
            float relSpeed = (pair.bodyA->getVelocity() - pair.bodyB->getVelocity()).length();
            if (relSpeed > 20.0f) {
                float vol = std::clamp(relSpeed / 250.0f, 0.15f, 0.75f);
                engine.getAudio().playSpatialSynth(SynthSoundType::Bounce, pair.contactPoint, vol);
                engine.getParticleSystem().spawnInstantBurst(pair.contactPoint, EmitterPreset::Sparks, 4);
            }
        }
        return false; // let physics engine perform standard impulse resolution
    };

    engine.world = world;

    // 4. Reset Hook (Triggered by [R] in demo mode)
    engine.onReset = [&engine]() {
        if (engine.getWorld()) {
            setupBallsScene(*engine.getWorld());
        }
    };

    // 5. Run engine loop
    engine.run();
    return 0;
}
