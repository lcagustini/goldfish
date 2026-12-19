#include <ecs/physics.h>

#include <ecs/components.h>

#include <math.h>
#include <stdint.h>

static struct physicsComponent *getPhysicsConfig(struct world *world) {
    return (struct physicsComponent *)getSingletonComponent(world, "physicsComponent");
}

static void applyPhysicsDefaults(struct physicsComponent *config) {
    if (!(config->fixedStep > 0.0f) || !isfinite(config->fixedStep)) {
        config->fixedStep = 1.0f / 60.0f;
    }
    if (config->maxSteps <= 0) config->maxSteps = 4;
}

struct physicsWorld *physicsEnsureWorld(struct world *world) {
    if (world == NULL) return NULL;

    struct physicsComponent *config = getPhysicsConfig(world);
    if (config == NULL) return NULL;
    applyPhysicsDefaults(config);

    if (config->world == NULL) {
        struct physicsWorldConfig worldConfig = physicsDefaultWorldConfig();
        worldConfig.gravity = config->gravity;
        config->world = physicsCreateWorld(&worldConfig);
    }
    if (config->world == NULL) return NULL;

    struct physicsWorld *physicsWorld = (struct physicsWorld *)config->world;
    physicsSetGravity(physicsWorld, config->gravity);
    return physicsWorld;
}

void physicsDestroyECS(struct world *world) {
    if (world == NULL) return;

    struct physicsComponent *config = getPhysicsConfig(world);
    if (config == NULL) return;

    if (config->world != NULL) {
        physicsDestroyWorld((struct physicsWorld *)config->world);
        config->world = NULL;
    }
    config->accumulator = 0.0f;
}

static void destroyBodyIfWorld(struct world *world, unsigned int *body) {
    if (*body == PHYSICS_BODY_INVALID) return;

    struct physicsComponent *config = getPhysicsConfig(world);
    if (config != NULL && config->world != NULL) {
        physicsDestroyBody((struct physicsWorld *)config->world, *body);
    }
    *body = PHYSICS_BODY_INVALID;
}

static bool isRootTransform(const struct transformComponent *transform) {
    return transform->parent == NULL;
}

static struct vec3 colliderWorldOffset(const struct colliderComponent *collider, struct quat rotation) {
    return vectorRotate(collider->offset, rotation);
}

static struct vec3 bodyPosition(const struct transformComponent *transform,
                                const struct colliderComponent *collider) {
    struct vec3 offset = colliderWorldOffset(collider, transform->rotation);
    return vectorAdd(transform->position, offset);
}

static enum physicsBodyType clampBodyType(int type) {
    if (type < PHYSICS_BODY_STATIC || type > PHYSICS_BODY_DYNAMIC) return PHYSICS_BODY_DYNAMIC;
    return (enum physicsBodyType)type;
}

static enum physicsShapeType clampShapeType(int shape) {
    if (shape < PHYSICS_SHAPE_BOX || shape > PHYSICS_SHAPE_CAPSULE) return PHYSICS_SHAPE_BOX;
    return (enum physicsShapeType)shape;
}

static void fillBodyDesc(const struct rigidBodyComponent *rigidBody,
                         const struct colliderComponent *collider,
                         entityId owner,
                         struct physicsBodyDesc *desc) {
    struct physicsBodyDesc result = {
        .type = clampBodyType(rigidBody->type),
        .shape = clampShapeType(collider->shape),
        .halfExtents = collider->halfExtents,
        .radius = collider->radius,
        .halfHeight = collider->halfHeight,
        .friction = collider->friction,
        .restitution = collider->restitution,
        .density = collider->density,
        .linearDamping = rigidBody->linearDamping,
        .angularDamping = rigidBody->angularDamping,
        .gravityScale = rigidBody->gravityScale,
        .lockRotation = rigidBody->lockRotation,
        .layer = collider->layer == 0 ? 1u : collider->layer,
        .mask = collider->mask,
        .userData = (unsigned long long)(uintptr_t)owner,
    };
    *desc = result;
}

static void syncEntityBody(struct world *world,
                           struct physicsWorld *physicsWorld,
                           entityId entity,
                           entityId owner) {
    struct transformComponent *transform = (struct transformComponent *)getComponent(world, entity, "transformComponent");
    struct rigidBodyComponent *rigidBody = (struct rigidBodyComponent *)getComponent(world, entity, "rigidBodyComponent");
    struct colliderComponent *collider = (struct colliderComponent *)getComponent(world, entity, "colliderComponent");

    if (transform == NULL || rigidBody == NULL || collider == NULL || !isRootTransform(transform)) {
        if (rigidBody != NULL && rigidBody->body != PHYSICS_BODY_INVALID) {
            physicsDestroyBody(physicsWorld, rigidBody->body);
            rigidBody->body = PHYSICS_BODY_INVALID;
        }
        return;
    }

    struct physicsBodyDesc desc;
    fillBodyDesc(rigidBody, collider, owner, &desc);

    if (rigidBody->body == PHYSICS_BODY_INVALID) {
        rigidBody->body = physicsCreateBody(physicsWorld, &desc, bodyPosition(transform, collider), transform->rotation);
    } else if (!physicsUpdateBody(physicsWorld, rigidBody->body, &desc)) {
        physicsDestroyBody(physicsWorld, rigidBody->body);
        rigidBody->body = PHYSICS_BODY_INVALID;
        rigidBody->body = physicsCreateBody(physicsWorld, &desc, bodyPosition(transform, collider), transform->rotation);
    }
}

static void syncAllBodies(struct world *world, struct physicsWorld *physicsWorld) {
    struct entity *entities = (struct entity *)world->entities.buffer;
    for (unsigned int i = 0; i < world->entities.bufferCount; i++) {
        if (!world->entities.valids[i]) continue;
        entityId entity = entities[i].name;
        syncEntityBody(world, physicsWorld, entity, entities[i].name);
    }
}

static void beforeFrameAll(struct world *world, struct physicsWorld *physicsWorld, float stepTime) {
    struct entity *entities = (struct entity *)world->entities.buffer;
    for (unsigned int i = 0; i < world->entities.bufferCount; i++) {
        if (!world->entities.valids[i]) continue;

        entityId entity = entities[i].name;
        struct rigidBodyComponent *rigidBody = (struct rigidBodyComponent *)getComponent(world, entity, "rigidBodyComponent");
        if (rigidBody == NULL || rigidBody->body == PHYSICS_BODY_INVALID) continue;

        struct transformComponent *transform = (struct transformComponent *)getComponent(world, entity, "transformComponent");
        struct colliderComponent *collider = (struct colliderComponent *)getComponent(world, entity, "colliderComponent");
        if (transform == NULL || collider == NULL) continue;

        physicsBeforeFrame(physicsWorld, rigidBody->body,
                           bodyPosition(transform, collider), transform->rotation, stepTime);
    }
}

static void writeBackAll(struct world *world, struct physicsWorld *physicsWorld) {
    struct entity *entities = (struct entity *)world->entities.buffer;
    for (unsigned int i = 0; i < world->entities.bufferCount; i++) {
        if (!world->entities.valids[i]) continue;

        entityId entity = entities[i].name;
        struct rigidBodyComponent *rigidBody = (struct rigidBodyComponent *)getComponent(world, entity, "rigidBodyComponent");
        if (rigidBody == NULL || rigidBody->body == PHYSICS_BODY_INVALID) continue;

        struct transformComponent *transform = (struct transformComponent *)getComponent(world, entity, "transformComponent");
        struct colliderComponent *collider = (struct colliderComponent *)getComponent(world, entity, "colliderComponent");
        if (transform == NULL || collider == NULL) continue;

        struct vec3 position;
        struct quat rotation;
        if (physicsAfterFrame(physicsWorld, rigidBody->body, &position, &rotation)) {
            transform->position = vectorSubtract(position, colliderWorldOffset(collider, rotation));
            transform->rotation = rotation;
        }
    }
}

void physicsStepECS(struct world *world, float dt) {
    if (world == NULL) return;

    struct physicsComponent *config = getPhysicsConfig(world);
    if (config == NULL) return;

    struct physicsWorld *physicsWorld = physicsEnsureWorld(world);
    if (physicsWorld == NULL) return;

    syncAllBodies(world, physicsWorld);

    if (!(dt > 0.0f) || !isfinite(dt)) return;

    float fixedStep = config->fixedStep;
    float maxFrameTime = fixedStep * (float)config->maxSteps;
    config->accumulator += dt;
    if (config->accumulator > maxFrameTime) config->accumulator = maxFrameTime;

    int steps = 0;
    while (config->accumulator >= fixedStep && steps < config->maxSteps) {
        beforeFrameAll(world, physicsWorld, fixedStep);
        physicsStepWorld(physicsWorld, fixedStep);
        writeBackAll(world, physicsWorld);

        config->accumulator -= fixedStep;
        steps++;
    }
}

static bool findEntityBody(struct world *world, entityId entity, struct physicsWorld **outWorld, unsigned int *outBody) {
    struct physicsWorld *physicsWorld = physicsEnsureWorld(world);
    if (physicsWorld == NULL) return false;
    syncAllBodies(world, physicsWorld);

    struct rigidBodyComponent *rigidBody = (struct rigidBodyComponent *)getComponent(world, entity, "rigidBodyComponent");
    if (rigidBody == NULL || rigidBody->body == PHYSICS_BODY_INVALID) return false;

    *outWorld = physicsWorld;
    *outBody = rigidBody->body;
    return true;
}

bool physicsSetEntityVelocity(struct world *world, entityId entity, struct vec3 velocity) {
    struct physicsWorld *physicsWorld = NULL;
    unsigned int body = PHYSICS_BODY_INVALID;
    if (!findEntityBody(world, entity, &physicsWorld, &body)) return false;
    return physicsSetVelocity(physicsWorld, body, velocity);
}

bool physicsApplyEntityImpulse(struct world *world, entityId entity, struct vec3 impulse) {
    struct physicsWorld *physicsWorld = NULL;
    unsigned int body = PHYSICS_BODY_INVALID;
    if (!findEntityBody(world, entity, &physicsWorld, &body)) return false;
    return physicsApplyImpulse(physicsWorld, body, impulse);
}

bool physicsRaycastECS(struct world *world,
                       struct vec3 origin, struct vec3 direction, float maxDistance,
                       unsigned int layerMask, struct physicsRaycastHit *hit) {
    struct physicsWorld *physicsWorld = physicsEnsureWorld(world);
    if (physicsWorld == NULL) return false;
    syncAllBodies(world, physicsWorld);
    return physicsRaycast(physicsWorld, origin, direction, maxDistance, layerMask, hit);
}

void setupRigidBody(struct systemRunData data) {
    struct rigidBodyComponent *rigidBody = GET_SYSTEM_COMPONENT(data);
    rigidBody->type = PHYSICS_BODY_DYNAMIC;
    rigidBody->linearDamping = 0.05f;
    rigidBody->angularDamping = 0.05f;
    rigidBody->gravityScale = 1.0f;
    rigidBody->lockRotation = false;
    rigidBody->body = PHYSICS_BODY_INVALID;
}

void setupCollider(struct systemRunData data) {
    struct colliderComponent *collider = GET_SYSTEM_COMPONENT(data);
    collider->shape = PHYSICS_SHAPE_BOX;
    collider->halfExtents = (struct vec3) { 0.5f, 0.5f, 0.5f };
    collider->offset = (struct vec3) { 0.0f, 0.0f, 0.0f };
    collider->radius = 0.5f;
    collider->halfHeight = 0.5f;
    collider->friction = 0.5f;
    collider->restitution = 0.0f;
    collider->density = 1000.0f;
    collider->layer = 1;
    collider->mask = 0xFFFFFFFFu;
}

void setupPhysicsComponent(struct systemRunData data) {
    struct physicsComponent *config = GET_SYSTEM_COMPONENT(data);
    config->gravity = (struct vec3) { 0.0f, -9.81f, 0.0f };
    config->fixedStep = 1.0f / 60.0f;
    config->maxSteps = 4;
    config->accumulator = 0.0f;
    config->world = NULL;
}

void removeTransform(struct systemRunData data) {
    struct rigidBodyComponent *rigidBody = (struct rigidBodyComponent *)getComponent(
        data.world, data.filterResults[0].entity, "rigidBodyComponent");
    if (rigidBody != NULL) destroyBodyIfWorld(data.world, &rigidBody->body);
}

void removeRigidBody(struct systemRunData data) {
    struct rigidBodyComponent *rigidBody = GET_SYSTEM_COMPONENT(data);
    destroyBodyIfWorld(data.world, &rigidBody->body);
}

void removeCollider(struct systemRunData data) {
    struct rigidBodyComponent *rigidBody = (struct rigidBodyComponent *)getComponent(
        data.world, data.filterResults[0].entity, "rigidBodyComponent");
    if (rigidBody != NULL) destroyBodyIfWorld(data.world, &rigidBody->body);
}

void removePhysicsComponent(struct systemRunData data) {
    physicsDestroyECS(data.world);
}

void physicsStep(struct systemRunData data) {
    physicsStepECS(data.world, data.dt);
}
