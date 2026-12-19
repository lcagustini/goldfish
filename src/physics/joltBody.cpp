#include "joltInternal.h"

#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>

extern "C" void print(const char *format, ...);

static JPH::ObjectLayer makeObjectLayer(unsigned int layer, unsigned int mask) {
    unsigned int clamped = layer < 1u ? 1u : (layer > 32u ? 32u : layer);
    uint32_t group = uint32_t(1u) << (clamped - 1u);
    return JPH::ObjectLayerPairFilterMask::sGetObjectLayer(group, mask);
}

static JPH::EMotionType makeMotionType(enum physicsBodyType type) {
    switch (type) {
        case PHYSICS_BODY_STATIC: return JPH::EMotionType::Static;
        case PHYSICS_BODY_KINEMATIC: return JPH::EMotionType::Kinematic;
        case PHYSICS_BODY_DYNAMIC: return JPH::EMotionType::Dynamic;
    }
    return JPH::EMotionType::Static;
}

static JPH::RefConst<JPH::Shape> createShape(const struct physicsBodyDesc &desc) {
    float density = desc.density > 0.0f ? desc.density : 1000.0f;
    JPH::ShapeSettings::ShapeResult result;

    switch (desc.shape) {
        case PHYSICS_SHAPE_BOX: {
            JPH::BoxShapeSettings settings(JPH::Vec3(
                clampMin(desc.halfExtents.x, 0.01f),
                clampMin(desc.halfExtents.y, 0.01f),
                clampMin(desc.halfExtents.z, 0.01f)));
            settings.SetDensity(density);
            result = settings.Create();
            break;
        }
        case PHYSICS_SHAPE_SPHERE: {
            JPH::SphereShapeSettings settings(clampMin(desc.radius, 0.01f));
            settings.SetDensity(density);
            result = settings.Create();
            break;
        }
        case PHYSICS_SHAPE_CAPSULE: {
            JPH::CapsuleShapeSettings settings(clampMin(desc.halfHeight, 0.0f), clampMin(desc.radius, 0.01f));
            settings.SetDensity(density);
            result = settings.Create();
            break;
        }
        default:
            return JPH::RefConst<JPH::Shape>();
    }

    if (result.HasError()) {
        print("[physics] shape creation failed: %s\n", result.GetError().c_str());
        return JPH::RefConst<JPH::Shape>();
    }
    return result.Get();
}

static JPH::BodyID createJoltBody(physicsWorld *world,
                                  uint32_t slotIndex,
                                  const struct physicsBodyDesc &desc,
                                  const JPH::Shape *shape,
                                  JPH::RVec3 position,
                                  JPH::Quat rotation,
                                  const JPH::Vec3 *linearVelocity,
                                  const JPH::Vec3 *angularVelocity) {
    JPH::BodyCreationSettings settings(shape, position, rotation,
                                       makeMotionType(desc.type),
                                       makeObjectLayer(desc.layer, desc.mask));

    settings.mUserData = static_cast<uint64_t>(slotIndex) + 1u;
    settings.mFriction = clampMin(desc.friction, 0.0f);
    settings.mRestitution = clampMin(desc.restitution, 0.0f);
    settings.mLinearDamping = clampMin(desc.linearDamping, 0.0f);
    settings.mAngularDamping = clampMin(desc.angularDamping, 0.0f);
    settings.mGravityFactor = desc.gravityScale;

    if (desc.lockRotation) {
        settings.mAllowedDOFs = JPH::EAllowedDOFs::TranslationX
                              | JPH::EAllowedDOFs::TranslationY
                              | JPH::EAllowedDOFs::TranslationZ;
    } else {
        settings.mAllowedDOFs = JPH::EAllowedDOFs::All;
    }

    if (linearVelocity != nullptr) settings.mLinearVelocity = *linearVelocity;
    if (angularVelocity != nullptr) settings.mAngularVelocity = *angularVelocity;

    return world->physicsSystem->GetBodyInterface().CreateAndAddBody(settings, JPH::EActivation::Activate);
}

static PhysicsSlot *findSlot(physicsWorld *world, physicsBody handle) {
    if (world == nullptr || handle == PHYSICS_BODY_INVALID) return nullptr;

    uint32_t low = handle & 0xFFFFu;
    uint32_t generation = handle >> 16;
    if (low == 0) return nullptr;

    size_t index = static_cast<size_t>(low - 1u);
    if (index >= world->slots.size()) return nullptr;

    PhysicsSlot &slot = world->slots[index];
    if (!slot.alive || slot.generation != generation) return nullptr;
    return &slot;
}

static void releaseSlot(physicsWorld *world, size_t index) {
    PhysicsSlot &slot = world->slots[index];

    if (slot.alive) {
        JPH::BodyInterface &bodyInterface = world->physicsSystem->GetBodyInterface();
        bodyInterface.RemoveBody(slot.bodyId);
        bodyInterface.DestroyBody(slot.bodyId);
    }

    slot.alive = false;
    slot.bodyId = JPH::BodyID();
    slot.hasLastPose = false;
    slot.desc = {};
    slot.userData = 0;
    slot.generation++;
    if (slot.generation == 0) slot.generation = 1;
    world->freeSlots.push_back(static_cast<uint32_t>(index));
}

static bool sameFloat(float a, float b) {
    return a == b;
}

static bool sameVector(struct vec3 a, struct vec3 b) {
    return sameFloat(a.x, b.x) && sameFloat(a.y, b.y) && sameFloat(a.z, b.z);
}

static bool sameDesc(const struct physicsBodyDesc &a, const struct physicsBodyDesc &b) {
    return a.type == b.type
        && a.shape == b.shape
        && sameVector(a.halfExtents, b.halfExtents)
        && sameFloat(a.radius, b.radius)
        && sameFloat(a.halfHeight, b.halfHeight)
        && sameFloat(a.friction, b.friction)
        && sameFloat(a.restitution, b.restitution)
        && sameFloat(a.density, b.density)
        && sameFloat(a.linearDamping, b.linearDamping)
        && sameFloat(a.angularDamping, b.angularDamping)
        && sameFloat(a.gravityScale, b.gravityScale)
        && a.lockRotation == b.lockRotation
        && a.layer == b.layer
        && a.mask == b.mask
        && a.userData == b.userData;
}

static bool positionClose(struct vec3 a, struct vec3 b) {
    const float epsilon = 1.0e-5f;
    return std::fabs(a.x - b.x) <= epsilon
        && std::fabs(a.y - b.y) <= epsilon
        && std::fabs(a.z - b.z) <= epsilon;
}

static bool rotationClose(struct quat a, struct quat b) {
    struct quat na = normalizedQuat(a);
    struct quat nb = normalizedQuat(b);
    float dot = na.x * nb.x + na.y * nb.y + na.z * nb.z + na.w * nb.w;
    return std::fabs(dot) > 1.0f - 1.0e-6f;
}

physicsBody physicsCreateBody(struct physicsWorld *world,
                              const struct physicsBodyDesc *desc,
                              struct vec3 position, struct quat rotation) {
    if (world == nullptr || desc == nullptr) return PHYSICS_BODY_INVALID;

    JPH::RefConst<JPH::Shape> shape = createShape(*desc);
    if (shape.GetPtr() == nullptr) return PHYSICS_BODY_INVALID;

    size_t index;
    if (!world->freeSlots.empty()) {
        index = world->freeSlots.back();
        world->freeSlots.pop_back();
    } else {
        if (world->slots.size() >= static_cast<size_t>(world->maxBodies)) return PHYSICS_BODY_INVALID;
        index = world->slots.size();
        world->slots.emplace_back();
    }

    PhysicsSlot &slot = world->slots[index];
    slot.alive = false;
    slot.desc = *desc;
    slot.userData = desc->userData;

    JPH::Quat joltRotation = toJoltQuat(rotation);
    JPH::BodyID bodyId = createJoltBody(world, static_cast<uint32_t>(index), *desc, shape.GetPtr(),
                                        toJoltPosition(position), joltRotation, nullptr, nullptr);
    if (bodyId.IsInvalid()) {
        world->freeSlots.push_back(static_cast<uint32_t>(index));
        return PHYSICS_BODY_INVALID;
    }

    slot.bodyId = bodyId;
    slot.alive = true;
    slot.hasLastPose = true;
    slot.lastPosition = position;
    slot.lastRotation = fromJoltQuat(joltRotation);
    return makeHandle(index, slot.generation);
}

void physicsDestroyBody(struct physicsWorld *world, physicsBody body) {
    if (world == nullptr || body == PHYSICS_BODY_INVALID) return;
    size_t index = static_cast<size_t>((body & 0xFFFFu) - 1u);
    if ((body & 0xFFFFu) == 0 || index >= world->slots.size()) return;

    PhysicsSlot &slot = world->slots[index];
    if (!slot.alive || slot.generation != (body >> 16)) return;
    releaseSlot(world, index);
}

bool physicsUpdateBody(struct physicsWorld *world, physicsBody body, const struct physicsBodyDesc *desc) {
    if (world == nullptr || desc == nullptr) return false;
    PhysicsSlot *slot = findSlot(world, body);
    if (slot == nullptr) return false;
    if (sameDesc(slot->desc, *desc)) return true;

    JPH::RefConst<JPH::Shape> shape = createShape(*desc);
    if (shape.GetPtr() == nullptr) return false;

    JPH::BodyInterface &bodyInterface = world->physicsSystem->GetBodyInterface();
    JPH::RVec3 oldPosition;
    JPH::Quat oldRotation;
    bodyInterface.GetPositionAndRotation(slot->bodyId, oldPosition, oldRotation);
    JPH::Vec3 oldLinearVelocity = bodyInterface.GetLinearVelocity(slot->bodyId);
    JPH::Vec3 oldAngularVelocity = bodyInterface.GetAngularVelocity(slot->bodyId);

    bodyInterface.RemoveBody(slot->bodyId);
    bodyInterface.DestroyBody(slot->bodyId);

    const JPH::Vec3 *linear = desc->type == PHYSICS_BODY_DYNAMIC ? &oldLinearVelocity : nullptr;
    const JPH::Vec3 *angular = desc->type == PHYSICS_BODY_DYNAMIC ? &oldAngularVelocity : nullptr;
    JPH::BodyID newId = createJoltBody(world, static_cast<uint32_t>(slot - world->slots.data()), *desc,
                                       shape.GetPtr(), oldPosition, oldRotation, linear, angular);
    if (newId.IsInvalid()) {
        size_t index = static_cast<size_t>(slot - world->slots.data());
        releaseSlot(world, index);
        return false;
    }

    slot->bodyId = newId;
    slot->alive = true;
    slot->desc = *desc;
    slot->userData = desc->userData;
    slot->hasLastPose = true;
    slot->lastPosition = (struct vec3) {
        static_cast<float>(oldPosition.GetX()),
        static_cast<float>(oldPosition.GetY()),
        static_cast<float>(oldPosition.GetZ())
    };
    slot->lastRotation = fromJoltQuat(oldRotation);
    return true;
}

void physicsBeforeFrame(struct physicsWorld *world, physicsBody body,
                        struct vec3 position, struct quat rotation, float stepTime) {
    PhysicsSlot *slot = findSlot(world, body);
    if (slot == nullptr) return;

    JPH::BodyInterface &bodyInterface = world->physicsSystem->GetBodyInterface();
    JPH::RVec3 targetPosition = toJoltPosition(position);
    JPH::Quat targetRotation = toJoltQuat(rotation);

    switch (slot->desc.type) {
        case PHYSICS_BODY_KINEMATIC:
            if (stepTime > 0.0f) {
                bodyInterface.MoveKinematic(slot->bodyId, targetPosition, targetRotation, stepTime);
            }
            break;
        case PHYSICS_BODY_DYNAMIC:
            if (!slot->hasLastPose
                || !positionClose(position, slot->lastPosition)
                || !rotationClose(rotation, slot->lastRotation)) {
                bodyInterface.SetPositionAndRotation(slot->bodyId, targetPosition, targetRotation,
                                                     JPH::EActivation::Activate);
                slot->lastPosition = position;
                slot->lastRotation = fromJoltQuat(targetRotation);
                slot->hasLastPose = true;
            }
            break;
        case PHYSICS_BODY_STATIC:
            if (!slot->hasLastPose
                || !positionClose(position, slot->lastPosition)
                || !rotationClose(rotation, slot->lastRotation)) {
                bodyInterface.SetPositionAndRotation(slot->bodyId, targetPosition, targetRotation,
                                                     JPH::EActivation::DontActivate);
                slot->lastPosition = position;
                slot->lastRotation = fromJoltQuat(targetRotation);
                slot->hasLastPose = true;
            }
            break;
    }
}

bool physicsAfterFrame(struct physicsWorld *world, physicsBody body,
                       struct vec3 *position, struct quat *rotation) {
    PhysicsSlot *slot = findSlot(world, body);
    if (slot == nullptr) return false;
    if (slot->desc.type == PHYSICS_BODY_STATIC) return false;

    JPH::RVec3 currentPosition;
    JPH::Quat currentRotation;
    world->physicsSystem->GetBodyInterface().GetPositionAndRotation(slot->bodyId, currentPosition, currentRotation);

    struct vec3 resultPosition = {
        static_cast<float>(currentPosition.GetX()),
        static_cast<float>(currentPosition.GetY()),
        static_cast<float>(currentPosition.GetZ())
    };
    struct quat resultRotation = fromJoltQuat(currentRotation);

    if (position != nullptr) *position = resultPosition;
    if (rotation != nullptr) *rotation = resultRotation;

    slot->lastPosition = resultPosition;
    slot->lastRotation = resultRotation;
    slot->hasLastPose = true;
    return true;
}

bool physicsSetVelocity(struct physicsWorld *world, physicsBody body, struct vec3 velocity) {
    PhysicsSlot *slot = findSlot(world, body);
    if (slot == nullptr || slot->desc.type != PHYSICS_BODY_DYNAMIC) return false;

    JPH::BodyInterface &bodyInterface = world->physicsSystem->GetBodyInterface();
    bodyInterface.SetLinearVelocity(slot->bodyId, toJoltVector(velocity));
    bodyInterface.ActivateBody(slot->bodyId);
    return true;
}

bool physicsGetVelocity(struct physicsWorld *world, physicsBody body, struct vec3 *velocity) {
    PhysicsSlot *slot = findSlot(world, body);
    if (slot == nullptr) return false;
    if (velocity != nullptr) {
        *velocity = fromJoltVector(world->physicsSystem->GetBodyInterface().GetLinearVelocity(slot->bodyId));
    }
    return true;
}

bool physicsApplyImpulse(struct physicsWorld *world, physicsBody body, struct vec3 impulse) {
    PhysicsSlot *slot = findSlot(world, body);
    if (slot == nullptr || slot->desc.type != PHYSICS_BODY_DYNAMIC) return false;

    JPH::BodyInterface &bodyInterface = world->physicsSystem->GetBodyInterface();
    bodyInterface.AddImpulse(slot->bodyId, toJoltVector(impulse));
    bodyInterface.ActivateBody(slot->bodyId);
    return true;
}
