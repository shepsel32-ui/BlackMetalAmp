# Black Metal Amp (VST2, 64-bit Windows)
## Build the DLL (pick one)
- **On your PC:** install Visual Studio Community with "Desktop development with C++" (includes CMake), then run `build.bat` from the "x64 Native Tools Command Prompt".
- **No install:** upload this whole folder (including `.github`) to a new GitHub repository, open Actions, and download the `BlackMetalAmp` artifact.

Copy `BlackMetalAmp.dll` to your DAW's VST2 folder (often `C:\Program Files\VSTPlugins`) and rescan.

## Controls
Drag knobs up/down (Shift = fine). Click switches to toggle. Click CLEAN, RHYTHM or LEAD to pick the channel.
Mix is dry/wet and Boost adds input drive. Cab Sim is in the host's parameter list; turn it off if you use your own cab/IR.
Other rear-panel items are artwork only.
