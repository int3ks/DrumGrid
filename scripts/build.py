#!/usr/bin/env python3
"""Build DrumGrid with the official inMusic MPC Plugin Builder SDK, test it in the SDK's host
simulator and package it for the MPC. Runs on Windows, macOS and Linux (Python 3.9+, Git).

    python scripts/build.py              standalone MPC build, tests, zip
    python scripts/build.py --desktop    also the library for the MPC 3 desktop software

Result in dist/:
    drumgrid-<version>[-<suffix>]-mpc.zip   the plugin zip (INSTALL.txt + plugin folder)
    package/                                the same, unpacked (CI uploads this)
    sounds.wav                              all 16 lanes, for a quick listen
    RELEASE_NOTES.md                        this version's CHANGELOG section

Environment:
    SDK_REF            SDK tag or branch to build against (default: v1.2)
    SDK_DIR            where the SDK is cloned (default: .sdk)
    BUILD_SUFFIX       appended to the zip name, e.g. a commit id for test builds
    DESKTOP            1 = same as --desktop
    DESKTOP_PLATFORMS  SDK platform list for the desktop build (default: windows-intel64; "all" or "this")
"""

import argparse
import glob
import importlib.util
import json
import os
import re
import shutil
import subprocess
import sys
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SDK_REF = os.environ.get("SDK_REF", "v1.2")
SDK_DIR = os.path.abspath(os.environ.get("SDK_DIR", os.path.join(ROOT, ".sdk")))
PY = sys.executable
PLUGIN_SRC = os.path.join(ROOT, "plugins", "DrumGrid")
SDK_PLUGIN = os.path.join(SDK_DIR, "plugins", "DrumGrid")
BUILT = os.path.join(SDK_PLUGIN, "build", "int3ks - VST - DrumGrid")
TOOLS = os.path.join(SDK_DIR, ".sdk-tools")
DIST = os.path.join(ROOT, "dist")
IS_WINDOWS = os.name == "nt"


def step(text):
    print("\n==> %s" % text, flush=True)


def fail(text):
    print(text, file=sys.stderr)
    sys.exit(1)


def run(argv, cwd=None):
    """Runs a command and stops the build if it fails."""
    code = subprocess.call(argv, cwd=cwd)
    if code != 0:
        fail("failed (exit %d): %s" % (code, " ".join(argv)))


def check_versions():
    step("Checking version numbers")
    with open(os.path.join(PLUGIN_SRC, "plugin.json"), encoding="utf-8") as f:
        version = json.load(f)["version"]
    with open(os.path.join(PLUGIN_SRC, "src", "DrumGrid.cpp"), encoding="utf-8") as f:
        m = re.search(r"info\.version = ([0-9]+);", f.read())
    code_version = m.group(1) if m else "(none)"
    major, minor, patch = (int(x) for x in version.split("."))
    expected = major * 1000 + minor * 100 + patch
    if code_version != str(expected):
        fail("plugin.json says %s, so DrumGrid.cpp needs info.version = %d (it has %s)"
             % (version, expected, code_version))
    with open(os.path.join(ROOT, "CHANGELOG.md"), encoding="utf-8") as f:
        changelog = f.read()
    if not re.search(r"^## %s\b" % re.escape(version), changelog, re.M):
        fail("CHANGELOG.md has no section '## %s'" % version)
    ref_type, ref_name = os.environ.get("GITHUB_REF_TYPE"), os.environ.get("GITHUB_REF_NAME")
    if ref_type == "tag" and ref_name != "v" + version:
        fail("Tag %s does not match plugin.json version %s (expected v%s)" % (ref_name, version, version))
    print("version %s (code %s)" % (version, code_version))
    return version, changelog


def fetch_sdk():
    step("SDK %s in %s" % (SDK_REF, SDK_DIR))
    if not os.path.isdir(os.path.join(SDK_DIR, ".git")):
        run(["git", "clone", "--quiet", "--depth", "1", "--branch", SDK_REF,
             "https://github.com/inmusic-software/mpc-plugin-builder-sdk.git", SDK_DIR])
    run(["git", "-C", SDK_DIR, "log", "-1", "--format=SDK commit %h (%cd)", "--date=short"])


def copy_plugin():
    step("Copying plugin into the SDK")
    shutil.rmtree(SDK_PLUGIN, ignore_errors=True)
    shutil.copytree(PLUGIN_SRC, SDK_PLUGIN,
                    ignore=lambda d, names: [n for n in names if d == PLUGIN_SRC
                                             and n in ("build", "dist", "DrumGrid-Info.txt")])


def build(desktop):
    args = [PY, "tools/build.py", "plugins/DrumGrid"]
    if desktop:
        platforms = os.environ.get("DESKTOP_PLATFORMS", "windows-intel64")
        args += ["--desktop", "--desktop-platforms", platforms]
        step("Building (native + arm32 + arm64 + desktop %s, validator)" % platforms)
    else:
        step("Building (native + arm32 + arm64, validator)")
    run(args, cwd=SDK_DIR)

    # The generator cannot make pictures touchable: put a tap button over every grid cell and add
    # the PATTERN page pads, then check the patched skin again.
    step("Making the grid tappable, adding the pattern pads")
    params = os.path.join(SDK_PLUGIN, "build", "params.json")
    run([PY, os.path.join(ROOT, "scripts", "patch_skin.py"), os.path.join(BUILT, "Plugin Skins"),
         os.path.join(PLUGIN_SRC, "skin_buttons.json"), params])
    run([PY, "tools/validate.py", BUILT, "--params", "plugins/DrumGrid/build/params.json"], cwd=SDK_DIR)


def find_zig():
    """The zig the SDK uses (it installs one into .sdk/.sdk-tools on the first build)."""
    spec = importlib.util.spec_from_file_location("mpc_sdk_build", os.path.join(SDK_DIR, "tools", "build.py"))
    sdk_build = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(sdk_build)
    return sdk_build.find_zig()


def test():
    host_sim = os.path.join(TOOLS, "host_sim.exe" if IS_WINDOWS else "host_sim")
    natives = sorted(glob.glob(os.path.join(SDK_PLUGIN, "build", "native", "drumgrid.*")))
    if not natives:
        fail("no native build in %s" % os.path.join(SDK_PLUGIN, "build", "native"))
    native = natives[0]

    step("Host simulator test")
    run([host_sim, native, "test", "--seconds", "3"])

    step("Pattern and grid test")
    exe = os.path.join(TOOLS, "pad_grid_test.exe" if IS_WINDOWS else "pad_grid_test")
    flags = ["-std=c++17", "-O1", "-I" + os.path.join(SDK_DIR, "framework"),
             os.path.join(ROOT, "tests", "pad_grid_test.cpp"), "-o", exe]
    if sys.platform.startswith("linux"):
        flags.append("-ldl")
    cxx = os.environ.get("CXX")
    run(([cxx] if cxx else find_zig() + ["c++"]) + flags)
    run([exe, native])
    return host_sim, native


def render_sounds(host_sim, native):
    step("Rendering all 16 sounds to dist/sounds.wav")
    # Notes 20..35 (the 16 notes below Low Key C1) play the 16 sounds directly.
    notes = ",".join("%d.0:%d:120:0.1" % (i, 20 + i) for i in range(16))
    run([host_sim, native, "render", "--notes", notes, "--seconds", "17",
         "--out", os.path.join(DIST, "sounds.wav")])


def package(version, changelog):
    step("Packaging")
    run([PY, "tools/package.py", "plugins/DrumGrid"], cwd=SDK_DIR)
    zips = sorted(glob.glob(os.path.join(SDK_PLUGIN, "dist", "*.zip")))
    if not zips:
        fail("tools/package.py made no zip")
    suffix = os.environ.get("BUILD_SUFFIX")
    name = "drumgrid-%s%s-mpc.zip" % (version, "-" + suffix if suffix else "")
    shutil.copyfile(zips[0], os.path.join(DIST, name))
    with zipfile.ZipFile(os.path.join(DIST, name)) as z:
        z.extractall(os.path.join(DIST, "package"))

    # Release notes: this version's section of CHANGELOG.md.
    notes, on = [], False
    for line in changelog.splitlines():
        if line.startswith("## " + version):
            on = True
            continue
        if on and line.startswith("## "):
            break
        if on:
            notes.append(line)
    with open(os.path.join(DIST, "RELEASE_NOTES.md"), "w", encoding="utf-8") as f:
        f.write("\n".join(notes) + "\n")


def main():
    parser = argparse.ArgumentParser(description="Build, test and package DrumGrid.")
    parser.add_argument("--desktop", action="store_true",
                        default=os.environ.get("DESKTOP") == "1",
                        help="also build the library for the MPC 3 desktop software")
    args = parser.parse_args()

    version, changelog = check_versions()
    fetch_sdk()
    copy_plugin()
    build(args.desktop)
    host_sim, native = test()
    shutil.rmtree(DIST, ignore_errors=True)
    os.makedirs(DIST)
    render_sounds(host_sim, native)
    package(version, changelog)

    step("Done")
    for name in sorted(os.listdir(DIST)):
        print("  " + name)


if __name__ == "__main__":
    main()
