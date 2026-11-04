/* Exercise the production sampler with SDL's real virtual-joystick driver. */
#include "wheel.h"
#include "analog.h"
#include "platform/common/input_pico.h"
#include <assert.h>
#include <stdio.h>

/* analog.c's patch table dependency; no emulated core is needed for input checks. */
#include "m68kpatch.h"
unsigned int (*vrde_m68k_patch_hook)(M68K_CONTEXT *, unsigned int);
unsigned int vrde_m68k_patch_low, vrde_m68k_patch_span;

static unsigned char ram[65536];
static unsigned int read_byte(unsigned int address) { return ram[address & 65535]; }
static unsigned int read_word(unsigned int address)
{
    return (read_byte(address) << 8) | read_byte(address + 1);
}
static void write_byte(unsigned int address, unsigned char value) { ram[address & 65535] = value; }
static void write_word(unsigned int address, unsigned short value)
{
    write_byte(address, value >> 8);
    write_byte(address + 1, value);
}

static wheel_input_t sample(wheel_device_t *device, int axis)
{
    assert(SDL_JoystickSetVirtualAxis(device->joystick, 0, axis) == 0);
    return wheel_read(device, 1);
}

int main(void)
{
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    assert(SDL_Init(SDL_INIT_JOYSTICK | SDL_INIT_EVENTS) == 0);
    assert(wheel_is_adapter(0x289b, 0x0005));
    assert(!wheel_is_adapter(0x289b, 0x0006));
    assert(!wheel_is_adapter(0x045e, 0x0005));
    int index = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_WHEEL, 4, 16, 0);
    assert(index >= 0);
    /* Adopt a virtual device so the production sampler runs on SDL 2.0.14+,
       including the Ubuntu builder, before virtual descriptors gained VID/PID. */
    wheel_device_t device = {SDL_JoystickOpen(index), 1};
    assert(device.joystick);
    wheel_input_t input = sample(&device, -31740);
    assert(input.connected && !input.axis && !input.buttons);
    input = sample(&device, -129);
    assert(input.connected && !input.axis && !input.buttons);

    /* Recorded hardware endpoints reach full lock and centre remains still. */
    uint16_t buttons = 0;
    int steering = 0, throttle = 0, brake = 0;
    input = sample(&device, -31740);
    wheel_merge(&input, &buttons, &steering, &throttle, &brake);
    assert(steering == 127 && buttons == (1 << GBTN_LEFT));
    input = sample(&device, 32253);
    buttons = 0;
    wheel_merge(&input, &buttons, &steering, &throttle, &brake);
    assert(steering == -127 && buttons == (1 << GBTN_RIGHT));
    int previous = -32767;
    for (int axis = -32768; axis <= 32767; axis += 257) {
        input = sample(&device, axis);
        assert(input.axis >= previous && input.axis >= -32767 && input.axis <= 32767);
        previous = input.axis;
    }

    /* Exact physical capture: A B C X Y Z Start left/right paddles. */
    const int raw[] = {1, 2, 5, 0, 3, 4, 9, 13, 12};
    const int game[] = {GBTN_A, GBTN_B, GBTN_C, GBTN_X, GBTN_Y, GBTN_Z,
                        GBTN_START, GBTN_UP, GBTN_DOWN};
    for (unsigned i = 0; i < SDL_arraysize(raw); i++) {
        assert(SDL_JoystickSetVirtualButton(device.joystick, raw[i], 1) == 0);
        input = sample(&device, -129);
        assert(input.buttons == (1 << game[i]));
        assert(SDL_JoystickSetVirtualButton(device.joystick, raw[i], 0) == 0);
    }
    /* The other captured channels and synthesized direction buttons are ignored. */
    assert(SDL_JoystickSetVirtualAxis(device.joystick, 1, -32511) == 0);
    assert(SDL_JoystickSetVirtualAxis(device.joystick, 2, -24801) == 0);
    assert(SDL_JoystickSetVirtualAxis(device.joystick, 3, -32511) == 0);
    assert(SDL_JoystickSetVirtualButton(device.joystick, 10, 1) == 0);
    assert(SDL_JoystickSetVirtualButton(device.joystick, 11, 1) == 0);
    input = sample(&device, -129);
    assert(!input.axis && !input.buttons);

    /* An idle, connected wheel wins over a deflected Frame stick and triggers,
       while the Frame's Start/recenter and other face-button route remains usable. */
    buttons = (1 << GBTN_LEFT) | (1 << GBTN_UP) | (1 << GBTN_START);
    steering = 100; throttle = 255; brake = 200;
    wheel_merge(&input, &buttons, &steering, &throttle, &brake);
    assert(buttons == (1 << GBTN_START) && steering == ANALOG_STEERING_CENTER && !throttle && !brake);

    /* Exercise the real FAME steering hook: a centred wheel must command zero,
       rather than handing the last analog target back to the digital pad. */
    M68K_CONTEXT cpu = {0};
    cpu.read_byte = read_byte; cpu.read_word = read_word;
    cpu.write_byte = write_byte; cpu.write_word = write_word;
    analog_install();
    analog_clear_record();
    write_word(0xFFC000, 37);
    analog_set_input(steering, throttle, brake);
    assert(vrde_m68k_patch_hook(&cpu, 0x8894FA) == 0x8895BC);
    assert(read_word(0xFFC000) == 0);
    /* The same explicit centre survives recording/playback without changing
       the existing three-byte record or the pad's zero/fallback meaning. */
    write_word(0xFFC8C0, 0xC9A0);
    vrde_m68k_patch_hook(&cpu, 0x884D3A);
    analog_set_input(-100, 255, 0);
    vrde_m68k_patch_hook(&cpu, 0x88568A);
    write_word(0xFFC000, 37);
    assert(vrde_m68k_patch_hook(&cpu, 0x8894FA) == 0x8895BC);
    assert(read_word(0xFFC000) == 0);
    analog_clear_record();
    analog_set_input(0, 0, 0);
    assert(vrde_m68k_patch_hook(&cpu, 0x8894FA) == 0x8894FA);
    m68k_patch_clear();

    /* Focus loss and reconnects require a neutral wheel with released buttons. */
    assert(SDL_JoystickSetVirtualButton(device.joystick, 9, 1) == 0);
    input = wheel_read(&device, 0);
    assert(input.connected && !input.buttons && !input.axis);
    input = sample(&device, 32253);
    assert(!input.buttons && !input.axis);
    assert(SDL_JoystickSetVirtualButton(device.joystick, 9, 0) == 0);
    input = sample(&device, -129);
    assert(!input.buttons && !input.axis);
    input = sample(&device, 32253);
    assert(input.axis == 32767);
    assert(SDL_JoystickDetachVirtual(index) == 0);
    input = wheel_read(&device, 1);
    assert(!input.connected && !device.joystick);
    buttons = 1 << GBTN_B; steering = 17; throttle = 19; brake = 23;
    wheel_merge(&input, &buttons, &steering, &throttle, &brake);
    assert(buttons == (1 << GBTN_B) && steering == 17 && throttle == 19 && brake == 23);
    wheel_close(&device);
    SDL_Quit();
    puts("wheel input: PASS (physical mapping, travel, source priority, focus, disconnect)");
    return 0;
}
