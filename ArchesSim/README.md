# Sundive FPV 1.1 · Mac Flight Guide

[Noncommercial license](../LICENSE) · [Contact the author for written permission before commercial use](../COMMERCIAL.md)

For Apple silicon Macs running macOS 13 or later. First [build from source](#build-from-source), then double-click the app to launch it. Local builds use an ad hoc signature and are not notarized by Apple. The scene is rendered in real time with Metal. The app needs no network connection or source photographs at runtime.

[Main screen](previews/Home.jpg) · [Flying through a gate](previews/Flight.jpg) · [Calibration panel](previews/Map.jpg) · [Quad calibration](previews/Wizard.jpg) · [Mode 2 stick positions](previews/Mode2.jpg)

## Mode 2

**The left stick controls throttle and yaw. The right stick controls pitch and roll.** The top of the stick diagrams represents pushing a stick forward, and the bottom represents pulling it toward you. Calibrate by the physical stick movements below, regardless of your radio's channel order.

| Stick movement | Axis | Movement and flight response |
| --- | --- | --- |
| Left stick up/down | Throttle | Push up to add throttle: 0% at the bottom and 100% at the top. Hovering level takes about 40%. |
| Left stick left/right | Yaw | Move left to turn the nose left. Move right to turn it right. |
| Right stick up/down | Pitch | Push forward to lower the nose. Pull back to raise it. |
| Right stick left/right | Roll | Move left to bank left. Move right to bank right. |

On the [four-axis calibration screen](previews/Wizard.jpg), the **gold dot** marks the target stick position for each step, and the **teal bars** show live USB channel readings. After calibration, the **teal dots** on the [radio panel](previews/Map.jpg) follow the two sticks. During radio-controlled flight, the [two stick diagrams below the instruments](previews/Mode2.jpg) also show their live positions. Press **H** to hide all instruments. Press it again to restore them. Live stick positions are not shown during the cinematic route or playback.

## Connecting a radio for the first time

- **DJI FPV Remote Controller 2 or 3** — Power it on and connect it to the Mac with a USB-C cable that supports data. The simulator reads the joystick channels exposed by macOS. See DJI's [simulator guide](https://support.dji.com/help/content?customId=01700008917&lang=en&paperDocType=ARTICLE&re=PL&spaceId=17) for reference. This app does not use DJI-specific drivers.
- **HelloRadio V14** — Connect through its data port and select USB Joystick (HID). We recommend starting with [EdgeTX Classic mode](https://manual.edgetx.org/color-radios/model-settings/model-setup/usb-joystick). If you have changed the model's mixes, remap the axes as described below.

### Six-step calibration

Press **C** to open the radio page. If multiple devices are connected, use the left and right arrow keys on the first row to select one. Select “Four-Axis Calibration” (四轴校准) and press **Return** to begin. At each step, **hold the stick positions shown in the table, then press Return**. At step 6, trace all four corners before confirming.

| Step | Left stick | Right stick |
| --- | --- | --- |
| 1 · Record starting position | Pull to the midpoint of the bottom edge | Center |
| 2 · Maximum throttle | Push to the midpoint of the top edge | Center |
| 3 · Roll right | Return to the midpoint of the bottom edge | Move horizontally to the far right |
| 4 · Pitch forward | Hold at the midpoint of the bottom edge | Push from center to the midpoint of the top edge |
| 5 · Yaw right | Keep throttle at minimum and move along the bottom edge to the lower-right corner | Center |
| 6 · Record full range | Trace all four corners, ending at the midpoint of the bottom edge | Trace all four corners, ending at center |

If a step does not pass, return to the step 1 stick position, then move only the axis requested by the current prompt. If step 6 does not pass, slowly trace each stick around its edges once more, return to the starting positions, and press Return. Press **Esc** to cancel calibration.

### Check directions and take off

1. **Check the channel bars.** Throttle should span 0–100%. The other three axes should be near 0 when centered. Moving the right stick right, the right stick forward, and the left stick right should show positive roll, pitch, and yaw values, respectively. Select a channel and press **X** to reverse it. Use the arrow keys to assign a different axis. Reassigning an axis resets its calibration range, so recalibrate that axis afterward.
2. **Bind a mode switch if needed.** Set the switch to self-level mode and press **K**. Keep both sticks still and move only the target switch to manual mode. Confirm that self-level reads negative and manual reads positive. Select the switch and press Delete to unbind it. Only switches reported by the system can be bound. If no switch is available, press **Tab** to change modes.
3. **Select “Save and Enable Radio” (保存并启用遥控器), then enter “Free Flight” (自由飞行).** The scene starts in the air. Pull the left stick all the way down to minimum until the throttle prompt appears, then slowly raise it to about **40%** and adjust to hover. After each reset, lower and raise the throttle again. The game pauses automatically if the radio disconnects. After reconnecting, press **Esc** to resume, or switch to keyboard controls on the **C** page.

Configuration is stored locally and keyed by device and USB port. Check calibration again if you change ports. If the display stays on “Waiting for connection,” check the data cable, port, and that the radio is powered on. The app cannot read a radio if the Mac does not expose at least four independent analog axes.

## Manual and self-level modes

| Mode | Pitch and roll | Throttle |
| --- | --- | --- |
| Self-level (ANGLE) | The sticks set the tilt angle. Centering them levels the quad while preserving momentum. The usual tilt limit is 45°. | Radio throttle passes through directly. The pilot controls altitude. |
| Manual (ACRO) | The sticks set rotation rate, allowing inverted flight and flips. Centering them stops rotation and holds the attitude. Camera angle is 18°. | Radio throttle passes through directly. Add throttle as needed when tilted. |
| Assisted flight | Default for keyboard or standard gamepad. Centering the controls slows the quad to a hover. | Up/down controls vertical speed. |

Without a bound switch, the radio defaults to self-level. You can also change “Takeoff Mode” (起飞模式) on the radio page. In flight, press **Tab** to toggle between manual and self-level, or **L** to return to self-level. When a switch is bound, use it to change modes. If a three-position switch is reported on one axis, low selects self-level, high selects manual, and the middle position keeps the current mode. If each switch position is reported as a separate button, use the positive and negative values shown in the “Mode Switch” (模式开关) row to check its direction.

In any mode, hold **Space** to brake and level out. When using a radio, throttle follows the left stick again as soon as you release Space.

## Flying and timing

- **Free Flight** starts 35 meters in front of Delicate Arch by default. In keyboard-assisted mode, hold **W** for about two seconds to fly through it. Press **1–6** to switch among the South Window, North Window, main and side spans of Double Arch, Landscape Arch, and Delicate Arch.
- **Six-Gate Time Trial** follows the gold guide points through six openings. Passing through a gate sets a checkpoint. A collision or pressing **R** to reset adds a 2-second penalty. Press **Shift + R** to restart the timer. Your best time is saved locally.
- **Movie Route** follows the original footage from the beginning for 84 seconds. Press **V** to start. Press **1–6** to jump to the approach to each gate. Press Space or provide directional input on the keyboard to take over. With a radio enabled, lower throttle and then raise it to take over.
- Press **J** to watch the last 10 seconds of manual flight at half speed. Press **J** again to return. Resetting clears the current playback.

| Keys | Function |
| --- | --- |
| W / S, A / D | Forward/back and left/right in assisted mode. Pitch and roll in self-level or manual mode |
| ← / →, ↑ / ↓ | Yaw and vertical movement. In self-level or manual mode, the up/down arrows increase or decrease throttle, which holds when released. |
| Shift, Space, R | Speed up or increase response, brake, reset |
| L, Tab | **L** switches between self-level and assisted. **Tab** switches between manual and the previous mode |
| C, ?, O, Esc | Radio, controls guide, settings, pause or back |
| H, M | Show/hide instruments, mute |
| P, F, B, T | Resolution, diagonal field of view, motion blur, target frame rate |
| Control + Command + F, Command + Q | Full screen, quit |

With a standard gamepad, the left stick controls vertical movement and yaw. The right stick controls pitch and roll. **A** brakes, **RT** speeds up, **X** resets, **Y** changes flight mode, and **B** pauses. To use a standard gamepad, first select “Use Keyboard or Standard Gamepad” (使用键盘或普通手柄) on the **C** page.

## Scene and validation

The simulator reuses the Sundive 3D mesh, textures, sky, lighting, and camera path. Distances among the six landmarks have been compressed. Shrubs and decorative gravel do not collide. The flight area is centered on the scene with a radius of about 2.4 km. The altitude limit is 540 scene-coordinate meters. For simulation practice only. AGL at the lower-left of the instruments is the vertical distance to the nearest surface below.

Physics runs at 240 Hz. The default resolution is 2560 × 1440, with a target of 60 fps. Short tests on an M4 Max reached about 60 fps. At high load, press **P** to change resolution. 4K and 120 fps are separate options. Actual performance depends on GPU load and display refresh rate.

Eight test groups cover flight physics, radio control, collisions, the course, audio, calibration, device enumeration, and end-to-end integration.

- **Mode 2 calibration and directions** used simulated USB HID data to cover standard AETR order, remapped channels, reversal, and center offset. Two input configurations completed all six calibration steps, and stick directions on all four axes were checked in self-level and manual modes. Low-throttle takeoff protection, mode-switch binding, disconnection, and reconnection were also tested.
- **Gate-passage tests** used the full scene collision mesh and simulated stick inputs, starting at the default point 35 meters in front of Delicate Arch with 42.7% throttle. In self-level mode, holding the right stick forward passed through the gate in 4.379 seconds. In manual mode, briefly pushing the right stick forward and then centering it passed through in 4.433 seconds. Both flights continued for more than 8 meters with no collisions.
- **Hardware validation** was limited to the Mac side. DJI FPV Remote Controller 2, DJI FPV Remote Controller 3, and HelloRadio V14 were not connected during testing. Recognition, channel reporting, and control feel for these devices and their firmware combinations on Mac have not yet been verified.

## Build from source

Source code is in this directory and depends on geometry and camera headers in the neighboring Arches directory. Runtime assets are included in `Assets`. No photographs need to be prepared. After installing the Xcode Command Line Tools, run the following commands from this directory to build a new app copy and run the tests.

```zsh
zsh build.zsh "$PWD/Sundive-FPV-local-build.app"
zsh tests/run.zsh
```

Append `--gpu` to run offline system-mix and Metal benchmark tests. The build script stops if an app with the same name already exists, to avoid overwriting it. The app bundle does not include source photographs or the full video.

## Optional tools

Run these commands from the `ArchesSim` directory. Recording requires an available Metal device.

- `zsh tests/demo.zsh` exports a 14-second flight demo to this directory. The first two segments use preset arrow-key inputs. The final segment follows the cinematic route.
- `zsh Show/record.zsh` exports a 20-second Mode 2 demo and prints the video path in a temporary directory when finished. The same directory contains the stick-position log, `sticks.csv`. Both demos render offline at 1080p and 60 fps.
- Recording uses `Show/score/score.wav` directly. To regenerate the music, first install NumPy and SciPy, then run `python3 Show/score/score.py`. This command overwrites that WAV file.
- `zsh pack.zsh /path/to/layers /path/to/new.lzfse` creates a new texture pack from five JPEGs you provide, named `mountains.jpg`, `valley.jpg`, `arch.jpg`, `sandstone.jpg`, and `ground.jpg`, in that order. Sampling regions correspond to the original scene. See `sampler.h` and the Metal shaders in `Assets`. Packing preserves the pixels in the sampled regions, so check that their contents are suitable for public release. This step is not needed to build the game.
