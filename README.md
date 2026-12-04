# Dynamic Height

Lowers the player's collision when crouching in Fallout 4, so you fit under things you visibly fit under. It's driven by the vanilla crouch animation: no new animations, nothing replaced.

Standalone rebuild of the "Dynamic Height" feature from **Uneducated Shooter** by jarari, without its leaning, weapon inertia or camera changes. The original source isn't available anymore, so this was reconstructed from the released DLL and PDB, with jarari's permission.

## How it works

* **Every frame** it measures how tall the player currently is from the third-person skeleton, which the vanilla animations drive even in first person: the higher of the `HEAD` and `Pelvis` bones, plus a small buffer, above the player's feet. That's compared with the skeleton's standing bounding box (`BBX`).
* **Every physics step** (`bhkCharacterController::IntegrateStepImpl`) it eases the vertical scale of the player's collision shape toward that height. Going from standing to crouched takes about 0.15 s. It shifts the shape down so your feet stay on the ground, then refreshes the shape's bounds.
* It holds standing height during loading screens and snaps back when the player's 3D is rebuilt or a save loads.

### Performance

* While standing it does almost nothing: a few pointer checks per frame, and the physics hook returns immediately.
* The bones are looked up once when you crouch (and again only if the skeleton is rebuilt), not every frame.
* The collision shape is only touched while it's actually changing size.

### Game versions

Built on [jarari's multi-runtime CommonLibF4 fork](https://github.com/jarari/CommonLibF4), the same library Uneducated Shooter uses, which carries OG, NG and AE addresses. A few OG specifics:

* OG's F4SE (0.6.23) has no per-frame "permanent task", so on OG the plugin's main and UI task queues take turns to run once per frame.
* On OG the player is found through the address F4SE 0.6.23 itself uses for it.
* The plugin exports `F4SEPlugin_Query` for OG's plugin loader, alongside the version data NG/AE's loader reads.

### Differences from Uneducated Shooter

* Standing keeps exactly the vanilla collision: if your measured height is at least `fStandingRatio` (0.85) of the standing bounding box, nothing is changed. It never makes the collision taller than vanilla either.
* Reads the collision shape's own vanilla transform as the baseline instead of hard-coding it.
* Keeps a separate original function per controller type, fixing a rare mix-up in the original if the player's controller type changed.

## Requirements

One DLL for every version of the game:

* Fallout 4 **1.10.163 (OG)**, **1.10.984 (Next Gen)** or **1.11.x (Anniversary Edition)**
* F4SE for your game version (0.6.23 for OG)
* Address Library for F4SE Plugins, the version for your game
* Don't use it together with Uneducated Shooter's own Dynamic Height. Either uninstall Uneducated Shooter or set `bdynamicHeight=0` in its MCM.

## Settings (`DynamicHeight.ini`)

| Setting | Default | Meaning |
|---|---|---|
| `bEnabled` | 1 | Turn the feature on or off |
| `fMinHeight` | 20.0 | Lowest the measured height may go (game units) |
| `fHeightBuffer` | 4.0 | Headroom added above the HEAD / Pelvis bones |
| `fHeightDiffThreshold` | 5.0 | Ignore height changes smaller than this, to stop jitter |
| `fStandingRatio` | 0.85 | Measured height ÷ standing box at or above this counts as standing (vanilla collision). The log prints your ratio each time you go from standing to crouched and back |

The defaults are the same as Uneducated Shooter's. The ini is read when the game starts and again every time a save loads, so changes apply on the next load. A setting that's missing or has an invalid value uses its default, and the log says so.

## Building

```bat
git clone --recurse-submodules -b agent/fix-bhk-pickdata-ae https://github.com/jarari/CommonLibF4 lib/commonlibf4
git -C lib/commonlibf4 checkout bd6b320765b53842b935083831ca90b095790a51
git -C lib/commonlibf4 submodule update --init --recursive
xmake build -y
```

GitHub Actions builds the mod automatically on every push. The zip is on the `dist` branch and in the Actions artifacts.

## Credits

* **jarari**: original author of Uneducated Shooter and its Dynamic Height feature. Released as a standalone mod with their permission.
* **ByteSix**: idea, testing and Nexus release.
* **ThisBelgian**: development.
* Reverse engineering and code written with AI assistance (Claude).
* Built on [CommonLibF4](https://github.com/libxse/commonlibf4) by the libxse team, via jarari's multi-runtime fork.

## License

GPL-3.0, same as CommonLibF4.
