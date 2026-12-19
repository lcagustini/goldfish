#ifndef GOLDFISH_JOLT_INTERNAL_H
#define GOLDFISH_JOLT_INTERNAL_H

#include <Jolt/Jolt.h>

#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Core/JobSystemSingleThreaded.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Body/BodyID.h>
#include <Jolt/Physics/Collision/BroadPhase/BroadPhaseLayerInterfaceMask.h>
#include <Jolt/Physics/Collision/BroadPhase/ObjectVsBroadPhaseLayerFilterMask.h>
#include <Jolt/Physics/Collision/ObjectLayerPairFilterMask.h>

#include <physics/physics.h>

#include <cmath>
#include <cstdint>
#include <vector>

struct PhysicsSlot {
    JPH::BodyID bodyId;
    uint32_t generation = 1;
    bool alive = false;
    bool hasLastPose = false;
    struct physicsBodyDesc desc = {};
    uint64_t userData = 0;
    struct vec3 lastPosition = {};
    struct quat lastRotation = { 0.0f, 0.0f, 0.0f, 1.0f };
};

struct physicsWorld {
    JPH::TempAllocatorImpl *tempAllocator = nullptr;
    JPH::JobSystemSingleThreaded *jobSystem = nullptr;
    JPH::PhysicsSystem *physicsSystem = nullptr;
    JPH::BroadPhaseLayerInterfaceMask *broadPhaseLayerInterface = nullptr;
    JPH::ObjectVsBroadPhaseLayerFilterMask *objectVsBroadPhaseLayerFilter = nullptr;
    JPH::ObjectLayerPairFilterMask *objectLayerPairFilter = nullptr;
    unsigned int maxBodies = 0;
    std::vector<PhysicsSlot> slots;
    std::vector<uint32_t> freeSlots;
};

static inline float clampMin(float value, float minimum) {
    return value < minimum ? minimum : value;
}

static inline struct quat normalizedQuat(struct quat q) {
    float lengthSquared = q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w;
    if (!(lengthSquared > 1.0e-12f) || !std::isfinite(lengthSquared)) {
        return { 0.0f, 0.0f, 0.0f, 1.0f };
    }
    float inverse = 1.0f / std::sqrt(lengthSquared);
    return { q.x * inverse, q.y * inverse, q.z * inverse, q.w * inverse };
}

static inline JPH::RVec3 toJoltPosition(struct vec3 v) {
    return JPH::RVec3(v.x, v.y, v.z);
}

static inline JPH::Vec3 toJoltVector(struct vec3 v) {
    return JPH::Vec3(v.x, v.y, v.z);
}

static inline JPH::Quat toJoltQuat(struct quat q) {
    struct quat n = normalizedQuat(q);
    return JPH::Quat(n.x, n.y, n.z, n.w);
}

static inline struct vec3 fromJoltVector(JPH::Vec3Arg v) {
    return { static_cast<float>(v.GetX()), static_cast<float>(v.GetY()), static_cast<float>(v.GetZ()) };
}

static inline struct quat fromJoltQuat(JPH::QuatArg q) {
    return { q.GetX(), q.GetY(), q.GetZ(), q.GetW() };
}

static inline physicsBody makeHandle(size_t index, uint32_t generation) {
    return (generation << 16) | static_cast<physicsBody>(index + 1u);
}

#endif
