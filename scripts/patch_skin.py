#!/usr/bin/env python3
"""Make DrumGrid's touchscreen grid tappable.

    python3 scripts/patch_skin.py "<built plugin folder>/Plugin Skins"

The SDK's generator (gen_ui.py) turns the grid cells in ui.json into pictures, and pictures take
no touches. This script adds, after the build, an invisible toggle button (the kit's transparent
hit_area.png) over every grid cell picture, bound to the same "Cell n" parameter. The MPC lights
such a button while its parameter is in the upper half of its range, and a tap writes the other
end: 0 on a lit cell (step off), the maximum on a dark one (step on). See CellState in
src/DrumGrid.cpp.

TUI.json has objects with two "version" keys (overlay widgets), which ordinary JSON tools would
merge, so the file is read and written as ordered key/value pairs. Running the script twice
changes nothing.
"""

import json
import os
import sys

CELL_IMAGES = ("cell.png", "cell_beat.png")
HIT_IMAGE = "hit_area.png"
TAP_PREFIX = "cell tap "


class Pairs(list):
    """A JSON object as a list of (key, value) pairs, duplicates and order kept."""

    def get(self, key, default=None):
        for k, v in self:
            if k == key:
                return v
        return default


def load(path):
    with open(path, "r", encoding="utf-8") as fh:
        return json.load(fh, object_pairs_hook=Pairs)


def dump(value, indent=0):
    pad = "  " * indent
    if isinstance(value, Pairs):
        if not value:
            return "{}"
        items = ['%s  %s: %s' % (pad, json.dumps(k), dump(v, indent + 1)) for k, v in value]
        return "{\n" + ",\n".join(items) + "\n" + pad + "}"
    if isinstance(value, list):
        if not value:
            return "[]"
        items = ["%s  %s" % (pad, dump(v, indent + 1)) for v in value]
        return "[\n" + ",\n".join(items) + "\n" + pad + "]"
    return json.dumps(value, ensure_ascii=False)


def obj(*pairs):
    return Pairs(pairs)


def tap_button(name, handle, bounds):
    """An invisible toggle button: the shape gen_ui.py uses for its own hit areas."""
    data = obj(("version", 2), ("onImage", HIT_IMAGE), ("offImage", HIT_IMAGE), ("buttonId", 1),
               ("numButtonsInGroup", 1), ("handleName", "Data"), ("gestureBehaviour", "Instant"))
    return obj(
        ("version", 2),
        ("componentData", obj(("version", 1), ("name", name), ("type", "Button"), ("data", data))),
        ("handle remapping", obj(("version", 1), ("map", [obj(("key", "Data"), ("value", handle))]))),
        ("bounds", obj(("version", 1), ("acceptsHWFocus", "No"), ("showWhenDataModelInvalid", "Show"),
                       ("whenVisible", "Always"), ("boundsType", "Absolute"), ("bounds", bounds))))


def patch_children(children):
    """Append a tap button for every cell picture in one component's children. Returns the count."""
    existing = {e.get("componentData").get("name") for e in children if isinstance(e, Pairs)}
    added = []
    for e in children:
        if not isinstance(e, Pairs):
            continue
        cd = e.get("componentData")
        data = cd.get("data") if cd else None
        if not cd or cd.get("type") != "Image" or not isinstance(data, Pairs) or data.get("image") not in CELL_IMAGES:
            continue
        remap = e.get("handle remapping").get("map")
        handle = next((m.get("value") for m in remap if m.get("key") == "Data"), None)
        if not handle:
            continue
        name = TAP_PREFIX + handle
        if name in existing:
            continue
        added.append(tap_button(name, handle, e.get("bounds").get("bounds")))
    # Last in the list = on top of the pictures and controls drawn before.
    children.extend(added)
    return len(added)


def main(argv):
    if len(argv) != 2:
        print(__doc__)
        return 2
    path = os.path.join(argv[1], "TUI.json")
    if not os.path.isfile(os.path.join(argv[1], HIT_IMAGE)):
        print("patch_skin: %s is missing from %s" % (HIT_IMAGE, argv[1]))
        return 1
    tui = load(path)
    total = 0
    for tab in tui.get("pageData").get("tabs"):
        root = tab.get("componentDefinition")
        if root is not None:
            total += patch_children(root.get("componentsData"))
    for item in tui.get("pageData").get("componentDefinitions").get("localComponentDefinitions"):
        total += patch_children(item.get("value").get("componentsData"))
    with open(path, "w", encoding="utf-8", newline="\n") as fh:
        fh.write(dump(tui) + "\n")
    print("patch_skin: %d tap buttons added over the grid cells" % total)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
