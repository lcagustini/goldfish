#include "engineUIInternal.h"

#include <goldfish/global.h>
#include <goldfish/input.h>
#include <ecs/components.h>
#include <render/shader.h>

#include <stdio.h>

struct guiState guiState;

void selectEntity(entityId entity) {
    snprintf(guiState.selectedEntity, sizeof(guiState.selectedEntity), "%s", entity);
    guiState.inspectorWindowOpened = true;
}

bool entityAlive(struct world *world, const char *entity) {
    if (entity == NULL || entity[0] == '\0') return false;
    return hashtableGet(&world->entities, entity) != NULL;
}

static void drawMenuBar(struct world *world) {
    if (igBeginMainMenuBar()) {
        if (igBeginMenu("World", true)) {
            if (igMenuItem_Bool("Entities", NULL, false, true)) {
                guiState.hierarchyWindowOpened = true;
            }
            if (igMenuItem_Bool("Inspector", NULL, false, true)) {
                guiState.inspectorWindowOpened = true;
            }
            if (igMenuItem_Bool("Systems", NULL, false, true)) {
                guiState.systemsWindowOpened = true;
            }
            if (igMenuItem_Bool("Input", NULL, false, true)) {
                guiState.inputWindowOpened = true;
            }
            if (igMenuItem_Bool("Components", NULL, false, true)) {
                guiState.componentsWindowOpened = true;
            }
            if (igMenuItem_Bool("Tables", NULL, false, true)) {
                guiState.tablesWindowOpened = true;
            }
            igEndMenu();
        }
        if (igBeginMenu("Render", true)) {
            if (igMenuItem_Bool("Renderer Data", NULL, false, true)) {
                guiState.rendererDataOpened = true;
            }
            if (igMenuItem_Bool("Framebuffers", NULL, false, true)) {
                guiState.framebuffersWindowOpen = true;
            }
            if (igMenuItem_Bool("Reload Shaders", NULL, false, true)) {
                // After this frame's render phases: takes effect next frame.
                shaderHotReload();
            }
            igEndMenu();
        }
        igEndMainMenuBar();
    }
}

void drawEngineUI(struct world *world) {
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    igNewFrame();

    struct inputComponent *input = GET_SINGLETON_COMPONENT(world, inputComponent);
    ImGuiIO *imguiIO = igGetIO();
    inputSetUiCapture(input, imguiIO->WantCaptureKeyboard, imguiIO->WantCaptureMouse);

    drawMenuBar(world);
    drawSystems(world);
    drawComponents(world);
    drawTables(world);
    drawRendererData(world);
    drawHierarchy(world);
    drawInspector(world);
    drawFramebuffers();
    drawInput(input);

    igRender();
    ImGui_ImplOpenGL3_RenderDrawData(igGetDrawData());
}
