#ifndef GOLDFISH_ECS_PHYSICS_H
#define GOLDFISH_ECS_PHYSICS_H

#include <ecs/world.h>
#include <math/vector.h>
#include <physics/physics.h>

struct physicsWorld *physicsEnsureWorld(struct world *world);
void physicsDestroyECS(struct world *world);
void physicsStepECS(struct world *world, float dt);

bool physicsSetEntityVelocity(struct world *world, entityId entity, struct vec3 velocity);
bool physicsApplyEntityImpulse(struct world *world, entityId entity, struct vec3 impulse);
bool physicsRaycastECS(struct world *world,
                       struct vec3 origin, struct vec3 direction, float maxDistance,
                       unsigned int layerMask, struct physicsRaycastHit *hit);

void setupRigidBody(struct systemRunData data);
void setupCollider(struct systemRunData data);
void setupPhysicsComponent(struct systemRunData data);

void removeTransform(struct systemRunData data);
void removeRigidBody(struct systemRunData data);
void removeCollider(struct systemRunData data);
void removePhysicsComponent(struct systemRunData data);

void physicsStep(struct systemRunData data);

#endif
