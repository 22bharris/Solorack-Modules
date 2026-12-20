# Analog to Digital for SoloRack

A SoloRack module (SoloRack SDK v0.2) that does what the HetrickCV **Analog To Digital** module does in VCV Rack
([library page](https://library.vcvrack.com/HetrickCV/AnalogToDigital), [source](https://github.com/mhetrick/hetrickcv), CC0-1.0, Michael Hetrick):
it turns a continuous signal into eight gates that show the bits of its value. The code here is new, with the same arithmetic as the VCV module.
The panel is drawn for this module in the style of the [Shreds & Charades](https://github.com/ammar-mu/ShredsNCharades) panels (12 HP).

## Controls

- **IN**, **SCALE** (-1 .. 1, default 0.2), **OFFSET** (-5 .. 5, default 0)
- **MODE** button cycles UNI8 -> BOFF -> BSIG; **RECT** button cycles NONE -> HALF -> FULL; LEDs show the choice
- **SYNC** input: when a cable is patched, the signal is only converted on rising edges (sample and hold)
- **BITS 1-8** outputs, each with an LED

Processing: `IN (in volts) * SCALE + OFFSET`, then rectify (none; half = negatives become 0; full = absolute value), then
- UNI8: clamp to 0..1, 8 bit value
- BOFF: clamp to -1..1, shift to 0..1 (offset binary), 8 bit value
- BSIG: bit 8 = sign (set for negative), bits 1-7 = magnitude of the -1..1 value (7 bit)

SoloRack's CV scale is 1.0 = 10 V, so IN is multiplied by 10 to get the volts HetrickCV works with. Gates are 1.0 (10 V, as in HetrickCV).
With the default SCALE of 0.2, a 5 V (0.5) input gives full scale.

Differences from the VCV version: no polyphonic output (SoloRack runs one module instance per voice, and the eight bit outputs are
there already); no random/reset menu behaviour; the module defaults to "Always ON".

## Build and install

Same as Tonic: copy `source/*` and `win/AnalogToDigital.vcproj` into the SDK folder (the SDK's `Exports.cpp` and `ModulesMain.cpp` are replaced), build
Win32 -> `AnalogToDigital.dll` / x64 -> `AnalogToDigital.x64.dll`, put the DLL beside the `.ini` in the `AnalogToDigital` (or `.x64`) data folder, copy it into
SoloRack's `Modules` (`Modules.x64`). It appears in the Logic/Bit category. If the IDE won't open the old `.vcproj`, create a DLL project with the same files and
the settings used for Tonic (include `..\vstgui`, `/MT`, `Msimg32.lib`, defines `WIN32;NDEBUG;_WINDOWS;_USRDLL;VSTXSYNTH_EXPORTS;_CRT_SECURE_NO_DEPRECATE=1;IS_DLL_MODULES`).

## Status

Tested on Linux with g++ against a small stand-in for the SDK header (`test/stub`; `test/test_atd.cpp`): all three conversions and clamping, scale/offset, rectify,
button cycling and LEDs, sync edge handling, preset save/load. Not tested: compiling with Visual C++, running in SoloRack. Things I could not verify:
(1) that a kick button gives exactly one press edge per click (the code steps on the rising edge only, so a click should step the mode once);
(2) that `num_cables` on the SYNC patch point is how SoloRack tells a cable is connected (taken from the SDK's `PatchPoint`).

## Licence

The HetrickCV module is CC0-1.0; nothing is copied from it beyond its documented behaviour. `AnalogToDigitalKnob.png`, `...Button.png`, `...Led.png` are unmodified graphics from
ShredsNCharades/Skin, (c) Ammar Muqaddas, CC BY-SA 3.0. The panel is drawn here. The SDK's own licence applies to the SDK files this builds on.
