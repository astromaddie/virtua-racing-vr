# Steam Frame Linux ARM64

This branch provides a native OpenXR game path with independently projected
stereo geometry, tracked head poses and Frame controller actions. The original
menu/HUD artwork uses a separate compositor panel. The flat Enhanced build and
standalone ROM-free colour probe remain explicit entry points. See
[VR architecture](VR_ARCHITECTURE.md) for camera scale, controls and evidence.

## Build

The project Dockerfile supplies Ubuntu 22.04 ARM64 compiler, SDL2, OpenGL, X11,
zlib, CMake, and Python development tools. Build the image and mount the source
tree into it:

```sh
docker buildx build --platform linux/arm64 -t virtua-racing-vr-build .
docker run --rm --platform linux/arm64 \
  -v "$PWD:/work" -w /work virtua-racing-vr-build tools/build_frame.sh
docker run --rm --platform linux/arm64 \
  -v "$PWD:/work" -w /work virtua-racing-vr-build make -j2 build/vrdetrace test analogtest vrtest
```

`tools/build_frame.sh` refuses other host OS/architectures. It verifies the
OpenXR-SDK 1.1.63 source archive against its pinned SHA-256, builds its static
loader with tests and API layers disabled, and builds the ARM64 game and probe
with at most two compile jobs. `SDL2_CONFIG` can override the Makefile's
`sdl2-config` command; for example, `make SDL2_CONFIG='pkg-config sdl2'`.
The front end also builds with Ubuntu 22.04's SDL 2.0.20 headers. Newer SDL
versions add Joy-Con-specific menu hints, the default audio device's name in
the log, and Windows DPI hints; these optional calls are guarded for older
headers.

## Launch and game data

Create a ROM-free package with `python3 tools/package_frame.py`. Its source
snapshot and allowlisted files are hashed in `SHA256SUMS`, and build metadata
records the source revision, dirty paths, and builder-side dynamic dependency
closure. The root `LICENSE`, PicoDrive and YM2413 notices, OpenXR-SDK license,
and adapted G-Diffuser probe license are included. The package contains no ROM
or save data.

The VR entry point is `./launch-vr.sh [RAW_US_ROM_PATH]`; the explicit flat entry
point is `./launch-flat.sh [RAW_US_ROM_PATH]`. Launch through Steam so the
OpenXR action bindings and native controller runtime are available. The ROM is
read in place and is never copied or extracted. The accepted raw US image is
3,145,728 bytes with MD5 `72b1ad0f949f68da7d0a6339ecd51a3f` and SHA-1
`18dfdeb50780c2623e60a6587d7ed701a1cf81f1`. The launcher runs the Python
standard-library preflight before starting the game. With no argument, it uses
`Virtua Racing Deluxe (USA).32x` in
`${XDG_DATA_HOME:-$HOME/.local/share}/VirtuaRacingVR`. It changes the working
directory there, so `vrde.ini` and saves persist outside a resettable runtime.

The independent probe entry point is `./launch-openxr-probe.sh [SECONDS]`.
It needs a SteamVR OpenXR runtime and an Xlib/GLX OpenGL 4.3 context. Its default
run is eight seconds; accepted durations are 1 to 120 seconds. It uses
`xrWaitFrame` for pacing, locates both views at `predictedDisplayTime`, and
ends standby frames with zero composition layers. It never forces a render.

## Runtime boundary

The package targets SteamLinuxRuntime_4-arm64 and dynamically uses platform
SDL2, OpenGL/GLX, X11, zlib, and system C/C++ libraries; OpenXR's loader is
static. Package creation rejects unresolved builder dependencies and records
the complete `ldd` closure. Python 3 is required by the ROM preflight launcher.
The recorded closure is builder evidence; final target-runtime launch is a
separate check. The probe's successful build is likewise distinct from
runtime eye-colour confirmation.

## Finite diagnostics

For a one-shot Steam diagnostic, put exactly `45 0 1801` in
`$XDG_DATA_HOME/VirtuaRacingVR/vr-diagnostic.once` (using the default XDG path
above when unset). The fields are seconds, synthetic head yaw in degrees and
the emulated capture frame. The launcher consumes the file, runs the checked
menu/start inputs and captures `vr-eye0.bmp`, `vr-eye1.bmp`, `vr-hud.bmp` in the
persistent data directory, then exits. Use yaw 90 or 180 for the other views.
The next normal launch has no diagnostic request. Diagnostics do not alter
system audio/mute settings.

For host geometry/cadence checks inside the Linux ARM64 builder, mount the
user-owned ROM read-only and run from an empty evidence directory:

```bash
read -ra script < /work/tools/race_inputs.txt
Xvfb :88 -screen 0 1024x768x24 > /tmp/vr-xvfb.log 2>&1 &
export DISPLAY=:88
# Wait for the X server before launching.
sleep 1
VRDE_VR_DIAG_HZ=90 /work/build/vrde-vr --vr-diagnostic "${script[@]}" /rom/game.32x
```

The diagnostic is finite (1,801 frames by default). `VRDE_VR_DIAG_FRAMES`
changes that count; `VRDE_VR_DIAG_HZ` selects 60–144 synthetic display Hz.
The final frame must be an active race for the identity/geometry gate to pass.
These headless captures do not measure target-runtime display performance.

The VR performance target is 2160 × 2160 per eye at 120 Hz. Set this title’s
SteamVR refresh preference to 120 Hz before launch; the default swapchain size
is 2160. Confirm an actual 8.333 ms period in the runtime log.

## Saturn wheel

I added direct USB support for the Sega Saturn Arcade Racer through the
Raphnet Saturn Adapter 2.0 (`289b:0005`, `Saturn_Adapter_2.0`). Connect it to
the Frame before or during play. In the Steam shortcut's **Properties →
Controller**, choose **Disable Steam Input** for Virtua Racing VR. The game
opens the adapter directly with that setting. I checked this on a Steam
launch after the default setting routed the adapter through a virtual pad.

Centre the wheel and release its buttons
after connecting or returning from the Steam overlay. It takes over steering
and pedals until unplugged; the Frame controllers still provide their other
buttons and View/recenter. The flat build uses the same wheel input path.

| Wheel control | Game control |
|---|---|
| Wheel rotation | Analog steering; Left/Right in game menus |
| A / B / C | Pad A / B / C: brake, throttle, and the game's C action |
| X / Y / Z | Pad X / Y / Z camera views |
| Left / right paddle | Up / Down in game menus |
| Start | Start/pause |

The wheel has a 2% centre zone and reaches full steering at 96% of the USB
axis range. At centre it explicitly sets the game's steering target to zero,
including in replays. It uses analog steering even if the gamepad's Analog setting is
off. I read only axis 0 and the measured buttons, because the adapter reports
unused analog channels that can look like a held stick or trigger. The
adapter bypasses SDL's gamepad mapping even when one is available. The default
Raphnet button layout is required; custom adapter remaps need another capture.

I measured this wheel on macOS on 2026-11-04 with SDL 2.32.74: four axes,
sixteen buttons and no hat. Steering ran from -31740
to 32253 and returned to -129. The raw button indices were A=1, B=2, C=5,
X=0, Y=3, Z=4, Start=9, left paddle=13, right paddle=12. A second capture
confirmed X, Z and both paddles. This is USB input evidence on the Mac.

To repeat the input checks:

```sh
make -j2 wheeltest build/wheel_probe
./build/wheel_probe 60
```

The probe lists USB identity and initial axes, then records axis and button
changes for the requested duration (0–120 seconds). During a capture, centre
the wheel, turn to both stops and back, and press each labeled button once.
`wheeltest` uses SDL's virtual joystick driver to exercise the production
sampler and source merge: measured travel and buttons, ignored channels,
thumbstick/trigger priority, focus loss, release gating and disconnect fallback.
