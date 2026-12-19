#ifndef GOLDFISH_ENGINE_UI_INTERNAL_H
#define GOLDFISH_ENGINE_UI_INTERNAL_H

#include <goldfish/engineUI.h>
#include <ecs/components.h>

struct guiState {
    bool hierarchyWindowOpened;
    bool systemsWindowOpened;
    bool componentsWindowOpened;
    bool tablesWindowOpened;
    bool rendererDataOpened;
    bool framebuffersWindowOpen;
    bool inputWindowOpened;
    bool inspectorWindowOpened;

    char selectedEntity[256];
};

extern struct guiState guiState;

void selectEntity(entityId entity);
bool entityAlive(struct world *world, const char *entity);

void drawRendererData(struct world *world);
void drawSystems(struct world *world);
void drawComponents(struct world *world);
void drawTables(struct world *world);
void drawInspector(struct world *world);
void drawHierarchy(struct world *world);
void drawFramebuffers(void);
void drawInput(struct inputComponent *input);

#endif
