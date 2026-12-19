#include "inputInternal.h"
#include <goldfish/global.h>
#include <ecs/systems.h>

#include <math.h>
#include <stdio.h>
#include <string.h>

static float sampleBinding(const struct inputComponent *input, const struct inputBinding *binding) {
    if (deviceSuppressed(input, binding->device)) return 0.0f;

    switch (binding->device) {
        case INPUT_DEVICE_KEYBOARD:
            return input->keys[binding->control] ? binding->scale : 0.0f;

        case INPUT_DEVICE_MOUSE:
            if (binding->control <= GLFW_MOUSE_BUTTON_LAST) {
                return input->mouseButtons[binding->control] ? binding->scale : 0.0f;
            }

            switch (binding->control) {
                case INPUT_MOUSE_DELTA_X: return (float)input->mouseDeltaX * binding->scale;
                case INPUT_MOUSE_DELTA_Y: return (float)input->mouseDeltaY * binding->scale;
                case INPUT_MOUSE_WHEEL_X: return (float)input->scrollX * binding->scale;
                case INPUT_MOUSE_WHEEL_Y: return (float)input->scrollY * binding->scale;
                default: return 0.0f;
            }

        case INPUT_DEVICE_GAMEPAD:
            if (binding->control >= INPUT_GAMEPAD_AXIS_BASE) {
                int axis = binding->control - INPUT_GAMEPAD_AXIS_BASE;
                if (axis < 0 || axis >= INPUT_GAMEPAD_AXIS_COUNT) return 0.0f;

                if (binding->player >= 0) {
                    const struct inputGamepad *pad = &input->gamepads[binding->player];
                    if (!pad->connected || !pad->mapped) return 0.0f;
                    return pad->axes[axis] * binding->scale;
                }
                return gamepadAnyAxisValue(input, axis) * binding->scale;
            }
            else {
                if (binding->control < 0 || binding->control >= INPUT_GAMEPAD_BUTTON_COUNT) return 0.0f;

                if (binding->player >= 0) {
                    const struct inputGamepad *pad = &input->gamepads[binding->player];
                    if (!pad->connected || !pad->mapped) return 0.0f;
                    return pad->buttons[binding->control] != 0 ? binding->scale : 0.0f;
                }
                return gamepadAnyButtonDown(input, binding->control) ? binding->scale : 0.0f;
            }

        default:
            return 0.0f;
    }
}

static float clampValue(float value, float low, float high) {
    if (value < low) return low;
    if (value > high) return high;
    return value;
}

static float applyDeadzone1D(float value, float deadzone) {
    float magnitude = fabsf(value);
    if (magnitude <= deadzone) return 0.0f;

    float scaled = (magnitude - deadzone) / (1.0f - deadzone);
    return value < 0.0f ? -scaled : scaled;
}

static void applyDeadzone2D(float *x, float *y, float deadzone) {
    float magnitude = sqrtf((*x) * (*x) + (*y) * (*y));
    if (magnitude <= deadzone) {
        *x = 0.0f;
        *y = 0.0f;
        return;
    }

    float scale = ((magnitude - deadzone) / (1.0f - deadzone)) / magnitude;
    *x *= scale;
    *y *= scale;
}

// Mouse motion and wheel are deltas, not directions. They bypass the axis
// clamp, the deadzone, and the 2D normalization, so their scale stays linear.
static bool relativeBinding(const struct inputBinding *binding) {
    return binding->device == INPUT_DEVICE_MOUSE && binding->control >= INPUT_MOUSE_DELTA_X;
}

static void resolveActions(struct inputComponent *input) {
    for (unsigned int actionIndex = 0; actionIndex < input->actionCount; actionIndex++) {
        struct inputAction *action = &input->actions[actionIndex];

        float x = 0.0f;
        float y = 0.0f;
        float relativeX = 0.0f;
        float relativeY = 0.0f;
        bool buttonDown = false;

        for (unsigned int bindingIndex = 0; bindingIndex < action->bindingCount; bindingIndex++) {
            const struct inputBinding *binding = &action->bindings[bindingIndex];
            float value = sampleBinding(input, binding);
            bool relative = relativeBinding(binding);

            if (action->type == INPUT_ACTION_BUTTON) {
                if (fabsf(value) >= binding->threshold) buttonDown = true;
            }
            else if (action->type == INPUT_ACTION_AXIS_1D) {
                if (relative) relativeX += value;
                else x += value;
            }
            else if (binding->target == INPUT_TARGET_Y) {
                if (relative) relativeY += value;
                else y += value;
            }
            else {
                if (relative) relativeX += value;
                else x += value;
            }
        }

        if (action->type == INPUT_ACTION_BUTTON) {
            x = buttonDown ? 1.0f : 0.0f;
            y = 0.0f;
        }
        else if (action->type == INPUT_ACTION_AXIS_1D) {
            x = clampValue(x, -1.0f, 1.0f);
            x = applyDeadzone1D(x, action->deadzone);
            x += relativeX;
        }
        else {
            float magnitude = sqrtf(x * x + y * y);
            if (magnitude > 1.0f) {
                x /= magnitude;
                y /= magnitude;
            }
            applyDeadzone2D(&x, &y, action->deadzone);
            x += relativeX;
            y += relativeY;
        }

        bool down = action->type == INPUT_ACTION_BUTTON
            ? buttonDown
            : fabsf(x) > 0.0001f || fabsf(y) > 0.0001f;

        action->x = x;
        action->y = y;
        action->pressed = down && !action->previousDown;
        action->released = !down && action->previousDown;
        action->down = down;
        action->previousDown = down;
    }
}

int inputActionIndex(const struct inputComponent *input, const char *name) {
    if (input == NULL || name == NULL) return -1;

    for (unsigned int i = 0; i < input->actionCount; i++) {
        if (strcmp(input->actions[i].name, name) == 0) return (int)i;
    }

    return -1;
}

struct inputAction *inputActionPointer(struct inputComponent *input, const char *name) {
    int index = inputActionIndex(input, name);
    if (index < 0) return NULL;
    return &input->actions[index];
}

static bool validActionName(const char *name) {
    if (name == NULL) return false;

    size_t length = strlen(name);
    if (length == 0 || length >= INPUT_ACTION_NAME_LENGTH) return false;

    for (size_t i = 0; i < length; i++) {
        char c = name[i];
        bool valid = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
            || (c >= '0' && c <= '9') || c == '_';
        if (!valid) return false;
    }

    return true;
}

int parseTargetName(const char *name) {
    if (name == NULL || strcmp(name, "x") == 0) return INPUT_TARGET_X;
    if (strcmp(name, "y") == 0) return INPUT_TARGET_Y;
    return -1;
}

static bool validateBinding(const struct inputAction *action, const struct inputBinding *binding) {
    switch (binding->device) {
        case INPUT_DEVICE_KEYBOARD:
            if (binding->control < 0 || binding->control > GLFW_KEY_LAST) {
                setError("keyboard control is out of range");
                return false;
            }
            break;

        case INPUT_DEVICE_MOUSE:
            if (!((binding->control >= 0 && binding->control <= GLFW_MOUSE_BUTTON_LAST)
                || (binding->control >= INPUT_MOUSE_DELTA_X && binding->control <= INPUT_MOUSE_WHEEL_Y))) {
                setError("mouse control is out of range");
                return false;
            }
            if (action->type == INPUT_ACTION_BUTTON && binding->control >= INPUT_MOUSE_DELTA_X) {
                setError("mouse axes cannot drive button actions");
                return false;
            }
            break;

        case INPUT_DEVICE_GAMEPAD:
            if (!((binding->control >= 0 && binding->control < INPUT_GAMEPAD_BUTTON_COUNT)
                || (binding->control >= INPUT_GAMEPAD_AXIS_BASE
                    && binding->control < INPUT_GAMEPAD_AXIS_BASE + INPUT_GAMEPAD_AXIS_COUNT))) {
                setError("gamepad control is out of range");
                return false;
            }
            break;

        default:
            setError("unknown input device");
            return false;
    }

    if (binding->player < -1 || binding->player >= INPUT_MAX_GAMEPADS) {
        setError("player must be -1 or 0..%d", INPUT_MAX_GAMEPADS - 1);
        return false;
    }

    if (!isfinite(binding->scale)) {
        setError("binding scale is not a number");
        return false;
    }

    if (!isfinite(binding->threshold) || binding->threshold < 0.0f || binding->threshold > 1.0f) {
        setError("binding threshold must be in 0..1");
        return false;
    }

    if (action->type == INPUT_ACTION_AXIS_2D
        && binding->target != INPUT_TARGET_X && binding->target != INPUT_TARGET_Y) {
        setError("2D binding target must be x or y");
        return false;
    }

    return true;
}

static enum inputAxisTarget effectiveTarget(const struct inputAction *action, const struct inputBinding *binding) {
    return action->type == INPUT_ACTION_AXIS_2D ? binding->target : INPUT_TARGET_X;
}

static int findDuplicateBinding(const struct inputAction *action, const struct inputBinding *binding, int skipIndex) {
    for (unsigned int i = 0; i < action->bindingCount; i++) {
        if ((int)i == skipIndex) continue;

        const struct inputBinding *existing = &action->bindings[i];
        if (existing->device != binding->device || existing->control != binding->control) continue;
        if (effectiveTarget(action, existing) != effectiveTarget(action, binding)) continue;

        if (binding->device == INPUT_DEVICE_GAMEPAD) {
            bool overlap = existing->player == -1 || binding->player == -1
                || existing->player == binding->player;
            if (!overlap) continue;
        }

        return (int)i;
    }

    return -1;
}

static bool appendBinding(struct inputAction *action, const struct inputBinding *binding) {
    if (action->bindingCount >= INPUT_MAX_BINDINGS) {
        setError("action '%s' has no free binding slots", action->name);
        return false;
    }

    if (!validateBinding(action, binding)) return false;

    int duplicate = findDuplicateBinding(action, binding, -1);
    if (duplicate >= 0) {
        setError("action '%s' already has this binding", action->name);
        return false;
    }

    action->bindings[action->bindingCount] = *binding;
    action->bindingCount++;
    return true;
}

bool inputAddAction(struct inputComponent *input, const char *name, enum inputActionType type, float deadzone) {
    clearError();

    if (input == NULL) {
        setError("input component is missing");
        return false;
    }

    if (!validActionName(name)) {
        setError("action name must use 1..%d letters, digits, or underscore", INPUT_ACTION_NAME_LENGTH - 1);
        return false;
    }

    if (inputActionIndex(input, name) >= 0) {
        setError("action '%s' already exists", name);
        return false;
    }

    if (type < 0 || type >= INPUT_ACTION_TYPE_MAX) {
        setError("action '%s' has an unknown type", name);
        return false;
    }

    if (type != INPUT_ACTION_BUTTON && (!isfinite(deadzone) || deadzone < 0.0f || deadzone >= 1.0f)) {
        setError("action '%s' deadzone must be in 0..1", name);
        return false;
    }

    if (input->actionCount >= INPUT_MAX_ACTIONS) {
        setError("no free action slots (max %d)", INPUT_MAX_ACTIONS);
        return false;
    }

    struct inputAction *action = &input->actions[input->actionCount];
    memset(action, 0, sizeof(*action));
    snprintf(action->name, sizeof(action->name), "%s", name);
    action->type = type;
    action->deadzone = type == INPUT_ACTION_BUTTON ? 0.0f : deadzone;
    input->actionCount++;

    return true;
}

static bool parseBindingArguments(const char *deviceName, const char *controlName, const char *targetName,
    float scale, int player, float threshold, struct inputBinding *binding) {

    int device = parseDeviceName(deviceName);
    if (device < 0) {
        setError("unknown device '%s'", deviceName == NULL ? "" : deviceName);
        return false;
    }

    int control = inputControlCode((enum inputDevice)device, controlName);
    if (control < 0) {
        setError("unknown %s control '%s'", inputDeviceName((enum inputDevice)device),
            controlName == NULL ? "" : controlName);
        return false;
    }

    int target = parseTargetName(targetName);
    if (target < 0) {
        setError("target must be x or y");
        return false;
    }

    binding->device = (enum inputDevice)device;
    binding->control = control;
    binding->target = (enum inputAxisTarget)target;
    binding->scale = scale;
    binding->threshold = threshold;
    binding->player = player;

    return true;
}

bool inputBind(struct inputComponent *input, const char *actionName, const char *deviceName,
    const char *controlName, const char *targetName, float scale, int player, float threshold) {

    clearError();

    int index = inputActionIndex(input, actionName);
    if (index < 0) {
        setError("unknown action '%s'", actionName == NULL ? "" : actionName);
        return false;
    }

    struct inputAction *action = &input->actions[index];
    struct inputBinding binding;

    if (!parseBindingArguments(deviceName, controlName, targetName, scale, player, threshold, &binding)) {
        return false;
    }

    if (action->type != INPUT_ACTION_AXIS_2D) binding.target = INPUT_TARGET_X;

    return appendBinding(action, &binding);
}

bool inputSetBinding(struct inputComponent *input, const char *actionName, unsigned int index,
    const char *deviceName, const char *controlName, const char *targetName,
    float scale, int player, float threshold) {

    clearError();

    int actionIndex = inputActionIndex(input, actionName);
    if (actionIndex < 0) {
        setError("unknown action '%s'", actionName == NULL ? "" : actionName);
        return false;
    }

    struct inputAction *action = &input->actions[actionIndex];
    if (index >= action->bindingCount) {
        setError("action '%s' binding index %u is out of range", action->name, index);
        return false;
    }

    struct inputBinding binding;
    if (!parseBindingArguments(deviceName, controlName, targetName, scale, player, threshold, &binding)) {
        return false;
    }

    if (action->type != INPUT_ACTION_AXIS_2D) binding.target = INPUT_TARGET_X;

    if (!validateBinding(action, &binding)) return false;

    int duplicate = findDuplicateBinding(action, &binding, (int)index);
    if (duplicate >= 0) {
        setError("action '%s' already has this binding", action->name);
        return false;
    }

    action->bindings[index] = binding;
    return true;
}

bool inputRemoveBinding(struct inputComponent *input, const char *actionName, unsigned int index) {
    clearError();

    int actionIndex = inputActionIndex(input, actionName);
    if (actionIndex < 0) {
        setError("unknown action '%s'", actionName == NULL ? "" : actionName);
        return false;
    }

    struct inputAction *action = &input->actions[actionIndex];
    if (index >= action->bindingCount) {
        setError("action '%s' binding index %u is out of range", action->name, index);
        return false;
    }

    for (unsigned int i = index; i + 1 < action->bindingCount; i++) {
        action->bindings[i] = action->bindings[i + 1];
    }

    action->bindingCount--;
    return true;
}
int inputFindConflict(struct inputComponent *input, const char *actionName, const char *deviceName,
    const char *controlName, const char *targetName, int player) {

    clearError();

    int sourceIndex = inputActionIndex(input, actionName);
    if (sourceIndex < 0) {
        setError("unknown action '%s'", actionName == NULL ? "" : actionName);
        return -1;
    }

    int device = parseDeviceName(deviceName);
    if (device < 0) {
        setError("unknown device '%s'", deviceName == NULL ? "" : deviceName);
        return -1;
    }

    int control = inputControlCode((enum inputDevice)device, controlName);
    if (control < 0) {
        setError("unknown %s control '%s'", inputDeviceName((enum inputDevice)device),
            controlName == NULL ? "" : controlName);
        return -1;
    }

    struct inputAction *source = &input->actions[sourceIndex];
    enum inputAxisTarget sourceTarget = INPUT_TARGET_X;

    if (source->type == INPUT_ACTION_AXIS_2D) {
        int parsedTarget = parseTargetName(targetName);
        if (parsedTarget < 0) {
            setError("2D action '%s' target must be x or y", source->name);
            return -1;
        }
        sourceTarget = (enum inputAxisTarget)parsedTarget;
    }

    for (unsigned int actionIndex = 0; actionIndex < input->actionCount; actionIndex++) {
        if ((int)actionIndex == sourceIndex) continue;

        struct inputAction *action = &input->actions[actionIndex];

        for (unsigned int bindingIndex = 0; bindingIndex < action->bindingCount; bindingIndex++) {
            struct inputBinding *binding = &action->bindings[bindingIndex];

            if (binding->device != (enum inputDevice)device || binding->control != control) continue;
            if (effectiveTarget(action, binding) != sourceTarget) continue;

            if (device == INPUT_DEVICE_GAMEPAD) {
                bool overlap = binding->player == -1 || player == -1 || binding->player == player;
                if (!overlap) continue;
            }

            return (int)actionIndex;
        }
    }

    return -1;
}

void updateInput(struct systemRunData data) {
    struct inputComponent *input = GET_SYSTEM_COMPONENTS(data, 0, 0);

    pollDevices(&input[0]);
    resolveActions(&input[0]);
}
