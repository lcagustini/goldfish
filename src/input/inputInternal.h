#ifndef GOLDFISH_INPUT_INTERNAL_H
#define GOLDFISH_INPUT_INTERNAL_H

#include <goldfish/input.h>
#include <ecs/components.h>

void setError(const char *format, ...);
void clearError(void);
int parseDeviceName(const char *name);
int parseTargetName(const char *name);

bool deviceSuppressed(const struct inputComponent *input, enum inputDevice device);
float gamepadAnyAxisValue(const struct inputComponent *input, int axis);
bool gamepadAnyButtonDown(const struct inputComponent *input, int button);

void pollDevices(struct inputComponent *input);

#endif
