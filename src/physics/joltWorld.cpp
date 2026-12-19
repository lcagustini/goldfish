#include "joltInternal.h"

#include <Jolt/RegisterTypes.h>
#include <Jolt/Core/Factory.h>

#include <new>

static bool joltInitialized = false;

static void ensureJoltInit(void) {
    if (joltInitialized) return;
    JPH::RegisterDefaultAllocator();
    JPH::Factory::sInstance = new JPH::Factory();
    JPH::RegisterTypes();
    joltInitialized = true;
}

struct physicsWorldConfig physicsDefaultWorldConfig(void) {
    struct physicsWorldConfig config = {};
    config.gravity = (struct vec3) { 0.0f, -9.81f, 0.0f };
    config.maxBodies = 1024;
    config.maxBodyPairs = 4096;
    config.maxContactConstraints = 4096;
    return config;
}

struct physicsWorld *physicsCreateWorld(const struct physicsWorldConfig *config) {
    ensureJoltInit();

    struct physicsWorldConfig cfg = config != nullptr ? *config : physicsDefaultWorldConfig();
    if (cfg.maxBodies == 0) cfg.maxBodies = 1024;
    if (cfg.maxBodies > 65535u) cfg.maxBodies = 65535u;
    if (cfg.maxBodyPairs == 0) cfg.maxBodyPairs = 4096;
    if (cfg.maxContactConstraints == 0) cfg.maxContactConstraints = 4096;

    physicsWorld *world = new (std::nothrow) physicsWorld();
    if (world == nullptr) return nullptr;

    world->maxBodies = cfg.maxBodies;
    world->slots.reserve(cfg.maxBodies);

    world->broadPhaseLayerInterface = new JPH::BroadPhaseLayerInterfaceMask(1);
    world->broadPhaseLayerInterface->ConfigureLayer(JPH::BroadPhaseLayer(0), 0xFFFFFFFFu, 0u);
    world->objectVsBroadPhaseLayerFilter = new JPH::ObjectVsBroadPhaseLayerFilterMask(*world->broadPhaseLayerInterface);
    world->objectLayerPairFilter = new JPH::ObjectLayerPairFilterMask();
    world->tempAllocator = new JPH::TempAllocatorImpl(16 * 1024 * 1024);
    world->jobSystem = new JPH::JobSystemSingleThreaded(2048);
    world->physicsSystem = new JPH::PhysicsSystem();

    world->physicsSystem->Init(cfg.maxBodies, 0, cfg.maxBodyPairs, cfg.maxContactConstraints,
                               *world->broadPhaseLayerInterface,
                               *world->objectVsBroadPhaseLayerFilter,
                               *world->objectLayerPairFilter);
    world->physicsSystem->SetGravity(toJoltVector(cfg.gravity));
    return world;
}

void physicsDestroyWorld(struct physicsWorld *world) {
    if (world == nullptr) return;

    delete world->physicsSystem;
    delete world->jobSystem;
    delete world->tempAllocator;
    delete world->objectLayerPairFilter;
    delete world->objectVsBroadPhaseLayerFilter;
    delete world->broadPhaseLayerInterface;
    delete world;
}

void physicsSetGravity(struct physicsWorld *world, struct vec3 gravity) {
    if (world == nullptr) return;
    world->physicsSystem->SetGravity(toJoltVector(gravity));
}

void physicsStepWorld(struct physicsWorld *world, float dt) {
    if (world == nullptr || !(dt > 0.0f)) return;
    world->physicsSystem->Update(dt, 1, world->tempAllocator, world->jobSystem);
}
