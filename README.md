# FlatOut 2 H-Shifter Mod

**Version 2026.12.27**

Select gears directly with the H-pattern shifter of your steering wheel in FlatOut 2.
Without the mod, the game only supports sequential shifting (gear up / gear down).

## Features

- Gears 1–6 and reverse directly from the shifter
- Centered lever = neutral (can be turned off)
- Paddle shifters keep working: whichever you used last, lever or paddles, wins
- If the lever is in a higher gear than the car has, the highest available gear is engaged
- The gear selected with the lever is re-engaged after the car is reset
- Works in single player and online multiplayer; the lever has no effect in split screen
- Checks by itself whether the game version is compatible
- Does not modify any original game files

## Requirements

- FlatOut 2 for Windows (see [Game versions](#game-versions))
- An ASI loader, for example [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader) (32-bit/x86)
- A steering wheel with an H-pattern shifter that Windows recognizes as a game controller

Developed and tested with a Logitech G923 (PlayStation/PC version). The default button numbers
match its shifter. Other wheels may need changes in the INI file and have not been tested.

## Installation

1. If you do not have an ASI loader yet, put the 32-bit version of Ultimate ASI Loader into the
   game folder (the one containing `FlatOut2.exe`) and name it `winmm.dll`.
   If a `winmm.dll` is already there, check first whether it is an ASI loader; do not overwrite it blindly.
2. Copy `FlatOut2_HShifter.asi` into the same folder.
3. Start the game. The mod creates `FlatOut2_HShifter.ini` with default settings on first start.

## Usage

1. Connect the wheel and shifter before you start driving.
2. Set the transmission to **manual** in the game options. The mod does nothing with automatic transmission.
3. Drive and shift with the lever.

## Configuration

Edit `FlatOut2_HShifter.ini` in the game folder. Changes take effect the next time the game starts.

| Section | Key | Default | Meaning |
|---|---|---|---|
| `General` | `Enabled` | `1` | `0` turns the mod off |
| `General` | `NeutralInCenter` | `1` | `1` = centered lever is neutral, `0` = the last gear stays engaged |
| `General` | `NeutralDelay` | `120` | Time in ms the lever must stay centered before neutral is engaged. Increase it (e.g. `250`) if neutral engages briefly between gears |
| `General` | `Logging` | `0` | `1` writes every gear change to the log file |
| `Wheel` | `VendorID` | `046D` | USB vendor ID in hexadecimal (`046D` = Logitech, `0` = any) |
| `Wheel` | `ProductID` | `0` | USB product ID in hexadecimal, `0` = first matching steering wheel |
| `Buttons` | `Gear1` … `Gear6` | `13` … `18` | Shifter button numbers, `0` = not assigned |
| `Buttons` | `Reverse` | `19` | Button number for reverse |

To find your button numbers, press <kbd>Win</kbd>+<kbd>R</kbd>, run `joy.cpl`, open the properties
of your wheel and move the lever through all gears.

## Troubleshooting

`FlatOut2_HShifter.log` in the game folder is rewritten at every start, even with `Logging=0`.

| Log | Meaning |
|---|---|
| *(no log file)* | The mod was not loaded. Check the ASI loader |
| `Self-check passed (...), mod active.` | The mod is running. If the lever does nothing, check manual transmission and the button numbers |
| `Self-check failed (...)` | The gearbox code of this game version is different, or another mod changed it. The name in parentheses tells which check failed |
| `Game version: not tested yet` | Not an error: the self-check decides whether the mod runs |
| `No matching wheel found, still searching.` | Check the connection and the `[Wheel]` section |

### Game crashes at startup (build 242397 with ZPatch)

The EXE of build 242397 unpacks itself at startup. In our test, ZPatch (`ZPatchFO2.asi`) wrote to the
game code before unpacking had finished, which crashed the game with error `0xC0000005`.
Rename `ZPatchFO2.asi` to `ZPatchFO2.asi.disabled` when playing this version. This is unrelated to the
H-shifter mod, which waits until unpacking is complete. ZPatch works alongside the mod on build 26563770.

## Game versions

The mod is not tied to specific game versions. At every start it searches the game's gearbox code in
memory, wherever it is located, and verifies everything it relies on. If the code matches, the mod
runs, even in versions nobody has tested yet. If anything relevant is different, it stays off and
writes the reason to the log file.

| Version | `FlatOut2.exe` size | Self-check | Automated tests¹ | Shifting tested in game |
|---|---|---|---|---|
| Steam build 26563770 | 3,004,832 bytes | Passed | Passed | Yes, all gears |
| Steam build 242397 (Steam beta `build_242397`) | 1,071,616 bytes | Passed | Passed | Yes, all gears² |
| Other versions (GOG, retail, future updates) | – | Decided at startup | – | Not tested |

¹ `hooktest.exe` runs the mod against the gearbox code of the respective version.
² Done with the build before the self-check was added. The gear selection itself has not changed since.

Online multiplayer has only been covered by the automated tests, not in a real online race.

## Uninstallation

Delete `FlatOut2_HShifter.asi`. You can also delete `FlatOut2_HShifter.ini` and `FlatOut2_HShifter.log`.

## Building from source

Requires Visual Studio with the C++ desktop workload (x86 tools) and a Windows SDK.
Run `build.bat`; the results are placed in `out`:

- `FlatOut2_HShifter.asi` – the mod
- `shiftertest.exe [seconds]` – prints button presses of a Logitech wheel
- `hooktest.exe <FlatOut2.exe> [memory image]` – tests the mod against the game's gearbox code without starting the game.
  The EXE of build 242397 is compressed, so it additionally needs a memory image of the unpacked module

## Changelog

Version numbers are release dates (year.month.day). The version in use is shown in the first line of the log file.

### 2026.12.27

- First version

## Credits

Published by Markus F., who came up with the idea and tested the mod in the game.

**AI notice:** This mod was created with AI. The code, the tests and this README were written by
Claude (Claude Opus 5.6 by Anthropic) at the request of Markus F.

Some game structures and constants were looked up in
[nya-common-fo2](https://github.com/gaycoderprincess/nya-common-fo2) by gaycoderprincess.

## License

Released under the [MIT License](LICENSE). You may use, modify and redistribute the mod freely as long
as the license text is included. It is provided "as is", without warranty; use it at your own risk.
