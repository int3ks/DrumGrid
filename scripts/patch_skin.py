#!/usr/bin/env python3
"""Make DrumGrid's touchscreen grid tappable and add the PATTERN page pads.

    python3 scripts/patch_skin.py "<built plugin folder>/Plugin Skins" <skin_buttons.json> <params.json>

The SDK's generator (gen_ui.py) turns the grid cells in ui.json into pictures, and pictures take
no touches. This script adds, after the build, an invisible toggle button (the kit's transparent
hit_area.png) over every grid cell picture, bound to the same "Cell n" parameter. The MPC lights
such a button while its parameter is in the upper half of its range, and a tap writes the other
end: 0 on a lit cell (step off), the maximum on a dark one (step on). See CellState in
src/DrumGrid.cpp.

It also adds the buttons listed in skin_buttons.json (written by art.py) to the page they name:
the 14 PATTERN pads, a radio group bound to "Pattern", and the momentary "Clear Lane" button on
GRID (its handle is wrapped in ResetOnGestureEnd/, so it returns to 0 when the finger lifts; the
generator only makes toggles). A radio group needs replacementStrings for
its parameter (one text per button). The generator writes them only for parameters the SDK tools
take for choices, and they take "Pattern" (choices "1".."16") for a number, so skin_buttons.json
lists them under "strings" and they are added here. params.json (from the build) turns a
parameter's name into its index.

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


def tap_button(name, handle, bounds, on_image=HIT_IMAGE, off_image=HIT_IMAGE, button_id=1, group=1, focus="No"):
    """A button bound to one parameter, the shape gen_ui.py uses for its own buttons. With the
    defaults: an invisible toggle (the kit's transparent hit area)."""
    data = obj(("version", 2), ("onImage", on_image), ("offImage", off_image), ("buttonId", button_id),
               ("numButtonsInGroup", group), ("handleName", "Data"), ("gestureBehaviour", "Instant"))
    return obj(
        ("version", 2),
        ("componentData", obj(("version", 1), ("name", name), ("type", "Button"), ("data", data))),
        ("handle remapping", obj(("version", 1), ("map", [obj(("key", "Data"), ("value", handle))]))),
        ("bounds", obj(("version", 1), ("acceptsHWFocus", focus), ("showWhenDataModelInvalid", "Show"),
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


def add_buttons(tui, spec, params, skin_dir):
    """Add the buttons of skin_buttons.json to their page (a button's "tab", else the file's).
    Returns the count, or an error text."""
    def page(name):
        tab = next((t for t in tui.get("pageData").get("tabs") if t.get("tabName") == name), None)
        return None if tab is None else tab.get("componentDefinition").get("componentsData")
    index = {p["name"]: p["index"] for p in params["params"]}
    added = 0
    strings = tui.get("pageData").get("replacementStrings")
    have = {r.get("key") for r in strings}
    for name, texts in spec.get("strings", {}).items():
        if name not in index:
            return "no parameter named %s" % name
        key = "Parameter %d" % index[name]
        if key not in have:
            strings.append(obj(("key", key), ("value", list(texts))))
    for b in spec["buttons"]:
        children = page(b.get("tab", spec["tab"]))
        if children is None:
            return "no page named %s" % b.get("tab", spec["tab"])
        existing = {e.get("componentData").get("name") for e in children if isinstance(e, Pairs)}
        if b["param"] not in index:
            return "no parameter named %s" % b["param"]
        for image in (b["onImage"], b["offImage"]):
            if not os.path.isfile(os.path.join(skin_dir, image)):
                return "%s is missing" % image
        if b["name"] in existing:
            continue
        handle = "Parameter %d" % index[b["param"]]
        if b.get("momentary"):
            handle = "ResetOnGestureEnd/" + handle
        children.append(tap_button(b["name"], handle, b["bounds"], b["onImage"], b["offImage"],
                                   b["buttonId"], b["numButtonsInGroup"], "Yes" if b.get("momentary") else "No"))
        added += 1
    return added


def main(argv):
    if len(argv) != 4:
        print(__doc__)
        return 2
    skin_dir = argv[1]
    path = os.path.join(skin_dir, "TUI.json")
    if not os.path.isfile(os.path.join(skin_dir, HIT_IMAGE)):
        print("patch_skin: %s is missing from %s" % (HIT_IMAGE, skin_dir))
        return 1
    with open(argv[2], "r", encoding="utf-8") as fh:
        spec = json.load(fh)
    with open(argv[3], "r", encoding="utf-8") as fh:
        params = json.load(fh)
    tui = load(path)
    total = 0
    for tab in tui.get("pageData").get("tabs"):
        root = tab.get("componentDefinition")
        if root is not None:
            total += patch_children(root.get("componentsData"))
    for item in tui.get("pageData").get("componentDefinitions").get("localComponentDefinitions"):
        total += patch_children(item.get("value").get("componentsData"))
    buttons = add_buttons(tui, spec, params, skin_dir)
    if isinstance(buttons, str):
        print("patch_skin: %s" % buttons)
        return 1
    with open(path, "w", encoding="utf-8", newline="\n") as fh:
        fh.write(dump(tui) + "\n")
    print("patch_skin: %d tap buttons added over the grid cells, %d more buttons" % (total, buttons))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
