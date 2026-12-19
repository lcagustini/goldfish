#include "inputInternal.h"
#include <goldfish/global.h>

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

_Static_assert(GLFW_KEY_LAST < INPUT_KEY_COUNT, "INPUT_KEY_COUNT is too small");
_Static_assert(GLFW_MOUSE_BUTTON_LAST < INPUT_MOUSE_BUTTON_COUNT, "INPUT_MOUSE_BUTTON_COUNT is too small");
_Static_assert(GLFW_GAMEPAD_BUTTON_LAST < INPUT_GAMEPAD_BUTTON_COUNT, "INPUT_GAMEPAD_BUTTON_COUNT is too small");
_Static_assert(GLFW_GAMEPAD_AXIS_LAST < INPUT_GAMEPAD_AXIS_COUNT, "INPUT_GAMEPAD_AXIS_COUNT is too small");

struct inputControlName {
    const char *name;
    int code;
};

static char inputError[256];
static double pendingScrollX;
static double pendingScrollY;


static const struct inputControlName keyboardNames[] = {
    { "space", GLFW_KEY_SPACE },
    { "apostrophe", GLFW_KEY_APOSTROPHE },
    { "comma", GLFW_KEY_COMMA },
    { "minus", GLFW_KEY_MINUS },
    { "period", GLFW_KEY_PERIOD },
    { "slash", GLFW_KEY_SLASH },
    { "0", GLFW_KEY_0 },
    { "1", GLFW_KEY_1 },
    { "2", GLFW_KEY_2 },
    { "3", GLFW_KEY_3 },
    { "4", GLFW_KEY_4 },
    { "5", GLFW_KEY_5 },
    { "6", GLFW_KEY_6 },
    { "7", GLFW_KEY_7 },
    { "8", GLFW_KEY_8 },
    { "9", GLFW_KEY_9 },
    { "semicolon", GLFW_KEY_SEMICOLON },
    { "equal", GLFW_KEY_EQUAL },
    { "a", GLFW_KEY_A },
    { "b", GLFW_KEY_B },
    { "c", GLFW_KEY_C },
    { "d", GLFW_KEY_D },
    { "e", GLFW_KEY_E },
    { "f", GLFW_KEY_F },
    { "g", GLFW_KEY_G },
    { "h", GLFW_KEY_H },
    { "i", GLFW_KEY_I },
    { "j", GLFW_KEY_J },
    { "k", GLFW_KEY_K },
    { "l", GLFW_KEY_L },
    { "m", GLFW_KEY_M },
    { "n", GLFW_KEY_N },
    { "o", GLFW_KEY_O },
    { "p", GLFW_KEY_P },
    { "q", GLFW_KEY_Q },
    { "r", GLFW_KEY_R },
    { "s", GLFW_KEY_S },
    { "t", GLFW_KEY_T },
    { "u", GLFW_KEY_U },
    { "v", GLFW_KEY_V },
    { "w", GLFW_KEY_W },
    { "x", GLFW_KEY_X },
    { "y", GLFW_KEY_Y },
    { "z", GLFW_KEY_Z },
    { "leftBracket", GLFW_KEY_LEFT_BRACKET },
    { "backslash", GLFW_KEY_BACKSLASH },
    { "rightBracket", GLFW_KEY_RIGHT_BRACKET },
    { "grave", GLFW_KEY_GRAVE_ACCENT },
    { "world1", GLFW_KEY_WORLD_1 },
    { "world2", GLFW_KEY_WORLD_2 },
    { "escape", GLFW_KEY_ESCAPE },
    { "enter", GLFW_KEY_ENTER },
    { "tab", GLFW_KEY_TAB },
    { "backspace", GLFW_KEY_BACKSPACE },
    { "insert", GLFW_KEY_INSERT },
    { "delete", GLFW_KEY_DELETE },
    { "right", GLFW_KEY_RIGHT },
    { "left", GLFW_KEY_LEFT },
    { "down", GLFW_KEY_DOWN },
    { "up", GLFW_KEY_UP },
    { "pageUp", GLFW_KEY_PAGE_UP },
    { "pageDown", GLFW_KEY_PAGE_DOWN },
    { "home", GLFW_KEY_HOME },
    { "end", GLFW_KEY_END },
    { "capsLock", GLFW_KEY_CAPS_LOCK },
    { "scrollLock", GLFW_KEY_SCROLL_LOCK },
    { "numLock", GLFW_KEY_NUM_LOCK },
    { "printScreen", GLFW_KEY_PRINT_SCREEN },
    { "pause", GLFW_KEY_PAUSE },
    { "f1", GLFW_KEY_F1 },
    { "f2", GLFW_KEY_F2 },
    { "f3", GLFW_KEY_F3 },
    { "f4", GLFW_KEY_F4 },
    { "f5", GLFW_KEY_F5 },
    { "f6", GLFW_KEY_F6 },
    { "f7", GLFW_KEY_F7 },
    { "f8", GLFW_KEY_F8 },
    { "f9", GLFW_KEY_F9 },
    { "f10", GLFW_KEY_F10 },
    { "f11", GLFW_KEY_F11 },
    { "f12", GLFW_KEY_F12 },
    { "f13", GLFW_KEY_F13 },
    { "f14", GLFW_KEY_F14 },
    { "f15", GLFW_KEY_F15 },
    { "f16", GLFW_KEY_F16 },
    { "f17", GLFW_KEY_F17 },
    { "f18", GLFW_KEY_F18 },
    { "f19", GLFW_KEY_F19 },
    { "f20", GLFW_KEY_F20 },
    { "f21", GLFW_KEY_F21 },
    { "f22", GLFW_KEY_F22 },
    { "f23", GLFW_KEY_F23 },
    { "f24", GLFW_KEY_F24 },
    { "f25", GLFW_KEY_F25 },
    { "kp0", GLFW_KEY_KP_0 },
    { "kp1", GLFW_KEY_KP_1 },
    { "kp2", GLFW_KEY_KP_2 },
    { "kp3", GLFW_KEY_KP_3 },
    { "kp4", GLFW_KEY_KP_4 },
    { "kp5", GLFW_KEY_KP_5 },
    { "kp6", GLFW_KEY_KP_6 },
    { "kp7", GLFW_KEY_KP_7 },
    { "kp8", GLFW_KEY_KP_8 },
    { "kp9", GLFW_KEY_KP_9 },
    { "kpDecimal", GLFW_KEY_KP_DECIMAL },
    { "kpDivide", GLFW_KEY_KP_DIVIDE },
    { "kpMultiply", GLFW_KEY_KP_MULTIPLY },
    { "kpSubtract", GLFW_KEY_KP_SUBTRACT },
    { "kpAdd", GLFW_KEY_KP_ADD },
    { "kpEnter", GLFW_KEY_KP_ENTER },
    { "kpEqual", GLFW_KEY_KP_EQUAL },
    { "leftShift", GLFW_KEY_LEFT_SHIFT },
    { "leftControl", GLFW_KEY_LEFT_CONTROL },
    { "leftAlt", GLFW_KEY_LEFT_ALT },
    { "leftSuper", GLFW_KEY_LEFT_SUPER },
    { "rightShift", GLFW_KEY_RIGHT_SHIFT },
    { "rightControl", GLFW_KEY_RIGHT_CONTROL },
    { "rightAlt", GLFW_KEY_RIGHT_ALT },
    { "rightSuper", GLFW_KEY_RIGHT_SUPER },
    { "menu", GLFW_KEY_MENU },
    { NULL, 0 },
};

static const struct inputControlName mouseNames[] = {
    { "left", INPUT_MOUSE_LEFT },
    { "right", INPUT_MOUSE_RIGHT },
    { "middle", INPUT_MOUSE_MIDDLE },
    { "x1", INPUT_MOUSE_X1 },
    { "x2", INPUT_MOUSE_X2 },
    { "deltaX", INPUT_MOUSE_DELTA_X },
    { "deltaY", INPUT_MOUSE_DELTA_Y },
    { "wheelX", INPUT_MOUSE_WHEEL_X },
    { "wheelY", INPUT_MOUSE_WHEEL_Y },
    { NULL, 0 },
};

static const struct inputControlName gamepadNames[] = {
    { "a", GLFW_GAMEPAD_BUTTON_A },
    { "b", GLFW_GAMEPAD_BUTTON_B },
    { "x", GLFW_GAMEPAD_BUTTON_X },
    { "y", GLFW_GAMEPAD_BUTTON_Y },
    { "lb", GLFW_GAMEPAD_BUTTON_LEFT_BUMPER },
    { "rb", GLFW_GAMEPAD_BUTTON_RIGHT_BUMPER },
    { "back", GLFW_GAMEPAD_BUTTON_BACK },
    { "start", GLFW_GAMEPAD_BUTTON_START },
    { "guide", GLFW_GAMEPAD_BUTTON_GUIDE },
    { "ls", GLFW_GAMEPAD_BUTTON_LEFT_THUMB },
    { "rs", GLFW_GAMEPAD_BUTTON_RIGHT_THUMB },
    { "up", GLFW_GAMEPAD_BUTTON_DPAD_UP },
    { "right", GLFW_GAMEPAD_BUTTON_DPAD_RIGHT },
    { "down", GLFW_GAMEPAD_BUTTON_DPAD_DOWN },
    { "left", GLFW_GAMEPAD_BUTTON_DPAD_LEFT },
    { "south", GLFW_GAMEPAD_BUTTON_A },
    { "east", GLFW_GAMEPAD_BUTTON_B },
    { "west", GLFW_GAMEPAD_BUTTON_X },
    { "north", GLFW_GAMEPAD_BUTTON_Y },
    { "leftBumper", GLFW_GAMEPAD_BUTTON_LEFT_BUMPER },
    { "rightBumper", GLFW_GAMEPAD_BUTTON_RIGHT_BUMPER },
    { "leftThumb", GLFW_GAMEPAD_BUTTON_LEFT_THUMB },
    { "rightThumb", GLFW_GAMEPAD_BUTTON_RIGHT_THUMB },
    { "dpadUp", GLFW_GAMEPAD_BUTTON_DPAD_UP },
    { "dpadRight", GLFW_GAMEPAD_BUTTON_DPAD_RIGHT },
    { "dpadDown", GLFW_GAMEPAD_BUTTON_DPAD_DOWN },
    { "dpadLeft", GLFW_GAMEPAD_BUTTON_DPAD_LEFT },
    { "leftX", INPUT_GAMEPAD_AXIS_BASE + GLFW_GAMEPAD_AXIS_LEFT_X },
    { "leftY", INPUT_GAMEPAD_AXIS_BASE + GLFW_GAMEPAD_AXIS_LEFT_Y },
    { "rightX", INPUT_GAMEPAD_AXIS_BASE + GLFW_GAMEPAD_AXIS_RIGHT_X },
    { "rightY", INPUT_GAMEPAD_AXIS_BASE + GLFW_GAMEPAD_AXIS_RIGHT_Y },
    { "leftTrigger", INPUT_GAMEPAD_AXIS_BASE + GLFW_GAMEPAD_AXIS_LEFT_TRIGGER },
    { "rightTrigger", INPUT_GAMEPAD_AXIS_BASE + GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER },
    { "lt", INPUT_GAMEPAD_AXIS_BASE + GLFW_GAMEPAD_AXIS_LEFT_TRIGGER },
    { "rt", INPUT_GAMEPAD_AXIS_BASE + GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER },
    { NULL, 0 },
};

static const struct inputControlName *controlTable(enum inputDevice device) {
    switch (device) {
        case INPUT_DEVICE_KEYBOARD: return keyboardNames;
        case INPUT_DEVICE_MOUSE: return mouseNames;
        case INPUT_DEVICE_GAMEPAD: return gamepadNames;
        default: return NULL;
    }
}

void setError(const char *format, ...) {
    va_list arguments;
    va_start(arguments, format);
    vsnprintf(inputError, sizeof(inputError), format, arguments);
    va_end(arguments);
}

void clearError(void) {
    inputError[0] = '\0';
}

const char *inputLastError(void) {
    return inputError;
}

const char *inputDeviceName(enum inputDevice device) {
    switch (device) {
        case INPUT_DEVICE_KEYBOARD: return "key";
        case INPUT_DEVICE_MOUSE: return "mouse";
        case INPUT_DEVICE_GAMEPAD: return "pad";
        default: return "";
    }
}

int inputControlCode(enum inputDevice device, const char *name) {
    const struct inputControlName *table = controlTable(device);
    if (table == NULL || name == NULL) return -1;

    for (int i = 0; table[i].name != NULL; i++) {
        if (strcmp(table[i].name, name) == 0) return table[i].code;
    }
    return -1;
}

const char *inputControlName(enum inputDevice device, int control) {
    const struct inputControlName *table = controlTable(device);
    if (table == NULL) return "";

    for (int i = 0; table[i].name != NULL; i++) {
        if (table[i].code == control) return table[i].name;
    }
    return "";
}

int parseDeviceName(const char *name) {
    if (name == NULL) return -1;
    if (strcmp(name, "key") == 0 || strcmp(name, "keyboard") == 0) return INPUT_DEVICE_KEYBOARD;
    if (strcmp(name, "mouse") == 0) return INPUT_DEVICE_MOUSE;
    if (strcmp(name, "pad") == 0 || strcmp(name, "gamepad") == 0) return INPUT_DEVICE_GAMEPAD;
    return -1;
}

int inputDeviceCode(const char *name) {
    return parseDeviceName(name);
}

static void scrollCallback(GLFWwindow *window, double x, double y) {
    (void)window;
    pendingScrollX += x;
    pendingScrollY += y;
}

void inputInit(void) {
    pendingScrollX = 0.0;
    pendingScrollY = 0.0;

    clearError();

    glfwSetScrollCallback(globalState.window, scrollCallback);
}

void inputEnd(void) {
    pendingScrollX = 0.0;
    pendingScrollY = 0.0;
}

void inputReset(struct inputComponent *input) {
    if (input == NULL) return;

    memset(input, 0, sizeof(*input));
    input->firstPoll = true;

    input->capture.actionIndex = -1;
    input->capture.bindingIndex = -1;
    input->capture.capturedDevice = -1;
    input->capture.capturedControl = -1;
    input->capture.capturedTarget = -1;
    input->capture.capturedPlayer = -1;

    clearError();
}

static void pollGamepad(struct inputComponent *input, int player) {
    struct inputGamepad *pad = &input->gamepads[player];
    bool present = glfwJoystickPresent(player);

    if (!present) {
        memset(pad, 0, sizeof(*pad));
        return;
    }

    if (!pad->connected) {
        memset(pad, 0, sizeof(*pad));
    }

    pad->connected = true;
    pad->mapped = glfwJoystickIsGamepad(player);

    const char *name = glfwGetJoystickName(player);
    const char *guid = glfwGetJoystickGUID(player);
    snprintf(pad->name, sizeof(pad->name), "%s", name == NULL ? "" : name);
    snprintf(pad->guid, sizeof(pad->guid), "%s", guid == NULL ? "" : guid);

    memcpy(pad->previousButtons, pad->buttons, sizeof(pad->buttons));

    if (!pad->mapped) {
        memset(pad->axes, 0, sizeof(pad->axes));
        memset(pad->buttons, 0, sizeof(pad->buttons));
        return;
    }

    GLFWgamepadstate state;
    if (!glfwGetGamepadState(player, &state)) {
        pad->mapped = false;
        memset(pad->axes, 0, sizeof(pad->axes));
        memset(pad->buttons, 0, sizeof(pad->buttons));
        return;
    }

    for (int button = 0; button < INPUT_GAMEPAD_BUTTON_COUNT; button++) {
        pad->buttons[button] = state.buttons[button];
    }

    for (int axis = 0; axis < INPUT_GAMEPAD_AXIS_COUNT; axis++) {
        float value = state.axes[axis];

        if (axis == GLFW_GAMEPAD_AXIS_LEFT_Y || axis == GLFW_GAMEPAD_AXIS_RIGHT_Y) {
            value = -value;
        }
        else if (axis == GLFW_GAMEPAD_AXIS_LEFT_TRIGGER || axis == GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER) {
            value = (value + 1.0f) * 0.5f;
        }

        pad->axes[axis] = value;
    }
}

void pollDevices(struct inputComponent *input) {
    memcpy(input->previousKeys, input->keys, sizeof(input->keys));
    memcpy(input->previousMouseButtons, input->mouseButtons, sizeof(input->mouseButtons));

    input->focused = globalState.headless
        || glfwGetWindowAttrib(globalState.window, GLFW_FOCUSED) == GLFW_TRUE;

    if (input->focused) {
        for (int key = 0; key <= GLFW_KEY_LAST; key++) {
            input->keys[key] = glfwGetKey(globalState.window, key) == GLFW_PRESS;
        }

        for (int button = 0; button <= GLFW_MOUSE_BUTTON_LAST; button++) {
            input->mouseButtons[button] = glfwGetMouseButton(globalState.window, button) == GLFW_PRESS;
        }
    }
    else {
        memset(input->keys, 0, sizeof(input->keys));
        memset(input->mouseButtons, 0, sizeof(input->mouseButtons));
    }

    double mouseX = input->previousMouseX;
    double mouseY = input->previousMouseY;

    if (globalState.window != NULL) {
        glfwGetCursorPos(globalState.window, &mouseX, &mouseY);
    }

    if (input->firstPoll || input->resetMouse) {
        input->previousMouseX = mouseX;
        input->previousMouseY = mouseY;
        input->firstPoll = false;
        input->resetMouse = false;
    }

    input->mouseDeltaX = input->focused ? mouseX - input->previousMouseX : 0.0;
    input->mouseDeltaY = input->focused ? mouseY - input->previousMouseY : 0.0;
    input->mouseX = mouseX;
    input->mouseY = mouseY;
    input->previousMouseX = mouseX;
    input->previousMouseY = mouseY;

    input->scrollX = pendingScrollX;
    input->scrollY = pendingScrollY;
    pendingScrollX = 0.0;
    pendingScrollY = 0.0;

    for (int player = 0; player < INPUT_MAX_GAMEPADS; player++) {
        pollGamepad(input, player);
    }
}

bool deviceSuppressed(const struct inputComponent *input, enum inputDevice device) {
    if (!input->focused || input->capture.active) return true;
    if (device == INPUT_DEVICE_KEYBOARD && input->uiCaptureKeyboard) return true;
    if (device == INPUT_DEVICE_MOUSE && input->uiCaptureMouse) return true;
    return false;
}

float gamepadAnyAxisValue(const struct inputComponent *input, int axis) {
    float best = 0.0f;

    for (int player = 0; player < INPUT_MAX_GAMEPADS; player++) {
        const struct inputGamepad *pad = &input->gamepads[player];
        if (!pad->connected || !pad->mapped) continue;

        float value = pad->axes[axis];
        if (fabsf(value) > fabsf(best)) best = value;
    }

    return best;
}

bool gamepadAnyButtonDown(const struct inputComponent *input, int button) {
    for (int player = 0; player < INPUT_MAX_GAMEPADS; player++) {
        const struct inputGamepad *pad = &input->gamepads[player];
        if (!pad->connected || !pad->mapped) continue;
        if (pad->buttons[button] != 0) return true;
    }

    return false;
}
void inputSetUiCapture(struct inputComponent *input, bool keyboard, bool mouse) {
    if (input == NULL) return;

    input->uiCaptureKeyboard = keyboard;
    input->uiCaptureMouse = mouse;
}

void inputSetCursorMode(struct inputComponent *input, enum inputCursorMode mode) {
    int glfwMode = mode == INPUT_CURSOR_NORMAL ? GLFW_CURSOR_NORMAL : GLFW_CURSOR_DISABLED;
    bool raw = mode == INPUT_CURSOR_RAW && glfwRawMouseMotionSupported();

    glfwSetInputMode(globalState.window, GLFW_RAW_MOUSE_MOTION, raw ? GLFW_TRUE : GLFW_FALSE);
    glfwSetInputMode(globalState.window, GLFW_CURSOR, glfwMode);

    if (input != NULL) input->resetMouse = true;
}

