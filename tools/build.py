"""Makes build\\amd_fidelityfx_dx12.dll. Called by build.bat, which sets up the compiler."""
import hashlib, os, subprocess, sys
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); os.chdir(HERE)
if not os.path.exists(r"sdk\streamline\include\sl.h"): sys.exit("NVIDIA's Streamline SDK 2.14.16 is needed in sdk\\streamline, see README.md.")
os.makedirs("build", exist_ok=True)
def run(*command):
    p = subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT); said = p.stdout.decode("mbcs", "replace")
    if p.returncode: sys.exit(said)
    if "warning" in said: print(said)
BUILD = open("BUILD_NAME").read().strip()  # the name that the module writes into its records
CC = ["cl", "/nologo", "/O2", "/MT", "/W3", "/std:c++17", "/utf-8", "/D_CRT_SECURE_NO_WARNINGS"]
run("fxc", "/nologo", "/T", "cs_5_0", "/E", "main", "/O3", "/Vn", "hud_shader", "/Fh", r"build\hud_shader.h", r"src\hud.hlsl")
run("lib", "/nologo", "/machine:x64", r"/def:src\original.def", r"/out:build\original.lib")
run("cl", "/nologo", "/O2", "/MT", "/W3", "/c", r"src\slots.c", r"/Fobuild\slots.obj")
run(*CC, "/EHa", "/c", f'/DBUILD="{BUILD}"', r"src\module.cpp", r"/Fobuild\module.obj")  # /EHa: a lock is let go even if what it guards fails
run("link", "/nologo", "/dll", "/Brepro", r"/def:src\module.def", r"/out:build\amd_fidelityfx_dx12.dll", r"build\module.obj", r"build\slots.obj", r"build\original.lib", "dxguid.lib", "user32.lib", "dxgi.lib", "d3d12.lib")
print("build\\amd_fidelityfx_dx12.dll, sha256", hashlib.sha256(open(r"build\amd_fidelityfx_dx12.dll", "rb").read()).hexdigest())
