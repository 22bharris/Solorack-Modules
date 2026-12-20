# Building the SoloRack modules on GitHub (Windows, Visual C++)

Put these files in the root of your GitHub repo, next to the four project folders (`SoloRack-Tonic`, `SoloRack-AnalogToDigital`,
`SoloRack-Teletype`, `SoloRack-Droid`):

```
.github/workflows/build-windows.yml
cmake/SoloRackModule.cmake
SoloRack-Tonic/CMakeLists.txt            (and the same for the other three)
```

Then: Actions tab -> "Build SoloRack module (Windows)" -> Run workflow -> choose the module, `Win32` (32 bit), `x64`, or `both`.
When it finishes, download the artifact `<Module>-Win32`: it is a folder named like SoloRack's data folders (`Tonic`, or `Tonic.x64`)
with the DLL, the .ini and Skin inside. Copy it into SoloRack's `Modules` (or `Modules.x64`) folder.

If the build fails, download `build-log-<Module>-<arch>` and send me `build.log`: the first few `error C....` lines are what matter.

Start with Tonic (small), then AnalogToDigital, Teletype, Droid. Droid takes the longest (a few minutes: about 90 circuit files).
The workflow uses the Visual Studio 2022 toolset on the `windows-2022` runner and the SDK's master branch (change `sdk_ref` if you use a different SDK version).
