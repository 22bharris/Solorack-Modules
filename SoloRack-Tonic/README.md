# Tonic for SoloRack

A SoloRack module (built with the SoloRack SDK v0.2) that implements the behaviour of the
Rebel Technology **Tonic** Eurorack module, as modelled by the VCV Rack plugin
[rebel-tech-vcv](https://github.com/hemmer/rebel-tech-vcv). The code is new and only the
behaviour follows the hardware / VCV version. The panel is drawn for this module in the style of the
[Shreds & Charades](https://github.com/ammar-mu/ShredsNCharades) panels; its knob, button and LED graphics are taken from that project (see Licence).

## What it does

Six rows, each with a **gate input**, a **momentary button** and an **LED**. Every row that is on
(gate input high *or* button held) adds semitones to the **CV output**. The **gate output** is high
while any row is on.

| Row | Adds |
|-----|------|
| 1 (top) | knob: -6 … +12 semitones (19 steps, default 0) |
| 2 | +16 |
| 3 | +8 |
| 4 | +4 |
| 5 | +2 |
| 6 | -1 |

SoloRack uses 0.1 per octave (1.0 = 10 V), so one semitone is 0.1/12 on the CV output and the gate
output is 1.0. Gate inputs use a Schmitt trigger (on at 0.25, off at 0.15, SoloRack's `HIGH_CV`/`LOW_CV`).
Buttons are momentary and are never restored as "held" when a preset loads. The module defaults to
"Always ON" so the LEDs follow the buttons even with nothing patched.

Differences from the VCV version: VCV's polyphonic cables are not needed here, because SoloRack
handles polyphony by running one module instance per voice. The module is mono per instance.

## Files

```
source/Tonic.h, Tonic.cpp      the module
source/Exports.cpp             SDK exports, registering Tonic (from the SDK's Exports.cpp)
source/ModulesMain.cpp         SDK DllMain, calling Tonic::End() (from the SDK's ModulesMain.cpp)
win/Tonic.vcproj               SDK's TestModules.vcproj with Tonic.cpp/.h and output name Tonic(.x64).dll
Tonic/Tonic.ini + Skin/        data folder for 32-bit SoloRack
Tonic.x64/Tonic.x64.ini + Skin/  data folder for 64-bit SoloRack
tools/make_skin.py             regenerates the skins: draws the panel, builds the knob strip from Shreds & Charades graphics
test/                          logic test (see below)
```

## Build and install (Windows, Visual C++, as in the SDK documentation)

1. Get the SDK (`git clone https://github.com/ammar-mu/SoloRack-SDK`).
2. Copy `source/Tonic.h`, `source/Tonic.cpp`, `source/Exports.cpp`, `source/ModulesMain.cpp` into the SDK's
   `source/` folder (overwriting the two SDK files; keep `Modules.*` and `ModuleWrapper.*` untouched), and
   `win/Tonic.vcproj` into its `win/` folder.
3. Open `Tonic.vcproj` (the IDE will offer to convert it), choose Release and Win32 or x64 as for TestModules,
   and build. This produces `Tonic.dll` or `Tonic.x64.dll`.
4. Install like the SDK's TestModules: copy the `Tonic` folder (or `Tonic.x64`) into SoloRack's `Modules`
   (or `Modules.x64`) folder, and put the built DLL beside the `.ini`. The DLL looks for its skin in
   `Skin\<Small|Medium|Large>\` next to itself. The SDK document is ambiguous about whether the DLL
   sits in `Modules` or in the module folder; if the panel fails to load, try the other location.
5. Start SoloRack. "Tonic" appears under the CV source/processor category.

`TONIC_VENDOR_NAME` in `Tonic.h` (default "SoloRack Community") must match `Vendor =` in the `.ini`.

## Status: what has and hasn't been tested

- Tested: the module's logic (rows, sums, knob mapping, Schmitt trigger, preset load) compiles and passes
  `test/test_tonic.cpp` with g++, run against a small **stand-in** for `Modules.h` in `test/stub`.
  That checks my logic, not compatibility with the real SDK.
- Not tested: building with Visual C++ and loading in SoloRack. No Windows toolchain or SoloRack was
  available when this was written. I used only calls and signatures that appear in the SDK's
  `Modules.h` and TestModules example. Expect to fix small things on first build, and check the
  layout in the three skin sizes (the coordinates are defined once in `Tonic.cpp` and `tools/make_skin.py`).

## Licence

`TonicKnob.png` (19 frames of `knob_small_white.png`), `TonicButton.png` (`black_button_tiny.png`) and `TonicLed.png`
(`led_small_yellow.png`) come from ShredsNCharades/Skin, copyright Ammar Muqaddas, released under
[CC BY-SA 3.0](https://creativecommons.org/licenses/by-sa/3.0/). Those three files, and anything derived from them, stay under that licence.
The panel `Tonic.png` is drawn here and uses none of the Mutable Instruments panel artwork.

The VCV plugin is GPL-2.0-or-later; this module is independent code written from its observable behaviour.
The SDK's own licence (`License.txt`) applies to the SDK files this builds on, and VSTGUI keeps its licence.
"Tonic" and Rebel Technology are their owners' names; this is an unofficial community implementation.
