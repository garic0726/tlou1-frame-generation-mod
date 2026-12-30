Frame Generation Mod for The Last of Us Part I (Steam, version 1.1.5)
Version 0.9.0 beta

WHAT IT NEEDS
  NVIDIA DLSS Frame Generation
      GeForce RTX 40 (2x) or RTX 50 (2x, 3x, 4x, 6x), and "Hardware-accelerated GPU scheduling"
      turned on in Windows
  AMD FSR 3.1 Frame Generation together with DLSS (2x)
      any GeForce RTX
  DLSS 4 and 4.5, DLAA, Reflex
      any GeForce RTX

INSTALL
  1. Unpack this zip into a folder of its own.
  2. Close the game and double-click Install.bat.
  3. If NVIDIA's files are not there yet, it asks. Answer y, and it downloads them from NVIDIA's
     official page (263 MB) and checks them.
     Or get streamline-sdk-v2.14.16.zip yourself from
         https://github.com/NVIDIA-RTX/Streamline/releases
     and leave it in Downloads, or put it into the same folder. Do not unpack it.
  A newer version of this is installed the same way, over the old one. Each time, Install.bat looks
  at NVIDIA's official page for a newer version of the files it downloaded, and asks before it
  changes them. Nothing runs or updates by itself in the background.
  Versions of your own: put them into the folder "framegen" beside the game, or drop your zip on
  Install.bat.

IN THE GAME (Options > Display, in the game's language)
  Frame Generation        Works with NVIDIA DLSS and DLAA too. If it is locked, its description says
                          what is missing.
  Frame Generation Type   Who makes the additional frames with NVIDIA DLSS: NVIDIA DLSS (RTX 40, 50)
                          or AMD FSR 3.1 (every RTX).
  Frame Multiplier        2x, 3x, 4x or 6x with NVIDIA DLSS. On a 60 Hz display stay at 2x.
  Quality                 Has DLAA in front with NVIDIA DLSS.
  DLSS Model              Automatic, DLSS 4 or DLSS 4.5.
  Framerate Cap           With NVIDIA DLSS it is the number of frames shown, the additional ones
                          included. With AMD FSR the game doubles it, as before.
  "Reset to Defaults" resets all of these.

KNOWN LIMITS
  Tried on one computer only: GeForce RTX 5070 Ti Laptop, Windows 11, a 120 Hz display. RTX 20, 30
  and 40 have not been tried.
  Only version 1.1.5 of the game from Steam. With any other version the module does nothing.
  After a menu, the first second has a few real frames less than the seconds after it.
  Reflex works with NVIDIA DLSS and with AMD FSR. It lowers the latency where the graphics card is
  the limit; where the processor is, there is little to gain.
  The descriptions are our own translations; native speakers have not checked them.

REMOVE
  Close the game and double-click Remove.bat. The game has its own files again; versions of your own
  in "framegen" stay there.

IF SOMETHING GOES WRONG
  If a start fails, the next one leaves out what failed. An empty file named "off" in the folder
  "framegen" beside the game turns everything off.
  The records in framegen\logs help to find a fault. They hold times, settings and the name of the
  graphics card, and are sent nowhere.

WHAT IS OURS, AND WHAT IS NOT
  Ours is one module and this installer. NVIDIA's SDK and its protected files (Streamline, DLSS) are
  not part of this project and not in this package. They come from NVIDIA's official page only,
  under NVIDIA's terms; the installer gets them there if you want, checks what it downloaded and puts
  it in place. Other versions you choose yourself are used as they are, unchecked and untested by us.
  See THIRD-PARTY.txt. Our part is under the MIT licence, see LICENSE.txt.
  The code, the installer and the texts were written by an AI (Claude) as the author asked for them,
  and tried by the author in the game.
  This is not made, checked or supported by Naughty Dog, Sony, NVIDIA or AMD. The game's program on
  the disk is not changed. The licence of the game (PlayStation software terms, 1.4) does not allow
  changes to it or mods without permission: whether you use this is your own decision.
