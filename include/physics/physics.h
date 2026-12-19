#ifndef GOLDFISH_PHYSICS_H
#define GOLDFISH_PHYSICS_H

#include <math/vector.h>

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Engine-owned body handle. Zero is invalid. */
typedef uint32_t physicsBody;
#define PHYSICS_BODY_INVALID 0u

enum physicsBodyType {
    PHYSICS_BODY_STATIC = 0,
    PHYSICS_BODY_KINEMATIC = 1,
    PHYSICS_BODY_DYNAMIC = 2,
};

enum physicsShapeType {
    PHYSICS_SHAPE_BOX = 0,
    PHYSICS_SHAPE_SPHERE = 1,
    PHYSICS_SHAPE_CAPSULE = 2,
};

struct physicsWorldConfig {
    struct vec3 gravity;
    unsigned int maxBodies;
    unsigned int maxBodyPairs;
    unsigned int maxContactConstraints;
};

struct physicsBodyDesc {
    enum physicsBodyType type;
    enum physicsShapeType shape;

    /* Box half extents. */
    struct vec3 halfExtents;

    /* Sphere and capsule radius. */
    float radius;

    /* Capsule cylinder half-height, without the caps. */
    float halfHeight;

    float friction;
    float restitution;
    float density;

    float linearDamping;
    float angularDamping;
    float gravityScale;
    bool lockRotation;

    /* Collision layer (1..32) and mask of layers 1..32 that this body collides with. */
    unsigned int layer;
    unsigned int mask;

    /* Opaque value returned by raycast hits. The ECS stores the entity id. */
    unsigned long long userData;
};

struct physicsRaycastHit {
    physicsBody body;
    unsigned long long userData;
    struct vec3 point;
    struct vec3 normal;
    float distance;
};

struct physicsWorldConfig physicsDefaultWorldConfig(void);

struct physicsWorld *physicsCreateWorld(const struct physicsWorldConfig *config);
void physicsDestroyWorld(struct physicsWorld *world);
void physicsSetGravity(struct physicsWorld *world, struct vec3 gravity);
void physicsStepWorld(struct physicsWorld *world, float dt);

physicsBody physicsCreateBody(struct physicsWorld *world,
                              const struct physicsBodyDesc *desc,
                              struct vec3 position, struct quat rotation);
void physicsDestroyBody(struct physicsWorld *world, physicsBody body);
bool physicsUpdateBody(struct physicsWorld *world, physicsBody body,
                       const struct physicsBodyDesc *desc);

/* Apply an ECS pose edit before the frame steps. Kinematic bodies use the
   pose as a target for stepTime seconds. */
void physicsBeforeFrame(struct physicsWorld *world, physicsBody body,
                        struct vec3 position, struct quat rotation, float stepTime);

/* Copy a dynamic or kinematic body pose back to the ECS. Static bodies
   return false and keep the ECS pose. */
bool physicsAfterFrame(struct physicsWorld *world, physicsBody body,
                       struct vec3 *position, struct quat *rotation);

bool physicsSetVelocity(struct physicsWorld *world, physicsBody body, struct vec3 velocity);
bool physicsGetVelocity(struct physicsWorld *world, physicsBody body, struct vec3 *velocity);
bool physicsApplyImpulse(struct physicsWorld *world, physicsBody body, struct vec3 impulse);

bool physicsRaycast(struct physicsWorld *world,
                    struct vec3 origin, struct vec3 direction, float maxDistance,
                    unsigned int layerMask, struct physicsRaycastHit *hit);

#ifdef __cplusplus
}
#endif

#endif
