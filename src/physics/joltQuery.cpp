#include "joltInternal.h"

#include <Jolt/Physics/Body/BodyLock.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/CastResult.h>

struct RayLayerFilter final : JPH::ObjectLayerFilter {
    uint32_t mask;

    explicit RayLayerFilter(uint32_t inMask) : mask(inMask) {}

    bool ShouldCollide(JPH::ObjectLayer layer) const override {
        return mask == 0 || (JPH::ObjectLayerPairFilterMask::sGetGroup(layer) & mask) != 0;
    }
};

struct AllBroadPhaseFilter final : JPH::BroadPhaseLayerFilter {
    bool ShouldCollide(JPH::BroadPhaseLayer) const override {
        return true;
    }
};

bool physicsRaycast(struct physicsWorld *world,
                    struct vec3 origin, struct vec3 direction, float maxDistance,
                    unsigned int layerMask, struct physicsRaycastHit *hit) {
    if (world == nullptr || !(maxDistance > 0.0f)) return false;

    float lengthSquared = direction.x * direction.x + direction.y * direction.y + direction.z * direction.z;
    if (!(lengthSquared > 1.0e-12f) || !std::isfinite(lengthSquared)) return false;

    float scale = maxDistance / std::sqrt(lengthSquared);
    JPH::Vec3 rayDirection(direction.x * scale, direction.y * scale, direction.z * scale);
    JPH::RRayCast ray(toJoltPosition(origin), rayDirection);

    JPH::RayCastResult result;
    RayLayerFilter layerFilter(layerMask);
    AllBroadPhaseFilter broadPhaseFilter;
    if (!world->physicsSystem->GetNarrowPhaseQuery().CastRay(ray, result, broadPhaseFilter, layerFilter)) {
        return false;
    }

    JPH::BodyLockRead lock(world->physicsSystem->GetBodyLockInterface(), result.mBodyID);
    if (!lock.Succeeded()) return false;

    const JPH::Body &body = lock.GetBody();
    uint64_t slotIndexPlusOne = body.GetUserData();
    if (slotIndexPlusOne == 0 || slotIndexPlusOne > world->slots.size()) return false;

    size_t index = static_cast<size_t>(slotIndexPlusOne - 1u);
    const PhysicsSlot &slot = world->slots[index];
    if (!slot.alive || slot.bodyId != result.mBodyID) return false;

    JPH::RVec3 point = ray.GetPointOnRay(result.mFraction);
    JPH::Vec3 normal = body.GetWorldSpaceSurfaceNormal(result.mSubShapeID2, point);

    if (hit != nullptr) {
        hit->body = makeHandle(index, slot.generation);
        hit->userData = slot.userData;
        hit->point = (struct vec3) {
            static_cast<float>(point.GetX()),
            static_cast<float>(point.GetY()),
            static_cast<float>(point.GetZ())
        };
        hit->normal = fromJoltVector(normal);
        hit->distance = result.mFraction * maxDistance;
    }
    return true;
}
