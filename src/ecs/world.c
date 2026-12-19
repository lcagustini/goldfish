#include <ecs/world.h>

#include <ecs/components.h>
#include <ecs/physics.h>
#include <ecs/systems.h>

#include <goldfish/print.h>

#include <string.h>
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>

struct world createWorld() {
    struct world world = {0};

    world.tables = DYNARRAY_CREATE(MAX_ARCHETYPE_COUNT, struct table);

    world.filters = HASHTABLE_CREATE(MAX_SYSTEM_COUNT, struct filter);
    world.components = HASHTABLE_CREATE(MAX_COMPONENT_COUNT, struct component);
    world.entities = HASHTABLE_CREATE(MAX_ENTITY_COUNT, struct entity);

    world.singletonEntity = createEntity(&world, "Singleton");

    for (int i = 0; i < SYSTEM_PHASE_MAX; i++) world.phaseSystems[i] = DYNARRAY_CREATE(MAX_SYSTEM_COUNT, struct system);
    for (int i = 0; i < SYSTEM_EVENT_MAX; i++) world.eventSystems[i] = DYNARRAY_CREATE(MAX_SYSTEM_COUNT, struct system);

    // Native bootstrap: native components and the native event systems that
    // maintain them. Game components, filters and phase systems come from scripts.
    CREATE_COMPONENT(&world, transformComponent);
    CREATE_COMPONENT(&world, cameraComponent);
    CREATE_COMPONENT(&world, modelComponent);
    CREATE_COMPONENT(&world, dirLightComponent);
    CREATE_COMPONENT(&world, spotLightComponent);
    CREATE_COMPONENT(&world, pointLightComponent);
    CREATE_COMPONENT(&world, skyboxComponent);
    CREATE_COMPONENT(&world, rendererDataComponent);
    CREATE_COMPONENT(&world, inputComponent);
    CREATE_COMPONENT(&world, rigidBodyComponent);
    CREATE_COMPONENT(&world, colliderComponent);
    CREATE_COMPONENT(&world, physicsComponent);

    ADD_EVENT_SYSTEM(&world, SYSTEM_ON_COMPONENT_ADD, setupTransform, GET_COMPONENT_ID(transformComponent));
    ADD_EVENT_SYSTEM(&world, SYSTEM_ON_COMPONENT_ADD, setupCamera, GET_COMPONENT_ID(cameraComponent));
    ADD_EVENT_SYSTEM(&world, SYSTEM_ON_COMPONENT_ADD, setupRigidBody, GET_COMPONENT_ID(rigidBodyComponent));
    ADD_EVENT_SYSTEM(&world, SYSTEM_ON_COMPONENT_ADD, setupCollider, GET_COMPONENT_ID(colliderComponent));
    ADD_EVENT_SYSTEM(&world, SYSTEM_ON_COMPONENT_ADD, setupPhysicsComponent, GET_COMPONENT_ID(physicsComponent));

    ADD_EVENT_SYSTEM(&world, SYSTEM_ON_COMPONENT_REMOVE, removeTransform, GET_COMPONENT_ID(transformComponent));
    ADD_EVENT_SYSTEM(&world, SYSTEM_ON_COMPONENT_REMOVE, removeRigidBody, GET_COMPONENT_ID(rigidBodyComponent));
    ADD_EVENT_SYSTEM(&world, SYSTEM_ON_COMPONENT_REMOVE, removeCollider, GET_COMPONENT_ID(colliderComponent));
    ADD_EVENT_SYSTEM(&world, SYSTEM_ON_COMPONENT_REMOVE, removePhysicsComponent, GET_COMPONENT_ID(physicsComponent));

    return world;
}

void destroyWorld(struct world *world) {
    physicsDestroyECS(world);

    for (int i = 0; i < world->tables.bufferCount; i++) {
        struct table *table = dynarrayGet(&world->tables, i);

        for (int j = 0; j < table->recordsLength; j++) {
            free(table->records[j].components);
        }
        free(table->records);
    }

    hashtableDestroy(&world->components);
}

void createComponent(struct world *world, const char *component, unsigned int componentSize) {
    struct component newComponent = {
        .name = component,
        .size = componentSize,
    };

    return hashtableSet(&world->components, component, &newComponent);
}

// Field type names come from the Lua declarations and the generated C metadata.
static enum componentFieldType componentFieldTypeFromName(const char *type, unsigned int *size) {
    if (strcmp(type, "bool") == 0) { *size = sizeof(bool); return COMPONENT_FIELD_BOOL; }
    if (strcmp(type, "int") == 0 || strcmp(type, "int32_t") == 0) { *size = sizeof(int); return COMPONENT_FIELD_INT; }
    if (strcmp(type, "unsigned int") == 0 || strcmp(type, "unsigned") == 0 || strcmp(type, "uint32_t") == 0) { *size = sizeof(unsigned int); return COMPONENT_FIELD_UINT; }
    if (strcmp(type, "framebufferId") == 0) { *size = sizeof(framebufferId); return COMPONENT_FIELD_UINT; }
    if (strcmp(type, "float") == 0) { *size = sizeof(float); return COMPONENT_FIELD_FLOAT; }
    if (strcmp(type, "double") == 0) { *size = sizeof(double); return COMPONENT_FIELD_DOUBLE; }
    if (strcmp(type, "vec2") == 0 || strcmp(type, "struct vec2") == 0) { *size = sizeof(struct vec2); return COMPONENT_FIELD_VEC2; }
    if (strcmp(type, "vec3") == 0 || strcmp(type, "struct vec3") == 0) { *size = sizeof(struct vec3); return COMPONENT_FIELD_VEC3; }
    if (strcmp(type, "quat") == 0 || strcmp(type, "struct quat") == 0) { *size = sizeof(struct quat); return COMPONENT_FIELD_QUAT; }
    if (strcmp(type, "mat4") == 0 || strcmp(type, "struct mat4") == 0 || strcmp(type, "union mat4") == 0) { *size = sizeof(union mat4); return COMPONENT_FIELD_MAT4; }
    if (strcmp(type, "entityId") == 0) { *size = sizeof(entityId); return COMPONENT_FIELD_ENTITY; }
    if (strstr(type, "*") != NULL) { *size = sizeof(void *); return COMPONENT_FIELD_POINTER; }

    *size = 0;
    return COMPONENT_FIELD_OPAQUE;
}

void registerComponentField(struct world *world, componentId component, const char *name, const char *type, unsigned int offset, unsigned int count) {
    struct component *entry = hashtableGet(&world->components, component);
    if (entry == NULL) return;

    if (entry->fieldsLength >= MAX_COMPONENT_FIELDS) {
        print("[components] %s: field limit reached, skip %s\n", component, name);
        return;
    }

    struct componentField *field = &entry->fields[entry->fieldsLength++];
    field->name = name;
    field->offset = offset;
    field->count = count == 0 ? 1 : count;
    field->type = componentFieldTypeFromName(type, &field->elementSize);
}

unsigned int getAllTablesWithComponents(struct world *world, componentId *components, unsigned int componentsLength, tableId *tables, unsigned int tablesLength) {
    int l = 0;
    for (int j = 0; j < world->tables.bufferCount; j++) {
        struct table *table = dynarrayGet(&world->tables, j);

        if (table->recordsLength < componentsLength) continue;
        if (table->componentsLength == 0) continue;

        int hits = 0;
        for (int k = 0; k < componentsLength; k++) {
            for (int i = 0; i < table->recordsLength; i++) {
                hits += strcmp(table->records[i].componentType, components[k]) == 0;
            }
        }
        if (hits == componentsLength) {
            tables[l] = j;
            l++;
            if (l == tablesLength) return l;
        }
    }
    return l;
}

static tableId getTableForComponents(struct world *world, componentId *components, unsigned int componentsLength) {
    for (int j = 0; j < world->tables.bufferCount; j++) {
        struct table *table = dynarrayGet(&world->tables, j);

        if (table->recordsLength != componentsLength) continue;

        int hits = 0;
        for (int k = 0; k < componentsLength; k++) {
            for (int i = 0; i < componentsLength; i++) {
                hits += strcmp(table->records[i].componentType, components[k]) == 0;
            }
        }
        if (hits == componentsLength) return j;
    }

    struct table newTable = {0};
    newTable.records = malloc(componentsLength * sizeof(struct record));
    newTable.recordsLength = componentsLength;
    newTable.componentsLength = 0;

    for (int i = 0; i < componentsLength; i++) {
        newTable.records[i].componentType = components[i];
        newTable.records[i].components = calloc(MAX_ENTITY_COUNT, COMPONENT_SIZE(world, components[i]));
    }

    dynarrayAdd(&world->tables, &newTable);

    return world->tables.bufferCount - 1;
}

static struct entity addEntityToTable(struct world *world, tableId table, struct entity *entity) {
    struct table *t = dynarrayGet(&world->tables, table);

    struct entity e = {
        entity->name,
        table,
        t->componentsLength
    };

    t->componentsLength++;

    return e;
}

static void removeEntityFromTable(struct world *world, struct entity *entity) {
    struct table *t = dynarrayGet(&world->tables, entity->table);

    for (int j = 0; j < t->recordsLength; j++) {
        unsigned int size = COMPONENT_SIZE(world, t->records[j].componentType);
        for (int i = entity->position; i < t->componentsLength - 1; i++) {
            memcpy(t->records[j].components + (i * size), t->records[j].components + ((i + 1) * size), size);
        }
    }

    struct entity *entities = world->entities.buffer;
    for (int i = 0; i < world->entities.bufferCount; i++) {
        if (!world->entities.valids[i]) continue;

        if (entities[i].table == entity->table && entities[i].position > entity->position) {
            entities[i].position--;
        }
    }

    t->componentsLength--;
}

// Assumes tableTo exists already
static struct entity copyEntityBetweenTables(struct world *world, struct entity *entity, tableId tableTo) {
    tableId tableFrom = entity->table;
    struct table *tFrom = dynarrayGet(&world->tables, tableFrom);
    struct table *tTo = dynarrayGet(&world->tables, tableTo);

    unsigned int len = tTo->componentsLength;

    for (int j = 0; j < tFrom->recordsLength; j++) {
        for (int i = 0; i < tTo->recordsLength; i++) {
            if (strcmp(tFrom->records[j].componentType, tTo->records[i].componentType) == 0) {
                unsigned int size = COMPONENT_SIZE(world, tTo->records[i].componentType);
                memcpy(tTo->records[i].components + (len * size), tFrom->records[j].components + (entity->position * size), size);
                break;
            }
        }
    }

    struct entity e = {
        entity->name,
        tableTo,
        len
    };

    tTo->componentsLength++;

    return e;
}

static void updateFilter(struct world *world, filterId filterToUpdate) {
    struct filter *filter = hashtableGet(&world->filters, filterToUpdate);
    filter->resultsLength = getAllTablesWithComponents(world, filter->components, filter->componentsLength, filter->results, MAX_ARCHETYPE_COUNT);
}

static void updateAllPhaseFilters(struct world *world) {
    for (int j = 0; j < SYSTEM_PHASE_MAX; j++) {
        for (int i = 0; i < world->phaseSystems[j].bufferCount; i++) {
            struct system *system = dynarrayGet(&world->phaseSystems[j], i);

            for (int k = 0; k < system->filtersLength; k++) {
                updateFilter(world, system->filters[k]);
            }
        }
    }
}

static void dispatchComponentEvent(struct world *world, enum systemEvent event, entityId entity, componentId component) {
    if (event < 0 || event >= SYSTEM_EVENT_MAX) return;

    for (int i = 0; i < world->eventSystems[event].bufferCount; i++) {
        struct system *system = dynarrayGet(&world->eventSystems[event], i);
        struct filter *filter = hashtableGet(&world->filters, system->filters[0]);

        if (filter == NULL || filter->componentsLength == 0) continue;
        if (strcmp(filter->components[0], component) != 0) continue;

        struct systemRunData data = {
            world,
            { { .entity = entity } },
            1,
            system,
            0
        };

        system->callback(data);
    }
}

void addComponent(struct world *world, entityId entity, componentId component) {
    struct entity *e = hashtableGet(&world->entities, entity);

    if (e->table == INVALID_POSITION) {
        tableId t = getTableForComponents(world, &component, 1);
        struct entity newEntity = addEntityToTable(world, t, e);
        hashtableSet(&world->entities, entity, &newEntity);
    }
    else {
        struct table *table = dynarrayGet(&world->tables, e->table);
        componentId components[MAX_COMPONENT_COUNT];
        for (int i = 0; i < table->recordsLength; i++) {
            components[i] = table->records[i].componentType;
        }
        components[table->recordsLength] = component;
        tableId t = getTableForComponents(world, components, table->recordsLength + 1);
        struct entity newEntity = copyEntityBetweenTables(world, e, t);
        removeEntityFromTable(world, e);
        hashtableSet(&world->entities, entity, &newEntity);
    }

    updateAllPhaseFilters(world);
    dispatchComponentEvent(world, SYSTEM_ON_COMPONENT_ADD, entity, component);
}

void *getComponent(struct world *world, entityId entity, componentId component) {
    if (entity == NULL) return NULL;

    struct entity *e = hashtableGet(&world->entities, entity);
    if (e == NULL || e->table == INVALID_POSITION) return NULL;
    struct table *table = dynarrayGet(&world->tables, e->table);

    for (int i = 0; i < table->recordsLength; i++) {
        if (strcmp(table->records[i].componentType, component) == 0) {
            return table->records[i].components + (e->position * COMPONENT_SIZE(world, component));
        }
    }

    return NULL;
}

void *getComponentsFromTable(struct world *world, tableId table, componentId component, unsigned int *componentsLength) {
    struct table *t = dynarrayGet(&world->tables, table);

    for (int i = 0; i < t->recordsLength; i++) {
        if (strcmp(t->records[i].componentType, component) == 0) {
            if (componentsLength != NULL) *componentsLength = t->componentsLength;
            return t->records[i].components;
        }
    }

    if (componentsLength != NULL) *componentsLength = 0;
    return NULL;
}

void removeComponent(struct world *world, entityId entity, componentId component) {
    struct entity *e = hashtableGet(&world->entities, entity);
    if (e == NULL || e->table == INVALID_POSITION) return;

    struct table *table = dynarrayGet(&world->tables, e->table);
    bool found = false;
    for (int i = 0; i < table->recordsLength; i++) {
        if (strcmp(table->records[i].componentType, component) == 0) {
            found = true;
            break;
        }
    }
    if (!found) return;

    dispatchComponentEvent(world, SYSTEM_ON_COMPONENT_REMOVE, entity, component);

    componentId components[MAX_COMPONENT_COUNT];
    int count = 0;
    for (int i = 0; i < table->recordsLength; i++) {
        if (strcmp(table->records[i].componentType, component) == 0) continue;
        components[count++] = table->records[i].componentType;
    }

    tableId t = getTableForComponents(world, components, (unsigned int)count);
    struct entity newEntity = copyEntityBetweenTables(world, e, t);
    removeEntityFromTable(world, e);
    hashtableSet(&world->entities, entity, &newEntity);

    updateAllPhaseFilters(world);
}

void addSingletonComponent(struct world *world, componentId component) {
    addComponent(world, world->singletonEntity, component);
}

void *getSingletonComponent(struct world *world, componentId component) {
    return getComponent(world, world->singletonEntity, component);
}

void removeSingletonComponent(struct world *world, componentId component) {
    removeComponent(world, world->singletonEntity, component);
}

entityId createEntity(struct world *world, const char *name) {
    struct entity e = {
        malloc((strlen(name) + 50) * sizeof(char)),
        INVALID_POSITION,
        INVALID_POSITION
    };
    sprintf(e.name, "(%d) %s", world->entities.validCount, name);

    hashtableSet(&world->entities, e.name, &e);

    return e.name;
}

void deleteEntity(struct world *world, entityId id) {
    struct entity *e = hashtableGet(&world->entities, id);
    if (e == NULL) return;

    if (e->table != INVALID_POSITION) {
        struct table *table = dynarrayGet(&world->tables, e->table);
        for (int i = 0; i < table->recordsLength; i++) {
            dispatchComponentEvent(world, SYSTEM_ON_COMPONENT_REMOVE, id, table->records[i].componentType);
        }
        removeEntityFromTable(world, e);
        updateAllPhaseFilters(world);
    }

    char *name = e->name;
    hashtableRemove(&world->entities, id);
    free(name);
}

entityId searchForEntity(struct world *world, tableId table, unsigned int position) {
    struct entity *entities = world->entities.buffer;
    for (int i = 0; i < world->entities.bufferCount; i++) {
        if (entities[i].table == table && entities[i].position == position) return world->entities.keys[i];
    }
    return NULL;
}

void addPhaseSystem(struct world *world, enum systemPhase phase, struct system system) {
    dynarrayAdd(&world->phaseSystems[phase], &system);
    for (int k = 0; k < system.filtersLength; k++) {
        updateFilter(world, system.filters[k]);
    }
}

void addEventSystem(struct world *world, enum systemEvent event, struct system system) {
    dynarrayAdd(&world->eventSystems[event], &system);
    for (int k = 0; k < system.filtersLength; k++) {
        updateFilter(world, system.filters[k]);
    }
}

void addFilter(struct world *world, const char *name, struct filter filter) {
    hashtableSet(&world->filters, name, &filter);
}

void removeFilter(struct world *world, const char *name) {
    hashtableRemove(&world->filters, name);
}

void removePhaseSystem(struct world *world, enum systemPhase phase, const char *name) {
    struct dynarray *systems = &world->phaseSystems[phase];
    for (unsigned int i = 0; i < systems->bufferCount; i++) {
        struct system *system = dynarrayGet(systems, i);
        if (strcmp(system->name, name) == 0) {
            dynarrayRemove(systems, i);
            return;
        }
    }
}

struct filter *getFilter(struct world *world, const char *name) {
    return hashtableGet(&world->filters, name);
}

void runWorldPhase(struct world *world, enum systemPhase phase, float dt) {
    for (int i = 0; i < world->phaseSystems[phase].bufferCount; i++) {
        struct system *system = dynarrayGet(&world->phaseSystems[phase], i);

        int runTimes = 1;
        for (int k = 0; k < system->filtersLength; k++) {
            struct filter *filter = hashtableGet(&world->filters, system->filters[k]);
            runTimes *= filter->resultsLength;
        }

        if (runTimes == 0) continue;

        struct systemRunData *runDatas = malloc(runTimes * sizeof(struct systemRunData));

        int incrementAt = runTimes;
        for (int j = 0; j < system->filtersLength; j++) {
            struct filter *filter = hashtableGet(&world->filters, system->filters[j]);

            incrementAt /= filter->resultsLength;

            for (int k = 0; k < runTimes; k++) {
                runDatas[k].filterResults[j] = (union genericId) { .table = filter->results[(k / incrementAt) % filter->resultsLength] };
            }
        }

        for (int k = 0; k < runTimes; k++) {
            runDatas[k].world = world;
            runDatas[k].filterResultsLength = system->filtersLength;
            runDatas[k].system = system;
            runDatas[k].dt = dt;

            system->callback(runDatas[k]);
        }

        free(runDatas);
    }
}

void printWorld(struct world *world) {
    print("[ECS World]\n");

    print("[ECS Systems]\n");
    for (int j = 0; j < SYSTEM_PHASE_MAX; j++) {
        for (int i = 0; i < world->phaseSystems[j].bufferCount; i++) {
            struct system *system = dynarrayGet(&world->phaseSystems[j], i);

            print("(name: %s) (phase: %d) ", system->name, j);

            for (int l = 0; l < system->filtersLength; l++) {
                struct filter *filter = hashtableGet(&world->filters, system->filters[l]);

                print("(components [%d]:", l);
                for (int k = 0; k < filter->componentsLength; k++) {
                    print(" %s,", filter->components[k]);
                }
                print("\b)");
            }
            print("\n");
        }
    }
    print("\n");

    print("[ECS Entities (%d)]\n", world->entities.validCount);
    struct entity *entities = world->entities.buffer;
    for (int i = 0; i < world->entities.bufferCount; i++) {
        if (!world->entities.valids[i]) continue;

        print("(name: %s) (table: %u) (row: %u)\n", entities[i].name, entities[i].table, entities[i].position);
    }
    print("\n");

    print("[ECS Components (%d)]\n", world->components.validCount);
    struct component *components = world->components.buffer;
    for (int i = 0; i < world->components.bufferCount; i++) {
        if (!world->components.valids[i]) continue;

        print("(name: %s) (key: %s) (size: %u)\n", components[i].name, world->components.keys[i], components[i].size);
    }
    print("\n");

    print("[ECS Tables]\n");
    for (int i = 0; i < world->tables.bufferCount; i++) {
        struct table *table = dynarrayGet(&world->tables, i);
        print("(id: %d) (records: %u) (rows: %u)\n", i, table->recordsLength, table->componentsLength);
        for (int j = 0; j < table->recordsLength; j++) {
            print("(component: %s -> 0x%p)\n", table->records[j].componentType, table->records[j].components);
        }
        print("\n");
    }
}
