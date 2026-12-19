#ifndef GOLDFISH_WORLD_H
#define GOLDFISH_WORLD_H

#define MAX_ENTITY_COUNT 50
#define MAX_COMPONENT_COUNT 50
#define MAX_COMPONENT_FIELDS 64
#define MAX_SYSTEM_COUNT 20
#define MAX_ARCHETYPE_COUNT 50
#define MAX_FILTER_COUNT 10

#define INVALID_POSITION (UINT_MAX)

#include <data/hashtable.h>
#include <data/dynarray.h>

#include <stdbool.h>
#include <stdint.h>
#include <limits.h>

typedef char * componentId;
typedef char * entityId;
typedef unsigned int tableId;
typedef char * filterId;

union genericId {
    filterId filter;
    tableId table;
    entityId entity;
    componentId component;
};

enum systemEvent {
    SYSTEM_ON_COMPONENT_ADD,
    SYSTEM_ON_COMPONENT_REMOVE,

    SYSTEM_EVENT_MAX,
};

enum systemPhase {
    SYSTEM_ON_PRE_UPDATE,
    SYSTEM_ON_UPDATE,
    SYSTEM_ON_LATE_UPDATE,
    SYSTEM_ON_POST_UPDATE,

    SYSTEM_ON_RENDER_SORT,
    SYSTEM_ON_RENDER_SHADOW,
    SYSTEM_ON_RENDER_SETUP,

    SYSTEM_ON_RENDER_OPAQUE,
    SYSTEM_ON_RENDER_SKYBOX,
    SYSTEM_ON_RENDER_TRANSPARENT,

    SYSTEM_ON_RENDER_FINISH,

    SYSTEM_PHASE_MAX,
};

struct systemRunData {
    struct world *world;

    union genericId filterResults[MAX_FILTER_COUNT];
    unsigned int filterResultsLength;

    struct system *system;
    float dt;
};

struct filter {
    componentId components[MAX_COMPONENT_COUNT];
    unsigned int componentsLength;

    tableId results[MAX_ARCHETYPE_COUNT];
    unsigned int resultsLength;
};

enum systemKind {
    SYSTEM_C,
    SYSTEM_LUA,
};

struct system {
    const char *name;

    filterId filters[MAX_FILTER_COUNT];
    unsigned int filtersLength;

    enum systemKind kind;

    void (*callback)(struct systemRunData);
};

struct entity {
    char *name;
    tableId table;
    unsigned int position;
};

enum componentFieldType {
    COMPONENT_FIELD_BOOL,
    COMPONENT_FIELD_INT,
    COMPONENT_FIELD_UINT,
    COMPONENT_FIELD_FLOAT,
    COMPONENT_FIELD_DOUBLE,
    COMPONENT_FIELD_VEC2,
    COMPONENT_FIELD_VEC3,
    COMPONENT_FIELD_QUAT,
    COMPONENT_FIELD_MAT4,
    COMPONENT_FIELD_ENTITY,
    COMPONENT_FIELD_POINTER,
    COMPONENT_FIELD_OPAQUE,
};

struct componentField {
    const char *name;
    enum componentFieldType type;
    unsigned int offset;
    unsigned int count;
    unsigned int elementSize;
};

struct component {
    const char *name;
    unsigned int size;

    struct componentField fields[MAX_COMPONENT_FIELDS];
    unsigned int fieldsLength;
};

struct record {
    componentId componentType;
    void *components;
};

struct table {
    struct record *records;
    unsigned int recordsLength;
    unsigned int componentsLength;
};

struct world {
    struct dynarray tables;

    struct hashtable components;

    struct hashtable entities;
    entityId singletonEntity;

    struct dynarray phaseSystems[SYSTEM_PHASE_MAX];
    struct dynarray eventSystems[SYSTEM_EVENT_MAX];

    struct hashtable filters;
};

#include <goldfish/macros.h>

// Component ids are the bare tag ("transformComponent"); macros that also need
// the C type build it with "struct c".
#define COMPONENT_SIZE(w, c) ((struct component*)hashtableGet(&(w)->components, c))->size
#define GET_COMPONENT_ID(c) STRINGIFY(c)

#define CREATE_COMPONENT(w, c) createComponent((w), STRINGIFY(c), sizeof(struct c))
#define GET_COMPONENT(w, e, c) getComponent((w), (e), STRINGIFY(c))
#define ADD_COMPONENT(w, e, c) addComponent((w), (e), STRINGIFY(c))

#define GET_SINGLETON_COMPONENT(w, c) getSingletonComponent((w), STRINGIFY(c))
#define ADD_SINGLETON_COMPONENT(w, c) addSingletonComponent((w), STRINGIFY(c))

#define GET_FILTER_COMPONENT(w, f, i) ((struct filter *)hashtableGet(&(w)->filters, (f)))->components[i]

#define GET_SYSTEM_COMPONENT(d) getComponent((d).world, (d).filterResults[0].entity, GET_FILTER_COMPONENT((d).world, (d).system->filters[0], 0))
#define GET_SYSTEM_COMPONENTS(d, i, j) getComponentsFromTable((d).world, (d).filterResults[i].table, GET_FILTER_COMPONENT((d).world, (d).system->filters[i], j), NULL)
#define GET_SYSTEM_COMPONENTS_LENGTH(d, i) (((struct table *)dynarrayGet(&(d).world->tables, (d).filterResults[i].table))->componentsLength)

#define ADD_FILTER(w, name, ...) do { \
    struct filter f = { \
        { __VA_ARGS__ }, \
        VARIADIC_COUNT(componentId, __VA_ARGS__), \
        { 0 }, \
        0 \
    }; \
    addFilter(w, name, f); \
} while (0); \

#define ADD_PHASE_SYSTEM(w, ph, fn, ...) do { \
    struct system s = { \
        .name = STRINGIFY(fn), \
        .filters = { __VA_ARGS__ }, \
        .filtersLength = VARIADIC_COUNT(filterId, __VA_ARGS__), \
        .kind = SYSTEM_C, \
        .callback = fn \
    }; \
    addPhaseSystem(w, ph, s); \
} while (0); \

#define ADD_EVENT_SYSTEM(w, ev, fn, component) do { \
    char *name = STRINGIFY(fn); \
    struct filter f = { \
        { component }, \
        1, \
        { 0 }, \
        0 \
    }; \
    addFilter(w, name, f); \
    struct system s = { \
        .name = name, \
        .filters = { name }, \
        .filtersLength = 1, \
        .kind = SYSTEM_C, \
        .callback = fn \
    }; \
    addEventSystem(w, ev, s); \
} while (0); \

struct world createWorld();
void destroyWorld(struct world *world);

void createComponent(struct world *world, const char *component, unsigned int componentSize);
void registerComponentField(struct world *world, componentId component, const char *name, const char *type, unsigned int offset, unsigned int count);

void addComponent(struct world *world, entityId entity, componentId component);
void *getComponent(struct world *world, entityId entity, componentId component);
void *getComponentsFromTable(struct world *world, tableId table, componentId component, unsigned int *componentsLength);
unsigned int getAllTablesWithComponents(struct world *world, componentId *components, unsigned int componentsLength, tableId *tables, unsigned int tablesLength);
void removeComponent(struct world *world, entityId entity, componentId component);

void addSingletonComponent(struct world *world, componentId component);
void *getSingletonComponent(struct world *world, componentId component);
void removeSingletonComponent(struct world *world, componentId component);

entityId createEntity(struct world *world, const char *name);
void deleteEntity(struct world *world, entityId id);
entityId searchForEntity(struct world *world, tableId table, unsigned int position);

void addPhaseSystem(struct world *world, enum systemPhase phase, struct system system);
void removePhaseSystem(struct world *world, enum systemPhase phase, const char *name);
void addEventSystem(struct world *world, enum systemEvent event, struct system system);

void addFilter(struct world *world, const char *name, struct filter filter);
void removeFilter(struct world *world, const char *name);
struct filter *getFilter(struct world *world, const char *name);

void runWorldPhase(struct world *world, enum systemPhase phase, float dt);
void printWorld(struct world *world);

#endif
