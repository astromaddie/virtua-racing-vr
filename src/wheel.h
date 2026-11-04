#ifndef VRDE_WHEEL_H
#define VRDE_WHEEL_H

#include <SDL.h>
#include <stdint.h>

typedef struct {
    SDL_Joystick *joystick;
    int wait_for_neutral;
} wheel_device_t;

typedef struct {
    int connected, axis;
    uint16_t buttons;
} wheel_input_t;

/* Raphnet Saturn Adapter 2.0, including when SDL has a gamepad mapping for it. */
int wheel_is_adapter(Uint16 vendor, Uint16 product);
wheel_input_t wheel_read(wheel_device_t *device, int focused);
void wheel_close(wheel_device_t *device);

/* Shared by the flat and OpenXR production paths. Steering and pedals belong to
   the wheel while connected; other sources can still supply non-direction buttons. */
void wheel_merge(const wheel_input_t *wheel, uint16_t *buttons,
                 int *steering, int *throttle, int *brake);

#endif
