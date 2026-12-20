#!/usr/bin/env python3
"""Development loop: build DrumGrid and put it straight onto an MPC or into the MPC 3 desktop
software, without a release, zip or SD card. Uses the SDK's own tools (tools/mpc_remote.py,
tools/mpc_local.py) from the SDK clone that scripts/build.py made.

    python scripts/dev.py mpc [--restart] [--no-build]   build, then copy to the MPC over SSH
    python scripts/dev.py desktop [--no-build]           build with the desktop library, install locally
    python scripts/dev.py find                           list the MPCs on the network

mpc:      needs developer mode on the MPC (it starts the SSH server, user root), External Plugin
          Support, and the OpenSSH client on this computer. Without --restart: remove DrumGrid from
          the track and add it again. --restart restarts the MPC app (not the device) so it rescans
          plugins; needed for a first install and after skin changes. Anything unsaved is lost.
desktop:  needs MPC 3 desktop software 3.10.2 or later. If it is running: Tools > Rescan
          External Plugins, then remove the plugin from the track and add it again.

Environment: MPC_ADDRESS (IP or name of the MPC, default: found on the network), MPC_SSH_PASSWORD,
SDK_DIR and DESKTOP_PLATFORMS as in scripts/build.py.
"""

import argparse
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SDK_DIR = os.path.abspath(os.environ.get("SDK_DIR", os.path.join(ROOT, ".sdk")))
PY = sys.executable
PROJECT = "plugins/DrumGrid"


def run(argv, cwd=SDK_DIR, capture=False):
    if capture:
        r = subprocess.run(argv, cwd=cwd, stdout=subprocess.PIPE, universal_newlines=True)
        print(r.stdout, end="")
        return r.returncode, r.stdout
    return subprocess.call(argv, cwd=cwd), ""


def must(argv, **kw):
    code, out = run(argv, **kw)
    if code != 0:
        sys.exit(code)
    return out


def build(desktop):
    argv = [PY, os.path.join(ROOT, "scripts", "build.py")] + (["--desktop"] if desktop else [])
    must(argv, cwd=ROOT)


def remote(*args):
    # mpc_remote.py reads MPC_ADDRESS and MPC_SSH_PASSWORD from the environment itself.
    return [PY, "tools/mpc_remote.py"] + list(args)


def main():
    parser = argparse.ArgumentParser(description="Build DrumGrid and install it on an MPC or MPC 3 desktop.")
    parser.add_argument("target", choices=("mpc", "desktop", "find"))
    parser.add_argument("--restart", action="store_true", help="mpc: restart the MPC app afterwards")
    parser.add_argument("--no-build", action="store_true", help="install the last build")
    args = parser.parse_args()

    if not os.path.isdir(os.path.join(SDK_DIR, ".git")) and (args.target == "find" or args.no_build):
        sys.exit("No SDK in %s yet: run python scripts/build.py once" % SDK_DIR)

    if args.target == "find":
        must([PY, "tools/mpc_discover.py"])
        return

    if args.target == "mpc":
        if not args.no_build:
            build(False)
        _, listing = run(remote("list", "--yes", "--no-color"), capture=True)
        restart = args.restart
        if "DrumGrid" in listing:
            must(remote("update", "--yes", PROJECT))
        else:
            must(remote("add", "--yes", PROJECT))
            restart = True  # a new plugin only shows up after a rescan
        if restart:
            must(remote("restart", "--yes"))
        else:
            print("Copied. On the MPC: remove DrumGrid from the track and add it again (or use --restart).")
        return

    if not args.no_build:
        build(True)
    must([PY, "tools/mpc_local.py", "install", PROJECT])
    print("Installed. In MPC 3 desktop: Tools > Rescan External Plugins, then remove and re-add DrumGrid.")


if __name__ == "__main__":
    main()
