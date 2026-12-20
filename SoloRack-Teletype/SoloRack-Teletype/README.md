# Teletype for SoloRack

A SoloRack module (SoloRack SDK v0.2) that runs the **Teletype** scripting engine from monome's
[teletype](https://github.com/monome/teletype) firmware, as packaged for VCV Rack in
[Dewb/monome-rack](https://github.com/Dewb/monome-rack). The engine (parser, ops, scenes) is the real
Teletype C code, unmodified in behaviour; the screen and keyboard handling are a **new, simplified text UI**
written for this port. It is not a copy of the firmware's OLED UI, and the hardware's front-panel keyboard is replaced by your computer keyboard.

## Panel

- Screen (40 x 10 characters), with four pages: LIVE, EDIT, PATTERN, SCENE
- 8 trigger inputs: a rising edge runs script 1-8
- IN (0-10 V reading, as on the hardware) and PARAM knob, both readable from scripts as `IN` and `PARAM`
- 4 TR outputs (A-D, 8 V gates) and 4 CV outputs (1-4)  - 0 to 10 V, 14 bit, with `CV.SLEW`
- PAGE button: cycles the screen page. Click the top line of the screen to do the same.
- The module defaults to "Always ON" so the metro, delays and pulses keep running.
- ii, grid and the dashboard are not available (those ops are accepted and do nothing).
  SoloRack CV is 0.1 per octave (1.0 = 10 V), so Teletype's `N`/`CV` values map 1:1 to the hardware voltage.

## Keyboard (click the screen first)

| Key | Action |
|---|---|
| TAB / Shift+TAB | next / previous page |
| F1-F8, F9, F10 | run script 1-8, M, I |
| F11 | metro on/off |
| LIVE | type a command, ENTER runs it, Up/Down = history |
| EDIT | PgUp/PgDn choose script (1-8, M, I), Up/Down line, ENTER store line, INS insert, Ctrl+D delete line, Alt+F1-F10 jump to script |
| PATTERN | arrows move, type a number and ENTER, Ctrl+E set length, PgUp/PgDn scroll |
| SCENE | ENTER load, Ctrl+S save as `scene_NNN.txt`, Ctrl+N new scene, Ctrl+R refresh the list |

**Keyboard focus is the main risk.** The SDK document does not say that SoloRack hands key presses to a module's views,
and I could not run SoloRack to check. If keys do not arrive, you can still use everything that does not need typing:
the PAGE button, mouse clicks on the screen, and scenes. Scenes are plain Teletype `.txt` files in the module's
`Scenes` folder (next to the `.ini`), so you can write scripts in any text editor (or take ones from the Teletype
community), then load them from the SCENE page. A scene is also stored inside each SoloRack preset/patch.

## Files

```
engine/            the Teletype engine (GPL-2.0) + the few libavr32 files it needs; scanner.c / match_token.c are generated with Ragel from the .rl files
source/tt_core.*   C facade around the engine: host timing, triggers, CV slew, TR pulses, scene text
source/tt_ui.*     portable text UI (no SDK dependency)
source/tt_scenes.* the Scenes folder
source/Teletype.*  the SoloRack module and screen view
source/Exports.cpp, ModulesMain.cpp   SDK exports/DllMain, retargeted
win/Teletype.vcproj
Teletype/ and Teletype.x64/   data folders (ini + Skin)
tools/make_skin.py, tools/build_test_core.sh, test/
```

## Build and install (Windows)

1. Get the SDK (`git clone https://github.com/ammar-mu/SoloRack-SDK`).
2. Copy this whole folder's `engine`, `source` (files named Teletype*, tt_*, Exports.cpp, ModulesMain.cpp) and
   `win/Teletype.vcproj` into the SDK folder so that `win\Teletype.vcproj` can see `..\source`, `..\engine` and `..\vstgui`.
   Keep the SDK's `Modules.*` and `ModuleWrapper.*`.
3. The engine is C99. Use **Visual Studio 2013 or newer** (VS2008's C compiler is C89 only). If your IDE will not open the
   old `.vcproj`, create a new "DLL" project instead with the same files, the include directories
   `..\vstgui;..\source;..\engine\src;..\engine\src\ops;..\engine\libavr32\src;..\engine\libavr32\src\euclidean`,
   preprocessor `WIN32;NDEBUG;_WINDOWS;_USRDLL;VSTXSYNTH_EXPORTS;_CRT_SECURE_NO_DEPRECATE=1;IS_DLL_MODULES`,
   `/MT`, and `Msimg32.lib`. Build Win32 -> `Teletype.dll`, x64 -> `Teletype.x64.dll`.
4. Copy the `Teletype` (or `Teletype.x64`) folder into SoloRack's `Modules` (`Modules.x64`) and put the DLL beside the `.ini`,
   as for Tonic. Teletype appears in the Sequencer category.

## Status

- Tested (Linux, gcc/g++): the real engine through the C facade (live commands, script runs from trigger edges,
  metro timing, TR pulses, CV slew, patterns, delays, scene save/load, worst-case scene size) and the text UI
  and scene store. The module glue (`Teletype.cpp`) is exercised against a small stand-in for the SDK headers
  (`test/stub_sdk`). Run `tools/build_test_core.sh`. This checks my code, not compatibility with the real SDK.
- Not tested: compiling with MSVC, loading in SoloRack, keyboard delivery, how the panel looks inside SoloRack.
  The engine had a few non-MSVC constructs (binary literals, `unistd.h`, `itoa`) that I patched blind (`source/tt_compat.h`);
  expect to fix small things at first build.
- Metro minimum interval is the engine's own limit (25 ms).

## Licence

The engine comes from monome/teletype (GPL-2.0, `engine/LICENSE-teletype-GPL2.txt`) with libavr32 files under their own licence
(`engine/LICENSE-libavr32.txt`); monome-rack is GPL-2.0-only. This module links the engine, so **the module as a whole is GPL-2.0**;
if you distribute built DLLs, you must also provide this source. Check that the SDK's licence terms suit that.
`TeletypeKnob.png`, `TeletypeButton.png`, `TeletypeLed.png` are unmodified graphics from
[ShredsNCharades](https://github.com/ammar-mu/ShredsNCharades)/Skin, (c) Ammar Muqaddas, CC BY-SA 3.0.
The panel `Teletype.png` is drawn here. "Teletype" and monome are their owners' names; this is an unofficial community port.
