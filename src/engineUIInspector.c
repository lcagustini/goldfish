#include "engineUIInternal.h"

#include <goldfish/global.h>
#include <ecs/components.h>

#include <math.h>
#include <math/float.h>
#include <stdio.h>
#include <string.h>

static bool fieldTypeEditable(enum componentFieldType type) {
    switch (type) {
        case COMPONENT_FIELD_BOOL:
        case COMPONENT_FIELD_INT:
        case COMPONENT_FIELD_FLOAT:
        case COMPONENT_FIELD_DOUBLE:
        case COMPONENT_FIELD_VEC2:
        case COMPONENT_FIELD_VEC3:
        case COMPONENT_FIELD_QUAT:
        case COMPONENT_FIELD_ENTITY:
            return true;
        default:
            return false;
    }
}

static bool entityInParentChain(struct world *world, entityId entity, entityId candidate) {
    if (candidate == entity) return true;

    struct transformComponent *transform = GET_COMPONENT(world, candidate, transformComponent);
    while (transform != NULL && transform->parent != NULL) {
        if (transform->parent == entity) return true;
        transform = GET_COMPONENT(world, transform->parent, transformComponent);
    }
    return false;
}

static void drawEntityField(struct world *world, entityId owner, const char *label, entityId *value) {
    entityId current = *value;

    if (igBeginCombo(label, current != NULL ? current : "(none)", 0)) {
        if (igSelectable_Bool("(none)", current == NULL, 0, (ImVec2) { 0, 0 })) {
            *value = NULL;
        }

        struct entity *entities = world->entities.buffer;
        for (unsigned int i = 0; i < world->entities.bufferCount; i++) {
            if (!world->entities.valids[i]) continue;

            entityId candidate = entities[i].name;
            if (entityInParentChain(world, owner, candidate)) continue;

            if (igSelectable_Bool(candidate, candidate == current, 0, (ImVec2) { 0, 0 })) {
                *value = candidate;
            }
        }

        igEndCombo();
    }
}

// Quat fields are rotations. Show them as Euler degrees so a drag stays a
// rotation instead of four independent floats. The cache keeps the displayed
// angles stable while a drag crosses the pitch singularity.
struct quatEditState {
    struct quat *field;
    struct quat quat;
    struct vec3 euler;
};

static struct quatEditState quatEditState;

static struct quat normalizeQuat(struct quat q) {
    float lengthSquared = q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w;
    if (lengthSquared <= 0.0f) return (struct quat) { 0, 0, 0, 1 };
    if (fabsf(lengthSquared - 1.0f) < 1e-6f) return q;

    float inverseLength = 1.0f / sqrtf(lengthSquared);
    q.x *= inverseLength;
    q.y *= inverseLength;
    q.z *= inverseLength;
    q.w *= inverseLength;
    return q;
}

static void drawQuatField(const char *label, struct quat *value) {
    struct quat current = normalizeQuat(*value);

    struct vec3 euler;
    if (quatEditState.field == value && memcmp(&quatEditState.quat, &current, sizeof(current)) == 0) {
        euler = quatEditState.euler;
    }
    else {
        euler = quatToEuler(current);
        euler = vectorScale(180.0f / (float)M_PI, euler);
    }

    char title[160];
    snprintf(title, sizeof(title), "%s (deg)", label);

    if (igDragFloat3(title, &euler.x, 0.5f, -180.0f, 180.0f, "%.1f", 0)) {
        struct vec3 radians = vectorScale((float)M_PI / 180.0f, euler);
        *value = eulerToQuat(radians);

        quatEditState.field = value;
        quatEditState.quat = normalizeQuat(*value);
        quatEditState.euler = euler;
    }
}

static void drawFieldValue(struct world *world, entityId owner, const char *label, enum componentFieldType type, void *value) {
    switch (type) {
        case COMPONENT_FIELD_BOOL:
            igCheckbox(label, value);
            break;
        case COMPONENT_FIELD_INT:
            igDragScalar(label, ImGuiDataType_S32, value, 1.0f, NULL, NULL, "%d", 0);
            break;
        case COMPONENT_FIELD_UINT:
            igText("%s: %u", label, *(unsigned int *)value);
            break;
        case COMPONENT_FIELD_FLOAT:
            igDragScalar(label, ImGuiDataType_Float, value, 0.01f, NULL, NULL, "%.3f", 0);
            break;
        case COMPONENT_FIELD_DOUBLE:
            igDragScalar(label, ImGuiDataType_Double, value, 0.01f, NULL, NULL, "%.5f", 0);
            break;
        case COMPONENT_FIELD_VEC2:
            igDragFloat2(label, value, 0.01f, 0.0f, 0.0f, "%.3f", 0);
            break;
        case COMPONENT_FIELD_VEC3:
            igDragFloat3(label, value, 0.01f, 0.0f, 0.0f, "%.3f", 0);
            break;
        case COMPONENT_FIELD_QUAT:
            drawQuatField(label, value);
            break;
        case COMPONENT_FIELD_MAT4: {
            char title[160];
            snprintf(title, sizeof(title), "%s (matrix)", label);
            if (igTreeNode_Str(title)) {
                union mat4 *matrix = value;
                for (int row = 0; row < 4; row++) {
                    igText("%.3f %.3f %.3f %.3f", matrix->mat[row][0], matrix->mat[row][1], matrix->mat[row][2], matrix->mat[row][3]);
                }
                igTreePop();
            }
            break;
        }
        case COMPONENT_FIELD_ENTITY:
            drawEntityField(world, owner, label, value);
            break;
        case COMPONENT_FIELD_POINTER:
            igText("%s: %p", label, *(void **)value);
            break;
        case COMPONENT_FIELD_OPAQUE:
        default:
            igTextDisabled("%s (opaque)", label);
            break;
    }
}

static void drawComponentField(struct world *world, entityId entity, void *data, struct componentField *field) {
    void *values = (char *)data + field->offset;

    igPushID_Str(field->name);

    if (field->count > 1) {
        if (field->count <= 16 && fieldTypeEditable(field->type)) {
            for (unsigned int i = 0; i < field->count; i++) {
                char label[160];
                snprintf(label, sizeof(label), "%s[%u]", field->name, i);

                igPushID_Int((int)i);
                drawFieldValue(world, entity, label, field->type, (char *)values + i * field->elementSize);
                igPopID();
            }
        }
        else {
            igTextDisabled("%s: %u elements, read-only", field->name, field->count);
        }
    }
    else {
        drawFieldValue(world, entity, field->name, field->type, values);
    }

    igPopID();
}

static const char *drawAddComponent(struct world *world, entityId entity) {
    const char *chosen = NULL;

    if (igBeginCombo("Add component", "Select...", 0)) {
        struct component *components = world->components.buffer;
        for (unsigned int i = 0; i < world->components.bufferCount; i++) {
            if (!world->components.valids[i]) continue;

            const char *name = components[i].name;
            if (getComponent(world, entity, (componentId)name) != NULL) continue;

            if (igSelectable_Bool(name, false, 0, (ImVec2) { 0, 0 })) {
                chosen = name;
            }
        }
        igEndCombo();
    }

    return chosen;
}

void drawInspector(struct world *world) {
    if (!guiState.inspectorWindowOpened) return;

    if (!entityAlive(world, guiState.selectedEntity)) {
        guiState.selectedEntity[0] = '\0';
    }

    if (igBegin("Inspector", &guiState.inspectorWindowOpened, ImGuiWindowFlags_None)) {
        if (guiState.selectedEntity[0] == '\0') {
            igTextDisabled("Select an entity in the Entities window.");
        }
        else {
            igText("%s", guiState.selectedEntity);
            igSeparator();

            struct entity *entity = hashtableGet(&world->entities, guiState.selectedEntity);
            entityId selected = entity != NULL ? entity->name : NULL;
            const char *pendingRemove = NULL;
            const char *pendingAdd = NULL;

            if (entity != NULL && entity->table != INVALID_POSITION) {
                struct table *table = dynarrayGet(&world->tables, entity->table);

                for (int i = 0; i < table->recordsLength; i++) {
                    const char *componentName = table->records[i].componentType;
                    struct component *component = hashtableGet(&world->components, componentName);
                    void *data = getComponent(world, selected, (componentId)componentName);

                    if (data == NULL) continue;

                    igPushID_Str(componentName);

                    if (igTreeNodeEx_Str(componentName, ImGuiTreeNodeFlags_DefaultOpen)) {
                        if (component == NULL || component->fieldsLength == 0) {
                            igTextDisabled("%u bytes, no field metadata", component != NULL ? component->size : 0);
                        }
                        else {
                            for (unsigned int field = 0; field < component->fieldsLength; field++) {
                                drawComponentField(world, selected, data, &component->fields[field]);
                            }
                        }

                        if (igSmallButton("Remove")) {
                            pendingRemove = componentName;
                        }

                        igTreePop();
                    }

                    igPopID();
                }
            }
            else {
                igTextDisabled("No components.");
            }

            igSeparator();
            pendingAdd = drawAddComponent(world, selected);

            if (pendingRemove != NULL) {
                removeComponent(world, selected, (componentId)pendingRemove);
            }
            if (pendingAdd != NULL) {
                addComponent(world, selected, (componentId)pendingAdd);
            }
        }
    }
    igEnd();
}
