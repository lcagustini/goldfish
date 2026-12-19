#include "engineUIInternal.h"

#include <goldfish/global.h>
#include <goldfish/print.h>
#include <ecs/components.h>
#include <render/shader.h>

#include <stdio.h>
#include <string.h>

static const char *systemEventName(enum systemEvent event) {
    switch (event) {
        case SYSTEM_ON_COMPONENT_ADD:
            return "Component Add";
        default:
            return "";
    }
}

static const char *systemPhaseName(enum systemPhase phase) {
    switch (phase) {
        case SYSTEM_ON_PRE_UPDATE:
            return "Pre Update";
        case SYSTEM_ON_UPDATE:
            return "Update";
        case SYSTEM_ON_LATE_UPDATE:
            return "Late Update";
        case SYSTEM_ON_POST_UPDATE:
            return "Post Update";
        case SYSTEM_ON_RENDER_SORT:
            return "Render Sort";
        case SYSTEM_ON_RENDER_SHADOW:
            return "Render Shadow";
        case SYSTEM_ON_RENDER_SETUP:
            return "Render Setup";
        case SYSTEM_ON_RENDER_OPAQUE:
            return "Render Opaque";
        case SYSTEM_ON_RENDER_SKYBOX:
            return "Render Skybox";
        case SYSTEM_ON_RENDER_TRANSPARENT:
            return "Render Transparent";
        case SYSTEM_ON_RENDER_FINISH:
            return "Render Finish";
        default:
            return "";
    }
}

static const char *componentFieldTypeName(enum componentFieldType type) {
    switch (type) {
        case COMPONENT_FIELD_BOOL: return "bool";
        case COMPONENT_FIELD_INT: return "int";
        case COMPONENT_FIELD_UINT: return "uint";
        case COMPONENT_FIELD_FLOAT: return "float";
        case COMPONENT_FIELD_DOUBLE: return "double";
        case COMPONENT_FIELD_VEC2: return "vec2";
        case COMPONENT_FIELD_VEC3: return "vec3";
        case COMPONENT_FIELD_QUAT: return "quat";
        case COMPONENT_FIELD_MAT4: return "mat4";
        case COMPONENT_FIELD_ENTITY: return "entity";
        case COMPONENT_FIELD_POINTER: return "pointer";
        case COMPONENT_FIELD_OPAQUE: return "opaque";
        default: return "unknown";
    }
}

void drawRendererData(struct world *world) {
    if (guiState.rendererDataOpened) {
        if (igBegin("Renderer Data", &guiState.rendererDataOpened, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_AlwaysAutoResize)) {
            struct filter *filter = getFilter(world, "rendererDataFilter");

            for (int i = 0; i < filter->resultsLength; i++) {
                unsigned int rendererDatasLength;
                struct rendererDataComponent *rendererDatas = getComponentsFromTable(world, filter->results[i], GET_COMPONENT_ID(rendererDataComponent), &rendererDatasLength);

                for (int j = 0; j < rendererDatasLength; j++) {
                    struct rendererDataComponent *renderer = &rendererDatas[j];

                    char rendererName[30] = { 0 };
                    sprintf(rendererName, "%d %d (%u)", i, j, renderer->target);

                    if (igTreeNode_Str(rendererName)) {
                        if (igTreeNode_Str("Opaques")) {
                            for (int k = 0; k < renderer->opaqueMeshesLength; k++) {
                                struct meshRenderData *meshData = &renderer->opaqueMeshes[k];

                                char meshName[100] = { 0 };
                                sprintf(meshName, "shader: %u - VAO: %u - indices: %u\n", meshData->shader.program, meshData->VAO, meshData->indicesLength);

                                if (igTreeNode_Str(meshName)) {
                                    if (igTreeNode_Str("Uniforms")) {
                                        for (int l = 0; l < meshData->uniformsLength; l++) {
                                            struct uniformRenderData *uniformData = &meshData->uniforms[l];
                                            igText("uniform (type: %d) (loc: %u) (count: %u) (data: %p)", uniformData->type, uniformData->location, uniformData->count, uniformData->data);
                                        }
                                        igTreePop();
                                    }
                                    if (igTreeNode_Str("Textures")) {
                                        for (int l = 0; l < meshData->texturesLength; l++) {
                                            struct textureRenderData *textureData = &meshData->textures[l];
                                            igText("texture (type: %d) (slot: %u) (buffer: %u)\n", textureData->type, textureData->slot, textureData->buffer);
                                        }
                                        igTreePop();
                                    }
                                    igTreePop();
                                }
                            }
                            igTreePop();
                        }
                        if (igTreeNode_Str("Transparents")) {
                            for (int k = 0; k < renderer->transparentMeshesLength; k++) {
                                struct meshRenderData *meshData = &renderer->transparentMeshes[k];

                                char meshName[100] = { 0 };
                                sprintf(meshName, "shader: %u - VAO: %u - indices: %u\n", meshData->shader.program, meshData->VAO, meshData->indicesLength);

                                if (igTreeNode_Str(meshName)) {
                                    if (igTreeNode_Str("Uniforms")) {
                                        for (int l = 0; l < meshData->uniformsLength; l++) {
                                            struct uniformRenderData *uniformData = &meshData->uniforms[l];
                                            igText("uniform (type: %d) (loc: %u) (count: %u) (data: %p)", uniformData->type, uniformData->location, uniformData->count, uniformData->data);
                                        }
                                        igTreePop();
                                    }
                                    if (igTreeNode_Str("Textures")) {
                                        for (int l = 0; l < meshData->texturesLength; l++) {
                                            struct textureRenderData *textureData = &meshData->textures[l];
                                            igText("texture (type: %d) (slot: %u) (buffer: %u)\n", textureData->type, textureData->slot, textureData->buffer);
                                        }
                                        igTreePop();
                                    }
                                    igTreePop();
                                }
                            }
                            igTreePop();
                        }
                        igTreePop();
                    }
                }
            }
        }
        igEnd();
    }
}

void drawSystems(struct world *world) {
    if (guiState.systemsWindowOpened) {
        if (igBegin("Systems", &guiState.systemsWindowOpened, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_AlwaysAutoResize)) {
            for (int j = 0; j < SYSTEM_PHASE_MAX; j++) {
                if (world->phaseSystems[j].bufferCount == 0) continue;

                if (igTreeNode_Str(systemPhaseName(j))) {
                    for (int i = 0; i < world->phaseSystems[j].bufferCount; i++) {
                        struct system *system = dynarrayGet(&world->phaseSystems[j], i);

                        if (igTreeNode_Str(system->name)) {
                            for (int l = 0; l < system->filtersLength; l++) {
                                struct filter *filter = hashtableGet(&world->filters, system->filters[l]);

                                char filterName[10] = { 0 };
                                sprintf(filterName, "%d", l);

                                if (igTreeNode_Str(filterName)) {
                                    for (int k = 0; k < filter->componentsLength; k++) {
                                        igText(filter->components[k]);
                                    }
                                    igTreePop();
                                }
                            }
                            igTreePop();
                        }
                    }
                    igTreePop();
                }
            }

            igSeparator();

            for (int j = 0; j < SYSTEM_EVENT_MAX; j++) {
                if (world->eventSystems[j].bufferCount == 0) continue;

                if (igTreeNode_Str(systemEventName(j))) {
                    for (int i = 0; i < world->eventSystems[j].bufferCount; i++) {
                        struct system *system = dynarrayGet(&world->eventSystems[j], i);

                        if (igTreeNode_Str(system->name)) {
                            for (int l = 0; l < system->filtersLength; l++) {
                                struct filter *filter = hashtableGet(&world->filters, system->filters[l]);

                                char filterName[10] = { 0 };
                                sprintf(filterName, "%d", l);

                                if (igTreeNode_Str(filterName)) {
                                    for (int k = 0; k < filter->componentsLength; k++) {
                                        igText(filter->components[k]);
                                    }
                                    igTreePop();
                                }
                            }
                            igTreePop();
                        }
                    }
                    igTreePop();
                }
            }
        }
        igEnd();
    }
}

void drawComponents(struct world *world) {
    if (guiState.componentsWindowOpened) {
        if (igBegin("Components", &guiState.componentsWindowOpened, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_AlwaysAutoResize)) {
            struct component *components = world->components.buffer;
            for (int i = 0; i < world->components.bufferCount; i++) {
                if (!world->components.valids[i]) continue;

                char label[128];
                snprintf(label, sizeof(label), "%s (%u bytes, %u fields)", components[i].name, components[i].size, components[i].fieldsLength);

                if (igTreeNode_Str(label)) {
                    for (unsigned int j = 0; j < components[i].fieldsLength; j++) {
                        struct componentField *field = &components[i].fields[j];
                        igText("%s: %s%s (%u bytes)", field->name, componentFieldTypeName(field->type), field->count > 1 ? "[]" : "", field->elementSize);
                    }
                    igTreePop();
                }
            }
        }
        igEnd();
    }
}

void drawTables(struct world *world) {
    if (guiState.tablesWindowOpened) {
        if (igBegin("Tables", &guiState.tablesWindowOpened, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_AlwaysAutoResize)) {
            for (int i = 0; i < world->tables.bufferCount; i++) {
                struct table *table = dynarrayGet(&world->tables, i);

                char tableName[40] = { 0 };
                sprintf(tableName, "%d (%u entities)", i, table->componentsLength);

                if (igTreeNode_Str(tableName)) {
                    for (int j = 0; j < table->recordsLength; j++) {
                        igText(table->records[j].componentType);
                    }
                    igTreePop();
                }
            }
        }
        igEnd();
    }
}

void drawFramebuffers() {
    if (guiState.framebuffersWindowOpen) {
        if (igBegin("Framebuffers", &guiState.framebuffersWindowOpen, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_AlwaysAutoResize)) {
            for (int i = 0; i < MAX_FRAMEBUFFERS; i++) {
                igText("(valid: %d) (scaleToWindow: %d) (color: %u) (FBO: %u) (RBO: %u)", activeFramebuffers[i].valid, activeFramebuffers[i].scaleToWindow, activeFramebuffers[i].colorBuffer, activeFramebuffers[i].FBO, activeFramebuffers[i].RBO);
            }
        }
        igEnd();
    }
}
