# OpenRGB Extra Effects Plugin

49 software lighting effects for OpenRGB, in one plugin with its own **Extra Effects** tab (with a search box).

### Original 9

| Effect | What it does | Options |
|---|---|---|
| Aurora Borealis | Slow green/teal/purple curtains drifting across | 3 colors, sky color, curtains, shimmer |
| Candle Flicker | Warm, independent flicker per LED with gusts | flame color, flicker, wind gusts, sync |
| Ocean Waves | Layered rolling waves with foam on crests | deep/shallow/foam colors, wave size, foam |
| Ripple / Raindrops | Rings expanding from random drop points | drop rate, ring width, random/custom color, background |
| Bouncing Balls | Gravity balls bouncing (and off walls on keyboards) | 1–10 balls, bounciness, trail, rainbow/custom |
| Meteor Shower | Comets with sparkling, fading tails | density, tail length, sparkle, colors, direction |
| Matrix Code Rain | Falling green streaks with bright heads | rain/head color, density, tail length, glitch |
| Heartbeat | Lub-dub pulse, optional spread from center | BPM (40–180), colors, second beat, spread |
| Police Strobe | Red/blue strobe bursts | 2 colors, halves/whole/quadrants, flashes, white burst |

### 40 more

| | | | |
|---|---|---|---|
| Fire | Lava Lamp | Plasma | Game of Life |
| Fireworks | Snowfall | Fairy Lights | Rainbow Vortex |
| Thunderstorm | Larson Scanner | Theater Chase | Rainbow Rings |
| Glitter | Confetti | DNA Helix | Block Stack (Tetris-style) |
| Snake (plays itself) | Pong (AI vs AI) | Fake Equalizer | Radar Sweep |
| Color Wipe | Gradient Scroll | Kaleidoscope | Noise Clouds |
| Fireflies | Lighthouse | Strobe | Candy Cane |
| Interference | Embers | Waterfall | Checkerboard |
| Pixel Dissolve | Loading Bar | Thermal | Pendulum Wave |
| Galaxy Swirl | Christmas Lights | Glitch | Neon Sign |

Each has its own options (colors, density, palettes, modes...). Strobe flashes quickly; keep that in mind if
anyone around is sensitive to flashing light.

Global controls: device checklist, Start/Stop, speed (0.25x–4x), brightness, frame rate (5–60 fps),
reverse LED strips, start automatically with OpenRGB. Settings are saved automatically, and the
current effect is stored in OpenRGB profiles (saving a profile while an effect runs restores it on load).

Keyboards and other matrix zones use their real key layout (2D). Strips, fans and RAM are treated
as a line; Matrix Rain and Bouncing Balls run along the strip as if it were vertical.

## Requirements

* **OpenRGB 1.0 or 1.1** (plugin API version 5). It will not load in 0.9 or the 1.0 release candidates.
* The plugin must be built with the same Qt major version and compiler as your OpenRGB:
  official Windows builds use **Qt 6.8.3 + MSVC 2022, 64-bit**.

## Install

| OS | Copy the plugin file to |
|---|---|
| Windows | `%APPDATA%\OpenRGB\plugins\OpenRGBExtraEffectsPlugin.dll` |
| Linux | `~/.config/OpenRGB/plugins/libOpenRGBExtraEffectsPlugin.so` |

Restart OpenRGB, then open the **Extra Effects** tab (enable it under Settings → Plugins if needed).
Stop any other effects plugin (or OpenRGB's own hardware effects) on the same devices to avoid fighting.

## Build

### Easiest: GitHub Actions (gives you the Windows DLL)
Push this folder to a GitHub repo. The included workflow (`.github/workflows/build.yml`) builds
the Windows DLL with Qt 6.8.3/MSVC 2022 and a Linux `.so`. Download them from the run's **Artifacts**.

### Windows, locally
1. Install Visual Studio 2022 (C++ workload), Git, and Qt **6.8.3** "MSVC 2022 64-bit" (Qt online installer).
2. Open **x64 Native Tools Command Prompt for VS 2022** in this folder and run:
   ```bat
   build-windows.bat C:\Qt\6.8.3\msvc2022_64
   ```

### Linux
```bash
sudo apt install git build-essential qt6-base-dev qt6-base-dev-tools   # Debian/Ubuntu
./build-linux.sh     # builds and copies to ~/.config/OpenRGB/plugins
```

The scripts fetch the OpenRGB `release_1.1` headers into `OpenRGB/` (headers only; nothing from
OpenRGB is linked). For a different OpenRGB version, check out that tag instead.

## Adding your own effect

Each effect is one class in `src/Effects.cpp`: subclass `xfx::Effect`, implement
`render(frame, params, canvas)` writing colors into the zone canvas, and add an entry
(name, description, parameter list) to `registry()`. The UI builds sliders, color pickers,
checkboxes and dropdowns from the parameter list automatically.

## License
GPL-2.0-or-later (it includes OpenRGB's GPL plugin headers).
