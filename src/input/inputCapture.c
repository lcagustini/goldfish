#include "inputInternal.h"
#include <goldfish/global.h>

#include <math.h>

static bool keyPressed(const struct inputComponent *input, int key) {
    if (key < 0 || key > GLFW_KEY_LAST) return false;
    return input->keys[key] && !input->previousKeys[key];
}

static bool mouseButtonPressed(const struct inputComponent *input, int button) {
    if (button < 0 || button > GLFW_MOUSE_BUTTON_LAST) return false;
    return input->mouseButtons[button] && !input->previousMouseButtons[button];
}

static bool gamepadButtonPressed(const struct inputComponent *input, int player, int button) {
    const struct inputGamepad *pad = &input->gamepads[player];
    if (!pad->connected || !pad->mapped) return false;
    return pad->buttons[button] != 0 && pad->previousButtons[button] == 0;
}

static bool anyInputHeld(const struct inputComponent *input) {
    for (int key = 0; key <= GLFW_KEY_LAST; key++) {
        if (input->keys[key]) return true;
    }

    for (int button = 0; button <= GLFW_MOUSE_BUTTON_LAST; button++) {
        if (input->mouseButtons[button]) return true;
    }

    for (int player = 0; player < INPUT_MAX_GAMEPADS; player++) {
        const struct inputGamepad *pad = &input->gamepads[player];
        if (!pad->connected || !pad->mapped) continue;

        for (int button = 0; button < INPUT_GAMEPAD_BUTTON_COUNT; button++) {
            if (pad->buttons[button] != 0) return true;
        }

        for (int axis = 0; axis < INPUT_GAMEPAD_AXIS_COUNT; axis++) {
            if (fabsf(pad->axes[axis]) > 0.3f) return true;
        }
    }

    return false;
}

bool inputBeginCapture(struct inputComponent *input, const char *actionName, int bindingIndex, const char *targetName) {
    clearError();

    int actionIndex = inputActionIndex(input, actionName);
    if (actionIndex < 0) {
        setError("unknown action '%s'", actionName == NULL ? "" : actionName);
        return false;
    }

    struct inputAction *action = &input->actions[actionIndex];

    if (bindingIndex >= (int)action->bindingCount) {
        setError("action '%s' binding index %d is out of range", action->name, bindingIndex);
        return false;
    }

    enum inputAxisTarget target = INPUT_TARGET_X;

    if (bindingIndex >= 0) {
        target = action->bindings[bindingIndex].target;
    }
    else if (action->type == INPUT_ACTION_AXIS_2D) {
        int parsedTarget = parseTargetName(targetName);
        if (parsedTarget < 0) {
            setError("2D action '%s' target must be x or y", action->name);
            return false;
        }
        target = (enum inputAxisTarget)parsedTarget;
    }

    input->capture.active = true;
    input->capture.armed = false;
    input->capture.actionIndex = actionIndex;
    input->capture.bindingIndex = bindingIndex;
    input->capture.target = target;
    input->capture.capturedDevice = -1;
    input->capture.capturedControl = -1;
    input->capture.capturedTarget = -1;
    input->capture.capturedPlayer = -1;

    return true;
}

void inputCancelCapture(struct inputComponent *input) {
    if (input == NULL) return;

    input->capture.active = false;
    input->capture.armed = false;
}

bool inputCaptureActive(const struct inputComponent *input) {
    return input != NULL && input->capture.active;
}

static bool storeCapture(struct inputComponent *input, int device, int control, int player) {
    input->capture.capturedDevice = device;
    input->capture.capturedControl = control;
    input->capture.capturedTarget = input->capture.target;
    input->capture.capturedPlayer = player;
    input->capture.active = false;
    input->capture.armed = false;
    return true;
}

bool inputCapturePoll(struct inputComponent *input) {
    if (input == NULL || !input->capture.active) return false;

    if (!input->capture.armed) {
        if (anyInputHeld(input)) return false;
        input->capture.armed = true;
        return false;
    }

    if (keyPressed(input, GLFW_KEY_ESCAPE)) {
        inputCancelCapture(input);
        return false;
    }

    for (int key = GLFW_KEY_SPACE; key <= GLFW_KEY_LAST; key++) {
        if (keyPressed(input, key)) return storeCapture(input, INPUT_DEVICE_KEYBOARD, key, -1);
    }

    for (int button = 0; button <= GLFW_MOUSE_BUTTON_LAST; button++) {
        if (mouseButtonPressed(input, button)) return storeCapture(input, INPUT_DEVICE_MOUSE, button, -1);
    }

    for (int player = 0; player < INPUT_MAX_GAMEPADS; player++) {
        const struct inputGamepad *pad = &input->gamepads[player];
        if (!pad->connected || !pad->mapped) continue;

        for (int button = 0; button < INPUT_GAMEPAD_BUTTON_COUNT; button++) {
            if (gamepadButtonPressed(input, player, button)) {
                return storeCapture(input, INPUT_DEVICE_GAMEPAD, button, player);
            }
        }

        for (int axis = 0; axis < INPUT_GAMEPAD_AXIS_COUNT; axis++) {
            if (fabsf(pad->axes[axis]) > 0.6f) {
                return storeCapture(input, INPUT_DEVICE_GAMEPAD, INPUT_GAMEPAD_AXIS_BASE + axis, player);
            }
        }
    }

    if (input->scrollX != 0.0) {
        return storeCapture(input, INPUT_DEVICE_MOUSE, INPUT_MOUSE_WHEEL_X, -1);
    }
    if (input->scrollY != 0.0) {
        return storeCapture(input, INPUT_DEVICE_MOUSE, INPUT_MOUSE_WHEEL_Y, -1);
    }

    return false;
}

int inputCapturedDevice(const struct inputComponent *input) {
    return input == NULL ? -1 : input->capture.capturedDevice;
}

int inputCapturedControl(const struct inputComponent *input) {
    return input == NULL ? -1 : input->capture.capturedControl;
}

int inputCapturedTarget(const struct inputComponent *input) {
    return input == NULL ? -1 : input->capture.capturedTarget;
}

int inputCapturedPlayer(const struct inputComponent *input) {
    return input == NULL ? -1 : input->capture.capturedPlayer;
}
