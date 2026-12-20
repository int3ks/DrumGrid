#!/usr/bin/env bash
# Development loop: build DrumGrid and put it straight onto an MPC or into the MPC 3 desktop
# software, without a release, zip or SD card. Uses the SDK's own tools (tools/mpc_remote.py,
# tools/mpc_local.py) from the SDK clone that scripts/build.sh made.
#
#   scripts/dev.sh mpc [--restart] [--no-build]   build, then copy to the MPC over SSH
#   scripts/dev.sh desktop [--no-build]           build with the desktop library, install it locally
#   scripts/dev.sh find                           list the MPCs on the network
#
# mpc:      needs developer mode on the MPC (it starts the SSH server, user root) and External
#           Plugin Support. Without --restart: remove DrumGrid from the track and add it again.
#           --restart restarts the MPC app (not the device) so it rescans plugins; needed for a
#           first install and after skin changes. Anything unsaved in the open project is lost.
# desktop:  needs MPC 3 desktop software 3.10.2 or later. If it is running: Tools > Rescan
#           External Plugins, then remove the plugin from the track and add it again.
#
# Environment:
#   MPC_ADDRESS        IP or name of the MPC (default: found on the network)
#   MPC_SSH_PASSWORD   SSH password, if the MPC asks for one
#   PYTHON, SDK_DIR, DESKTOP_PLATFORMS   as in scripts/build.sh

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SDK_DIR="${SDK_DIR:-$ROOT/.sdk}"
PY="${PYTHON:-python3}"
PROJECT="plugins/DrumGrid"

usage() { sed -n '5,7p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//' >&2; exit 2; }

TARGET="${1:-}"
[[ -n "$TARGET" ]] || usage
shift
RESTART=0
BUILD=1
for arg in "$@"; do
    case "$arg" in
        --restart) RESTART=1 ;;
        --no-build) BUILD=0 ;;
        *) usage ;;
    esac
done

# mpc_remote.py reads MPC_ADDRESS and MPC_SSH_PASSWORD from the environment itself.
remote() { (cd "$SDK_DIR" && "$PY" tools/mpc_remote.py "$@"); }

case "$TARGET" in
    find)
        [[ -d "$SDK_DIR/.git" ]] || { echo "No SDK in $SDK_DIR yet: run scripts/build.sh once" >&2; exit 1; }
        (cd "$SDK_DIR" && "$PY" tools/mpc_discover.py)
        ;;
    mpc)
        [[ "$BUILD" == 1 ]] && "$ROOT/scripts/build.sh"
        [[ -d "$SDK_DIR/$PROJECT/build" ]] || { echo "No build in $SDK_DIR/$PROJECT: run without --no-build" >&2; exit 1; }
        if remote list --yes --no-color | grep -q 'DrumGrid'; then
            remote update --yes "$PROJECT"
        else
            remote add --yes "$PROJECT"
            RESTART=1   # a new plugin only shows up after a rescan
        fi
        if [[ "$RESTART" == 1 ]]; then
            remote restart --yes
        else
            echo "Copied. On the MPC: remove DrumGrid from the track and add it again (or use --restart)."
        fi
        ;;
    desktop)
        [[ "$BUILD" == 1 ]] && DESKTOP=1 "$ROOT/scripts/build.sh"
        (cd "$SDK_DIR" && "$PY" tools/mpc_local.py install "$PROJECT")
        echo "Installed. In MPC 3 desktop: Tools > Rescan External Plugins, then remove and re-add DrumGrid."
        ;;
    *) usage ;;
esac
