"""py tools/package.py     what other people get, two packages in build with the module as it is there: TLOU1-Frame-Generation-Mod-<version>.zip, which never goes to
the internet, and ...-auto-installer.zip, whose installer can get NVIDIA's files from NVIDIA's page and says so first. Nexus Mods wants to be asked before the second one is put there
(File Submission Guidelines, read 30 December 2026: "auto update" is not crucial either). Nothing of NVIDIA's, AMD's or the game's is in them. Only from a build without changes that are not committed."""
import os, re, sys, zipfile
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); os.chdir(HERE)
MODULE = r"build\amd_fidelityfx_dx12.dll"; VERSION = "0.9.0-beta"
FILES = {r"package\Install.bat": "Install.bat", r"package\Remove.bat": "Remove.bat", r"package\README.txt": "README.txt", r"package\LICENSE.txt": "LICENSE.txt", r"package\THIRD-PARTY.txt": "THIRD-PARTY.txt", "install.ps1": "install.ps1", MODULE: "amd_fidelityfx_dx12.dll"}
def swap(t, a, b):
    if t.count(a) != 1: sys.exit(f"Not there once: {a[:60]!r}")
    return t.replace(a, b)
WARNING = """
THIS PACKAGE CAN DOWNLOAD FILES FROM THE INTERNET
  What:    NVIDIA's Streamline SDK (263 MB), which this mod needs, and nothing else.
  Where:   only NVIDIA's official page, https://github.com/NVIDIA-RTX/Streamline/releases
  When:    only while Install.bat runs. If NVIDIA's files are missing it asks, and downloads only
           after you answer y. Each time it runs it also asks that page for the newest version
           number, without asking you first; it downloads that version only if you answer y.
  Checked: the fingerprint of the download and NVIDIA's signature on each file.
  Sent:    nothing about you or your computer beyond what every visit to a web page shows.
  The other package of this mod never goes to the internet. There you get NVIDIA's zip yourself.

"""
def online(name, t):
    t = t.replace("\r\n", "\n")
    if name == "README.txt": t = swap(t, "Version 0.9.0 beta\n\n", "Version 0.9.0 beta, with the installer that can download\n" + WARNING)
    return t.replace("\n", "\r\n")
def offline(name, t): # the same text without all that goes to the internet
    t = t.replace("\r\n", "\n")
    if name == "install.ps1":
        t, n = re.subn(r"(?ms)^#<web.*?^#web>\n", "", t); assert n == 4, n
        t = re.sub(r'\$Link = .*?; \$Size = \d+; \$Api = "[^"]*"; \$Print = "\w+" #[^\n]*\n\$Known = @\{[^\n]*?\}; ', '$Known = @{ version = [version]"2.14.16" }; ', t); t = re.sub(r"(?m)^\$Hosts = .*\n", "", t)
        t = swap(t, "# NVIDIA's files are not ours and not in the package. If they are nowhere, this asks, and gets them from NVIDIA's official page only.\n# Each time it installs it looks there for a newer version of what it downloaded, and asks before it changes anything. -Offline: it neither looks nor downloads.\n# Only what it downloads itself is checked. Files", "# NVIDIA's files are not ours and not in the package. If they are nowhere, this says where NVIDIA has them. It never goes to the internet itself.\n# Files")
        assert not re.search(r"(?i)webrequest|webclient|invoke-(web|rest)|api\.github|servicepoint|downloadfile|bitstransfer", t)
    if name == "README.txt":
        a = t.index("  3. If NVIDIA's files are not there yet"); b = t.index("  Versions of your own:")
        t = t[:a] + """  3. The first time it needs NVIDIA's files, which are not in here. Get streamline-sdk-v2.14.16.zip
     (263 MB) yourself from NVIDIA's official page
         https://github.com/NVIDIA-RTX/Streamline/releases/tag/v2.14.16
     and leave it in Downloads, or put it beside Install.bat. Do not unpack it. Then double-click
     Install.bat again.
  A newer version of this is installed the same way, over the old one. Nothing here goes to the
  internet, and nothing runs or updates by itself.
""" + t[b:]
        t = swap(t, "They come from NVIDIA's official page only,\n  under NVIDIA's terms; the installer gets them there if you want, checks what it downloaded and puts\n  it in place. Other versions you choose yourself are used as they are, unchecked and untested by us.", "You get them from NVIDIA's official page,\n  under NVIDIA's terms; the installer puts them in place. They are used as they are, unchecked by us.")
    if name == "THIRD-PARTY.txt":
        a = t.index("under NVIDIA's terms: you download"); b = t.index("  - AMD's FidelityFX library."); t = t[:a] + "under NVIDIA's terms: you download\n    them there. The installer only puts them in place. It changes none.\n" + t[b:]
    return t.replace("\n", "\r\n")
def make(to=None, nexus=False):
    said = re.search(rb"\0([0-9a-f]{7,10}\+?)\0", open(MODULE, "rb").read()); build = said[1].decode() if said else "unknown"
    to = to or rf"build\TLOU1-Frame-Generation-Mod-{VERSION}{'' if nexus else '-auto-installer'}.zip"
    with zipfile.ZipFile(to, "w", zipfile.ZIP_DEFLATED) as z:
        for f, n in FILES.items(): z.write(f, n) if n.endswith(".dll") else z.writestr(zipfile.ZipInfo(n, (2026, 12, 30, 0, 0, 0)), (offline if nexus else online)(n, open(f, "rb").read().decode()), zipfile.ZIP_DEFLATED)
    return to, build
if __name__ == "__main__":
    for nexus in False, True:
        to, build = make(nexus=nexus)
        if build.endswith("+") or build == "unknown": os.remove(to); sys.exit(f"The build is {build}: commit and build first.")
        print(to, os.path.getsize(to) // 1024, "KB, module", build)
