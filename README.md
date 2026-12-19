# Blofeld Editor

A free editor, player and librarian for the **Waldorf Blofeld** (desktop and keyboard), as a **VST3 / AU plugin** and a **standalone app**.
It runs on Windows 10/11 and macOS (Apple Silicon).

## Features
- **Every Sound parameter, in tabs:**
  - **Osc:** 3 oscillators, mixer, glide, unisono, category.
  - **Filter:** 2 filters, routing, amplifier.
  - **Env:** 4 envelopes. **LFO:** 3 LFOs.
  - **Mod:** 4 modifiers and the 16-slot modulation matrix.
  - **FX:** 2 effects. Each effect section relabels itself for the chosen type (Reverb, Delay, Chorus…) and hides the slots that type doesn't use.
- **Arp:** the arpeggiator settings, plus a **visual step editor** for the 16-step user pattern (step type, accent, glide, timing and length per step), with Reset and Randomize.
- **Multi:** all 16 parts (sound, volume, pan, transpose, detune, channel, key and velocity zones, receive switches). The Blofeld has no parameter-change message for Multis, so the editor resends the whole Multi shortly after each edit.
- **Automation:** every Sound and Multi parameter can be automated in the DAW. The patch is saved with the project and sent back to the Blofeld when the project opens.
- **Follow Blofeld:** when you change the patch on the Blofeld, the editor re-reads it.
- **Player:** an on-screen keyboard with pitch and mod wheels, plus MIDI from the plugin's track.
- **Librarian:**
  - Get or send any of the 8 Sound banks (A–H) or the Multis, or back up all 1024 Sounds at once.
  - Open and save `.syx` files: single patches, banks, or full backups (including the Waldorf sound sets).
  - Double-click a patch to audition it; store the edited patch to any slot.
- **Window:** resizable, with a zoom setting (60–200%), a keyboard you can hide, and a MIDI monitor line.

## Build
- **GitHub Actions:** `.github/workflows/build.yml` builds the **macOS (Apple Silicon) VST3 + AU + app** and the **Windows VST3 + exe**. Download them from *Actions* → latest run → *Artifacts*. Pushing a `v*` tag also publishes a Release.
- **Windows:** Visual Studio 2022+ and CMake 3.22+.
  ```bat
  cmake -S . -B build -A x64
  cmake --build build --config Release --target BlofeldEditor_VST3 BlofeldEditor_Standalone
  ```
- **macOS:** Xcode, then `brew install cmake`.
  ```sh
  cmake -S . -B build -G Xcode
  cmake --build build --config Release --target BlofeldEditor_VST3 BlofeldEditor_AU BlofeldEditor_Standalone
  ```
- **Tests:** `BlofeldSysExTest` runs the SysEx, model, packed-field and file round-trip tests, with no hardware needed.
- **Parameter tables:** `Source/BlofeldDefs.h` is generated from Edisyn's Blofeld editor by `tools/gen_blofeld.py`.

## Blofeld setup
- **Connection:** connect the Blofeld over USB. It is class-compliant, so no driver is needed.
- **MIDI channel:** set the channel box to the Blofeld's *Global › Channel*. Notes and patch changes go there.
- **Device ID:** set it to the Blofeld's *Global › Device ID*, or leave it on **any** if you have one Blofeld.
- **Ableton:** set the Blofeld's MIDI input Track to On and its output Track to Off, because the plugin talks to the Blofeld itself. Route the Blofeld's audio to an Audio track.

## Credits
- **Protocol:** the Waldorf Blofeld SysEx specification (v1.04), with the parameter layout and firmware quirks documented in **Edisyn** by Sean Luke (Apache-2.0).
- **Framework:** built with **JUCE**. Check JUCE's licence terms before you distribute the plugin.
