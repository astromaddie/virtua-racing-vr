#include "wheel.h"
#include "analog.h"
#include "platform/common/input_pico.h"
#include <stdio.h>

int wheel_is_adapter(Uint16 vendor, Uint16 product)
{
    return vendor == 0x289b && product == 0x0005;
}

void wheel_close(wheel_device_t *device)
{
    if (device->joystick) SDL_JoystickClose(device->joystick);
    *device = (wheel_device_t){0};
}

static int steering_axis(int raw)
{
    /* Measured wheel: centre -129, travel -31740..32253. A 2% centre zone
       removes the 8-bit centre offset; 4% endpoint allowance reaches full lock
       without requiring the wheel to hit the HID descriptor's absolute limits. */
    const int dead = 32767 * 2 / 100, end = 32767 * 96 / 100;
    int magnitude = raw < 0 ? -raw : raw;
    if (magnitude <= dead) return 0;
    if (magnitude > end) magnitude = end;
    int axis = (magnitude - dead) * 32767 / (end - dead);
    return raw < 0 ? -axis : axis;
}

wheel_input_t wheel_read(wheel_device_t *device, int focused)
{
    wheel_input_t out = {0};
    if (device->joystick && !SDL_JoystickGetAttached(device->joystick)) {
        fprintf(stderr, "[wheel] disconnected\n");
        wheel_close(device);
        return out; /* Release the old source before admitting another device. */
    }
    for (int i = 0; !device->joystick && i < SDL_NumJoysticks(); i++) {
        if (!wheel_is_adapter(SDL_JoystickGetDeviceVendor(i), SDL_JoystickGetDeviceProduct(i)))
            continue;
        SDL_Joystick *joy = SDL_JoystickOpen(i);
        if (!joy) continue;
        if (SDL_JoystickNumAxes(joy) < 1 || SDL_JoystickNumButtons(joy) < 14) {
            SDL_JoystickClose(joy);
            continue;
        }
        device->joystick = joy;
        device->wait_for_neutral = 1;
        fprintf(stderr, "[wheel] %s vid=289b pid=0005 axis=0; centre wheel and release buttons\n",
                SDL_JoystickName(joy));
    }
    if (!device->joystick) return out;
    out.connected = 1;
    if (!focused) {
        device->wait_for_neutral = 1;
        return out;
    }
    SDL_JoystickUpdate();
    int axis = steering_axis(SDL_JoystickGetAxis(device->joystick, 0));
    static const struct { int raw, game; } map[] = {
        {1, GBTN_A}, {2, GBTN_B}, {5, GBTN_C},
        {0, GBTN_X}, {3, GBTN_Y}, {4, GBTN_Z}, {9, GBTN_START},
        {13, GBTN_UP}, {12, GBTN_DOWN}, /* Arcade Racer's left/right paddles */
    };
    uint16_t buttons = 0;
    for (unsigned i = 0; i < SDL_arraysize(map); i++)
        if (SDL_JoystickGetButton(device->joystick, map[i].raw))
            buttons |= 1 << map[i].game;
    if (device->wait_for_neutral) {
        if (axis || buttons) return out;
        device->wait_for_neutral = 0;
    }
    out.axis = axis;
    out.buttons = buttons;
    /* The game's original menus still need digital Left/Right. Ignore the
       adapter's extra analog channels and synthesized direction buttons. */
    if (axis < -12000) out.buttons |= 1 << GBTN_LEFT;
    if (axis > 12000) out.buttons |= 1 << GBTN_RIGHT;
    return out;
}

void wheel_merge(const wheel_input_t *wheel, uint16_t *buttons,
                 int *steering, int *throttle, int *brake)
{
    if (!wheel->connected) return;
    const uint16_t directions = (1 << GBTN_UP) | (1 << GBTN_DOWN) |
                                (1 << GBTN_LEFT) | (1 << GBTN_RIGHT);
    *buttons = (*buttons & ~directions) | wheel->buttons;
    *steering = analog_stick_target(wheel->axis, 0);
    if (!*steering) *steering = ANALOG_STEERING_CENTER;
    *throttle = *brake = 0; /* Wheel A/B use the game's original digital pedals. */
}
