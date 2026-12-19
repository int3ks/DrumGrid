#!/usr/bin/env bash
# Build DrumGrid with the official inMusic MPC Plugin Builder SDK, test it in the
# SDK's host simulator and package it for the MPC.
#
#   scripts/build.sh
#
# Result in dist/:
#   drumgrid-<version>[-<suffix>]-mpc.zip   the plugin zip (INSTALL.txt + plugin folder)
#   package/                                the same, unpacked (CI uploads this)
#   sounds.wav                              all 16 lanes, for a quick listen
#   RELEASE_NOTES.md                        this version's CHANGELOG section
#
# Environment:
#   SDK_REF       SDK tag or branch to build against (default: v1.2)
#   SDK_DIR       where the SDK is cloned (default: .sdk)
#   BUILD_SUFFIX  appended to the zip name, e.g. a commit id for test builds
#   PYTHON        python interpreter (default: python3)
#   CXX           C++ compiler for the pad grid test (default: c++)

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SDK_REF="${SDK_REF:-v1.2}"
SDK_DIR="${SDK_DIR:-$ROOT/.sdk}"
PY="${PYTHON:-python3}"
PLUGIN_SRC="$ROOT/plugins/DrumGrid"
DIST="$ROOT/dist"

step() { printf '\n==> %s\n' "$*"; }

# DrumGrid scans /media for samples. Keep the build machine's drives out of it, so the SDK tools
# see the same parameters everywhere (the pattern test sets up its own test drive).
export DRUMGRID_MEDIA=/nonexistent-drumgrid-media

# --- versions must agree -----------------------------------------------------
step "Checking version numbers"
VERSION="$("$PY" -c "import json,sys; print(json.load(open(sys.argv[1]))['version'])" "$PLUGIN_SRC/plugin.json")"
CODE_VERSION="$(sed -nE 's/.*info\.version = ([0-9]+);.*/\1/p' "$PLUGIN_SRC/src/DrumGrid.cpp")"
IFS=. read -r MAJ MIN PAT <<<"$VERSION"
EXPECTED=$((MAJ * 1000 + MIN * 100 + PAT))
if [[ "$CODE_VERSION" != "$EXPECTED" ]]; then
    echo "plugin.json says $VERSION, so DrumGrid.cpp needs info.version = $EXPECTED (it has $CODE_VERSION)" >&2
    exit 1
fi
if ! grep -q "^## $VERSION" "$ROOT/CHANGELOG.md"; then
    echo "CHANGELOG.md has no section '## $VERSION'" >&2
    exit 1
fi
if [[ "${GITHUB_REF_TYPE:-}" == "tag" && "${GITHUB_REF_NAME:-}" != "v$VERSION" ]]; then
    echo "Tag ${GITHUB_REF_NAME} does not match plugin.json version $VERSION (expected v$VERSION)" >&2
    exit 1
fi
echo "version $VERSION (code $CODE_VERSION)"

# --- SDK ---------------------------------------------------------------------
step "SDK $SDK_REF in $SDK_DIR"
if [[ ! -d "$SDK_DIR/.git" ]]; then
    git clone --quiet --depth 1 --branch "$SDK_REF" \
        https://github.com/inmusic-software/mpc-plugin-builder-sdk.git "$SDK_DIR"
fi
git -C "$SDK_DIR" log -1 --format='SDK commit %h (%cd)' --date=short

# --- build -------------------------------------------------------------------
step "Copying plugin into the SDK"
rm -rf "$SDK_DIR/plugins/DrumGrid"
mkdir -p "$SDK_DIR/plugins/DrumGrid"
(cd "$PLUGIN_SRC" && tar --exclude=./build --exclude=./dist --exclude=./DrumGrid-Info.txt -cf - .) |
    (cd "$SDK_DIR/plugins/DrumGrid" && tar -xf -)

step "Building (native + arm32 + arm64, validator)"
(cd "$SDK_DIR" && "$PY" tools/build.py plugins/DrumGrid)

# The generator cannot make pictures touchable: put a tap button over every grid cell and add
# the PATTERN page pads, then check the patched skin again.
step "Making the grid tappable, adding the pattern pads"
BUILT="$SDK_DIR/plugins/DrumGrid/build/int3ks - VST - DrumGrid"
"$PY" "$ROOT/scripts/patch_skin.py" "$BUILT/Plugin Skins" "$PLUGIN_SRC/skin_buttons.json" \
    "$SDK_DIR/plugins/DrumGrid/build/params.json"
(cd "$SDK_DIR" && "$PY" tools/validate.py "$BUILT" --params plugins/DrumGrid/build/params.json)

# --- test ----------------------------------------------------------------------
HOST_SIM="$SDK_DIR/.sdk-tools/host_sim"
[[ -x "$HOST_SIM" ]] || HOST_SIM="$SDK_DIR/.sdk-tools/host_sim.exe"
NATIVE="$(ls "$SDK_DIR"/plugins/DrumGrid/build/native/drumgrid.* | head -n 1)"

step "Host simulator test"
"$HOST_SIM" "$NATIVE" test --seconds 3

step "Pattern and grid test"
"${CXX:-c++}" -std=c++17 -O1 -I"$SDK_DIR/framework" "$ROOT/tests/pad_grid_test.cpp" -ldl -o "$SDK_DIR/.sdk-tools/pad_grid_test"
"$SDK_DIR/.sdk-tools/pad_grid_test" "$NATIVE"

rm -rf "$DIST"
mkdir -p "$DIST"

step "Rendering all 16 sounds to dist/sounds.wav"
NOTES=""
# Notes 20..35 (the 16 notes below Low Key C1) play the 16 sounds directly.
for i in $(seq 0 15); do NOTES+="${NOTES:+,}$((i)).0:$((20 + i)):120:0.1"; done
"$HOST_SIM" "$NATIVE" render --notes "$NOTES" --seconds 17 --out "$DIST/sounds.wav"

# --- package -----------------------------------------------------------------
step "Packaging"
(cd "$SDK_DIR" && "$PY" tools/package.py plugins/DrumGrid)
ZIP="$(ls "$SDK_DIR"/plugins/DrumGrid/dist/*.zip | head -n 1)"
NAME="drumgrid-$VERSION${BUILD_SUFFIX:+-$BUILD_SUFFIX}-mpc.zip"
cp "$ZIP" "$DIST/$NAME"
mkdir -p "$DIST/package"
(cd "$DIST/package" && "$PY" -m zipfile -e "$DIST/$NAME" .)

# Release notes: this version's section of CHANGELOG.md.
awk -v v="## $VERSION" '
    index($0, v) == 1 { on = 1; next }
    on && /^## / { exit }
    on { print }
' "$ROOT/CHANGELOG.md" > "$DIST/RELEASE_NOTES.md"

step "Done"
ls -la "$DIST"
