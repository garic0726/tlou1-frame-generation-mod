# Frame Generation Mod for The Last of Us Part I

Adds NVIDIA DLSS Frame Generation (RTX 40, 50), AMD FSR 3.1 Frame Generation together with DLSS (meant for every RTX), NVIDIA Reflex and DLAA to the game's own Display menu.

![The game's Display menu with the rows Frame Generation Type, Frame Multiplier and DLSS Model](images/display-menu.jpg)

**Beta 0.9.0.** For version 1.1.5 of the game on Steam only. Tried on one computer: GeForce RTX 5070 Ti Laptop, Windows 11, 4K 120 Hz. RTX 20, 30 and 40 cards have not been tried yet.

How to install and use it: [package/README.txt](package/README.txt).

## Building
Needed: Windows, Visual Studio with the C++ tools and a Windows 10 or 11 SDK (`fxc` and `cl` come with them), Python 3.

1. Get `streamline-sdk-v2.14.16.zip` from [NVIDIA's official page](https://github.com/NVIDIA-RTX/Streamline/releases/tag/v2.14.16) and unpack it into `sdk\streamline`, so that `sdk\streamline\include\sl.h` is there. Only its headers are used.
2. Run `build.bat`. It makes `build\amd_fidelityfx_dx12.dll` and prints its SHA-256.
3. `python tools\package.py` makes the two packages in `build`: one that never goes to the internet, and one whose installer can download NVIDIA's files after asking.

**About comparing with the released file.** The released DLL has the SHA-256 `721c5dc63365c1aeef4e71257cc7cb5a1c1501aa1ea7cbba7a7f71f14e0c9e17`. Yours will most likely be different, though of the same size (487,424 bytes with MSVC 14.51 and SDK 10.0.26100): the order of the functions changes with the folder the source is in. The source here and the source of the release, built one after the other in the same folder, gave exactly the same file.

## What is where
| | |
|---|---|
| `src/module.cpp` | the start: loaded by the game in place of AMD's library, passes AMD's calls on (`original.def`) |
| `src/game.h`, `menu.h`, `texts.h` | the places in the game, its menu, and the texts for it |
| `src/display.h`, `relay.h`, `frames.h` | whose frames are shown, and the limits |
| `src/upscale.h`, `split.h`, `turns.h`, `streamline.h` | DLSS and NVIDIA's Streamline |
| `src/parts` | pacing, AMD's frame generation after DLSS, Reflex |
| `src/log.h`, `measure.h` | the records in `framegen\logs`; they stay on the computer |
| `install.ps1`, `package` | the installer and its texts. What can go to the internet stands between `#<web` and `#web>` |

`#ifdef TESTING` belongs to test programs that are not here. The module changes the running game in memory only, not its program on the disk, and does nothing in any other version of the game.

## How it was made
The code, the installer, the translations and this page were written by an AI (Claude), as the author asked for them. The author decided what it does and how it behaves, and tried it in the game.

## Licence
Our own part is under the [MIT licence](LICENSE). Nothing of NVIDIA, AMD or the game is in here, except for the game's menu in the screenshot; see [THIRD-PARTY.txt](THIRD-PARTY.txt). NVIDIA, DLSS, Streamline, Reflex and GeForce RTX are trademarks of NVIDIA Corporation; AMD and FSR of Advanced Micro Devices, Inc.; The Last of Us of Sony Interactive Entertainment. None of them made, checked or supports this.

The game's licence (PlayStation software terms, 1.4) does not allow changes to the game or mods without permission. Whether you use this is your own decision.
