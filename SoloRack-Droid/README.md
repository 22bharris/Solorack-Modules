# Droid for SoloRack (unofficial)

SoloRack modules (SoloRack SDK) that run real **DROID `droid.ini` patches**, using the engine of
[vyger/voidbot](https://github.com/vyger/voidbot), a VCV Rack emulation of the DROID system by
Der Mann mit der Maschine. The engine (parser, circuits, register model) is voidbot's, unchanged;
the SoloRack side (modules, panels, controller linking) is new.

> Not affiliated with, or endorsed by, Der Mann mit der Maschine. "DROID" is their trademark.

## Modules (first version)

| Module | What it is |
|---|---|
| **DroidMaster** | Runs a patch: 8 CV inputs (I1-I8), 8 CV outputs (O1-O8), a status screen, LOAD and RELOAD buttons |
| **DroidP2B8** | 2 pots, 8 buttons with LEDs |
| **DroidP4B2** | 4 pots, 2 buttons with LEDs |
| **DroidP10** | 10 pots |
| **DroidS10** | 2 eight-position rotaries (S1, S2, values 0-7) and 8 three-position toggles (S3-S10, values 0/1/2) |
| **DroidG8** | 8 gate inputs and 8 gate outputs (5 V) with LEDs |

All six live in one DLL (`Droid.dll` / `Droid.x64.dll`). The master is in the Sequencer category, the others in Other.

### Not in this version

MASTER18, B32, E4, M4 (motor faders), DB8E (display), P8S8, X7 and all MIDI. A patch that declares them still loads and runs
(their registers just stay at 0) and the master's screen says so. voidbot's three out-of-scope circuits
(`firefacecontrol`, `outputcalibrator`, `sinfonionlink`) are not available either. Buttons are momentary only
(no Shift-chord or latch like the VCV version).

## How it works in SoloRack

- **Patch:** the master starts on a built-in patch (eight sine LFOs, one per output, +-5 V). Press **LOAD** to pick a `droid.ini`
  (Windows file dialog); **RELOAD** re-reads the same file after you edit it. A patch that fails to load is refused and the old one keeps
  running; the ERR LED lights and the **screen** shows the reason (click the screen to step through messages). The patch text is
  stored in SoloRack presets/patches (up to 96 000 bytes; longer ones are stored as a path and re-read).
- **Chain:** SoloRack modules don't know their neighbours, so instead of "to the right of the master" each controller has a
  **CTRL NO.** knob (1-16): its number in the chain, the `1` in `P1.2`. The patch must declare the controllers in that order
  (e.g. `[p2b8]` then `[p4b2]` means P2B8 = 1, P4B2 = 2). A controller whose number and type match the patch lights its LINK LED;
  otherwise it does nothing, and the master screen lists each declared controller as LINKED or MISSING. G8s have their own **NO.** knob (1-4): the first is `G1.x`.
- **Levels:** 1.0 = 10 V, as DROID registers are. Outputs are clamped to +-10 V; G8 outputs give 5 V when the register is >= 0.1; G8 inputs read high at 0.75 V.
- **Speed:** the engine runs at the hardware's 6000 ticks per second, stepped from the sample clock.
- Only one master is active per SoloRack session (further masters show INACTIVE); that's because all modules share one engine.

## Files

```
engine/            voidbot's engine, unmodified (GPL-3.0). engine/gen is generated from the DROID Forge's firmware tables
source/dr_system.* facade: the only file that touches the engine; shared controller registry, patch loading, ticking
source/DroidModules.*  the six SoloRack modules + status screen
source/Exports.cpp, ModulesMain.cpp   SDK exports / DllMain for all six modules
win/Droid.vcproj   project file (engine files carry a per-file /std:c++17 option)
Droid/, Droid.x64/ data folders: Droid.ini + Skin/
patches/           sample patches (controllers-demo.ini is mine; mine-01-clock-divider.ini is voidbot's)
tools/make_skin.py draws the panels and builds the knob strips; tools/build_test_system.sh runs the tests
test/              facade test and module test (against a stand-in SDK header)
```

## Build and install (Windows)

1. Get the SoloRack SDK (`git clone https://github.com/ammar-mu/SoloRack-SDK`).
2. Copy `source/*`, `engine/`, and `win/Droid.vcproj` into the SDK folder so that `win\Droid.vcproj` sees `..\source`, `..\engine`, `..\vstgui`.
   Keep the SDK's `Modules.*` and `ModuleWrapper.*` (this replaces the SDK's `Exports.cpp` and `ModulesMain.cpp`).
3. The engine is **C++17**: use Visual Studio 2017 (15.7) or newer. Only the engine files and `dr_system.cpp` need `/std:c++17` (the project sets it per file); leave the SDK files on the default. If your IDE
   will not open the old `.vcproj`, make a new DLL project with the same files, include directories `..\vstgui;..\source;..\engine\src;..\engine\gen;..\engine`, defines
   `WIN32;NDEBUG;_WINDOWS;_USRDLL;VSTXSYNTH_EXPORTS;_CRT_SECURE_NO_DEPRECATE=1;IS_DLL_MODULES`, `/MT /EHsc`, libraries `Msimg32.lib comdlg32.lib`, and set the engine files to C++17 in their properties. Build Win32 -> `Droid.dll`, x64 -> `Droid.x64.dll`. (Compile time is a few minutes because of the ~90 circuit files.)
4. Copy the `Droid` (or `Droid.x64`) folder into SoloRack's `Modules` (`Modules.x64`) and put the DLL beside `Droid.ini`, as for the other modules.
5. Try it: add DroidMaster (it runs the built-in LFOs), then LOAD `patches/controllers-demo.ini`, add a DroidP2B8 (number 1) and a DroidP4B2 (number 2).

## Status

- Tested on Linux with g++: the facade with the real engine (patch loading and refusal, controller registers P/B/S, LEDs, G8 in/out, linking,
  release, the shipped patches) and the module classes against a small **stand-in** for the SDK header (tick rate about 6000/s, linking, number changes,
  presets, one active master). This checks my logic, not compatibility with the real SDK.
- Not tested: building with Visual C++ (the engine is standard C++17 with no GCC extensions that I could find, but I couldn't try MSVC), loading in SoloRack,
  the file dialog, how the panels look in SoloRack. I could not verify that a kick button gives exactly one press edge per click (the code steps on the rising edge only), or how
  a stepped ModuleKnob reports values (the code assumes the value runs 0..1 over the frame count).
- CPU use of heavy patches is unmeasured.

## Licence

The engine is GPL-3.0-or-later (voidbot, (c) Chris Jones; see `LICENSE`, `NOTICE`); this module links it, so **the whole is GPL-3.0**. If you distribute built
DLLs you must provide this source. `engine/gen` is generated from the DROID Forge's `droidfirmware.json` (GPL-3.0, Der Mann mit der Maschine / Zarkuun).
Panels are drawn here and use none of the Forge/voidbot faceplate art. The knob, button and LED graphics (`DroidKnob`, `DroidNumKnob*`, `DroidRotary8`, `DroidButton`, `DroidLed`)
are from [ShredsNCharades](https://github.com/ammar-mu/ShredsNCharades)/Skin, (c) Ammar Muqaddas, CC BY-SA 3.0 (the numbered knobs are frames of that knob with digits added).
Check that the SoloRack SDK's licence suits GPL distribution.
