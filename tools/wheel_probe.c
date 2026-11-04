/* Read-only SDL joystick inventory/capture. No window, game or device writes. */
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
    int seconds = argc > 1 ? atoi(argv[1]) : 0;
    if (seconds < 0 || seconds > 120) return 2;
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    if (SDL_Init(SDL_INIT_GAMECONTROLLER | SDL_INIT_EVENTS) < 0) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    setvbuf(stdout, NULL, _IOLBF, 0);
    for (int i = 0; i < SDL_NumJoysticks(); i++) {
        SDL_Joystick *joy = SDL_JoystickOpen(i);
        if (!joy) continue;
        char guid[33];
        SDL_JoystickGetGUIDString(SDL_JoystickGetGUID(joy), guid, sizeof(guid));
        printf("id=%d name=%s vid=%04x pid=%04x guid=%s axes=%d buttons=%d hats=%d gamepad=%d\n",
               SDL_JoystickInstanceID(joy), SDL_JoystickName(joy), SDL_JoystickGetVendor(joy),
               SDL_JoystickGetProduct(joy), guid, SDL_JoystickNumAxes(joy),
               SDL_JoystickNumButtons(joy), SDL_JoystickNumHats(joy), SDL_IsGameController(i));
        SDL_JoystickUpdate();
        for (int axis = 0; axis < SDL_JoystickNumAxes(joy); axis++)
            printf("initial axis=%d value=%d\n", axis, SDL_JoystickGetAxis(joy, axis));
    }
    Uint32 start = SDL_GetTicks();
    while (SDL_GetTicks() - start < (Uint32)seconds * 1000) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            double elapsed = (SDL_GetTicks() - start) / 1000.0;
            if (event.type == SDL_JOYAXISMOTION)
                printf("%.3f id=%d axis=%d value=%d\n", elapsed, event.jaxis.which,
                       event.jaxis.axis, event.jaxis.value);
            if (event.type == SDL_JOYBUTTONDOWN || event.type == SDL_JOYBUTTONUP)
                printf("%.3f id=%d button=%d %s\n", elapsed, event.jbutton.which,
                       event.jbutton.button, event.jbutton.state ? "down" : "up");
            if (event.type == SDL_JOYHATMOTION)
                printf("%.3f id=%d hat=%d value=%d\n", elapsed, event.jhat.which,
                       event.jhat.hat, event.jhat.value);
        }
        SDL_Delay(5);
    }
    SDL_Quit();
    return 0;
}
