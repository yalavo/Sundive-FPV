![Sundive FPV — Flight Simulator for Mac](Sundive-FPV.jpg)

# Sundive FPV

In 2009 I photographed the sandstone arches of southern Utah. Seventeen years later, I wanted to see what was on the other side of the frame. I used GPT-6.3 Astra Ultra to turn those photos into a flight simulator for Apple Silicon Macs.

**Source available for noncommercial use.** Commercial use requires prior written permission from [@yalavo](https://github.com/yalavo). [Read the license](LICENSE) · [Request commercial permission](COMMERCIAL.md)

![Flying toward Delicate Arch in Sundive FPV](ArchesSim/previews/Flight.jpg)

## First flight

You'll need an Apple Silicon Mac running macOS 13 or later and the Xcode Command Line Tools. Clone or download this repository, open a terminal in its root directory, then run

```zsh
zsh ArchesSim/build.zsh "$PWD/Sundive FPV.app"
open "Sundive FPV.app"
```

The build creates an ad hoc signed app and stops if the destination already exists. The app runs offline. All required textures, shaders and audio are included. The interface is in Chinese. See the [English flight guide](ArchesSim/README.md) for controls, calibration and troubleshooting.

Choose **自由飞行** (Free Flight) and hold **W** to pass through Delicate Arch. Press **R** to reset or **1–6** to try the six approaches. Pick **六门计时** (Time Trial) to race the clock. Press **V** for the cinematic route.

## Fly with a transmitter

Press **C** to calibrate a USB HID radio. The default layout is **Mode 2**. The left stick controls throttle and yaw, the right stick controls pitch and roll. Use **Tab** to switch between ACRO (rate control) and ANGLE (self-leveling). In both modes, you control the throttle. Keyboard and gamepad controls are also available.

![Mode 2 stick positions during a simulated flight](ArchesSim/previews/Mode2.jpg)

macOS must expose four independent analog axes. Tests cover simulated HID input, axis remapping and disconnection. Physical DJI FPV Remote Controllers 2 and 3 and the HelloRadio V14 have not been verified.

## How the world was built

The photographs informed the silhouettes and surface textures. The geometry extends beyond the camera views, with the distances between landmarks compressed to keep the course flyable. This is an artistic reconstruction of Arches National Park. The original photo collection is not included.

| Directory | What's inside |
| --- | --- |
| [Arches](Arches) | Sandstone geometry, terrain, camera paths and video encoder |
| [ArchesSim](ArchesSim) | 240 Hz flight physics, collision detection, Metal rendering and input |
| [Assets](ArchesSim/Assets) | Shaders, textures, icon and launch artwork |
| [tests](ArchesSim/tests) | Physics, collision, race, audio and controller tests |
| [Show](ArchesSim/Show) | Scripted demo flight, stick telemetry and music |

## Tests and demo capture

```zsh
zsh ArchesSim/tests/run.zsh
zsh ArchesSim/tests/run.zsh --gpu
zsh ArchesSim/Show/record.zsh
```

The second command runs additional tests on a Metal device. The last command renders a 20-second, 1080p60 flight and writes the stick inputs to a CSV file. A scripted pilot drives the simulator for this recording.

## License

© 2026 [yalavo](https://github.com/yalavo). The [Sundive FPV Noncommercial License 1.0](LICENSE) permits noncommercial use, modification and sharing under its terms. Retain the license, notices and credits, identify changes and preserve the same terms for the project and its derivatives when redistributing.

**For commercial use, contact [@yalavo](https://github.com/yalavo) and obtain separate written permission in advance.** This includes commercial integration, resale, paid training and monetized content. [Commercial licensing and contact](COMMERCIAL.md)
