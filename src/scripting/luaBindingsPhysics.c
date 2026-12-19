#include <scripting/luaInternal.h>

#include <ecs/physics.h>

#include <stdint.h>

// physicsSetVelocity0(entity, x, y, z) -> bool
static int lPhysicsSetVelocity(lua_State *L) {
    entityId entity = (entityId)luaL_checkstring(L, 1);
    struct vec3 velocity = {
        (float)luaL_checknumber(L, 2),
        (float)luaL_checknumber(L, 3),
        (float)luaL_checknumber(L, 4),
    };
    lua_pushboolean(L, physicsSetEntityVelocity(activeWorld, entity, velocity));
    return 1;
}

// physicsApplyImpulse0(entity, x, y, z) -> bool
static int lPhysicsApplyImpulse(lua_State *L) {
    entityId entity = (entityId)luaL_checkstring(L, 1);
    struct vec3 impulse = {
        (float)luaL_checknumber(L, 2),
        (float)luaL_checknumber(L, 3),
        (float)luaL_checknumber(L, 4),
    };
    lua_pushboolean(L, physicsApplyEntityImpulse(activeWorld, entity, impulse));
    return 1;
}

static void pushVec3Fields(lua_State *L, struct vec3 value) {
    lua_createtable(L, 3, 3);
    lua_pushnumber(L, (lua_Number)value.x);
    lua_setfield(L, -2, "x");
    lua_pushnumber(L, (lua_Number)value.y);
    lua_setfield(L, -2, "y");
    lua_pushnumber(L, (lua_Number)value.z);
    lua_setfield(L, -2, "z");
    lua_pushnumber(L, (lua_Number)value.x);
    lua_rawseti(L, -2, 1);
    lua_pushnumber(L, (lua_Number)value.y);
    lua_rawseti(L, -2, 2);
    lua_pushnumber(L, (lua_Number)value.z);
    lua_rawseti(L, -2, 3);
}

// physicsRaycast0(ox, oy, oz, dx, dy, dz, maxDistance, layerMask) -> hit table or nil
static int lPhysicsRaycast(lua_State *L) {
    struct vec3 origin = {
        (float)luaL_checknumber(L, 1),
        (float)luaL_checknumber(L, 2),
        (float)luaL_checknumber(L, 3),
    };
    struct vec3 direction = {
        (float)luaL_checknumber(L, 4),
        (float)luaL_checknumber(L, 5),
        (float)luaL_checknumber(L, 6),
    };
    float maxDistance = (float)luaL_checknumber(L, 7);
    unsigned int layerMask = (unsigned int)luaL_optinteger(L, 8, 0xFFFFFFFFLL);

    struct physicsRaycastHit hit;
    if (!physicsRaycastECS(activeWorld, origin, direction, maxDistance, layerMask, &hit)) {
        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, 0, 5);
    lua_pushinteger(L, (lua_Integer)hit.body);
    lua_setfield(L, -2, "body");

    const char *entity = (const char *)(uintptr_t)hit.userData;
    if (entity != NULL) {
        lua_pushstring(L, entity);
        lua_setfield(L, -2, "entity");
    }

    pushVec3Fields(L, hit.point);
    lua_setfield(L, -2, "point");

    pushVec3Fields(L, hit.normal);
    lua_setfield(L, -2, "normal");

    lua_pushnumber(L, (lua_Number)hit.distance);
    lua_setfield(L, -2, "distance");
    return 1;
}

const luaL_Reg luaPhysicsBindings[] = {
    { "physicsSetVelocity0", lPhysicsSetVelocity },
    { "physicsApplyImpulse0", lPhysicsApplyImpulse },
    { "physicsRaycast0", lPhysicsRaycast },
    { NULL, NULL },
};
