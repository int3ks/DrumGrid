#!/usr/bin/env python3
"""Generate DrumGrid's skin pictures (assets/) and ui.json.

    python3 plugins/DrumGrid/art.py

Needs Pillow. The PNGs and ui.json are committed, so the build itself does not run this.

The GRID page shows the selected pattern as an 8x8 grid in the right half of the screen: each
MPC pad covers 2x2 cells (one per quadrant). Every cell is a picture following its "Cell n"
parameter (6 frames, see CellState in DrumGrid.cpp). The generator cannot make pictures
touchable, so scripts/patch_skin.py puts an invisible toggle button over each cell after the
build. Two thin bars show the playhead, and a strip on the right marks which rows belong to
which lane (it follows "Layout").
"""

import json
import os

from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
ASSETS = os.path.join(HERE, "assets")

# Colours (RGBA)
BG = (0x21, 0x1A, 0x16, 255)
PANEL = (0x2C, 0x24, 0x1F, 255)
PANEL_EDGE = (0x45, 0x38, 0x2F, 255)
ON_A = (0xE0, 0x8B, 0x35, 255)          # lane colour A (amber)
ON_A_EDGE = (0xFF, 0xC2, 0x7A, 255)
ON_B = (0x3F, 0xB0, 0xC0, 255)          # lane colour B (teal), every other lane in a multi-lane layout
ON_B_EDGE = (0x9C, 0xE6, 0xF0, 255)
OFF_A = (0x3B, 0x31, 0x2B, 255)
OFF_A_BEAT = (0x55, 0x46, 0x3B, 255)
OFF_B = (0x2C, 0x36, 0x38, 255)
OFF_B_BEAT = (0x3C, 0x4B, 0x4E, 255)
OUT = (0x26, 0x1F, 0x1B, 255)           # beyond the pattern's end
OUT_EDGE = (0x33, 0x2A, 0x25, 255)
TAP = (0xFF, 0xE2, 0xB8, 255)           # edge of a cell just tapped on, until the plugin answers
PLAYHEAD = (0xFF, 0xE2, 0xB8, 255)
CLEAR = (0, 0, 0, 0)

# GRID page geometry (page 1280 x 628; columns 3 and 4 hold the grid).
AREA_X, AREA_Y, AREA_W, AREA_H = 663, 45, 598, 559
CELL = 60          # cell size
INNER = 4          # gap between the two cells of one pad
OUTER = 12         # gap between pads
PAD = 2 * CELL + INNER
GRID = 4 * PAD + 3 * OUTER            # 532
GRID_X = AREA_X + 30                  # room on the left for the row playhead
GRID_Y = AREA_Y + 4
BAR = 12                              # playhead and lane strip thickness
STRIP_X = GRID_X + GRID + 10          # lane strip right of the grid

LAYOUT_LANES = (1, 2, 4, 8)           # "Layout" choices 1x64, 2x32, 4x16, 8x8


def cell_pos(i):
    """Top-left of cell i (0..7) along one axis, relative to the grid's origin."""
    return (i // 2) * (PAD + OUTER) + (i % 2) * (CELL + INNER)


def rounded(draw, box, radius, fill, outline=None, width=1):
    draw.rounded_rectangle(box, radius=radius, fill=fill, outline=outline, width=width)


def supersampled(w, h, paint, scale=4):
    """Draw at `scale`x and shrink, for smooth edges."""
    img = Image.new("RGBA", (w * scale, h * scale), CLEAR)
    paint(ImageDraw.Draw(img), scale)
    return img.resize((w, h), Image.LANCZOS)


def strip(frames, w, h):
    out = Image.new("RGBA", (w, h * len(frames)), CLEAR)
    for k, f in enumerate(frames):
        out.paste(f, (0, k * h))
    return out


def cell_strip(beat):
    """6 frames (CellState): off A, off B, beyond the end, on A, on B, on A (just tapped)."""
    looks = [
        (OFF_A_BEAT if beat else OFF_A, None, 0),
        (OFF_B_BEAT if beat else OFF_B, None, 0),
        (OUT, OUT_EDGE, 1),
        (ON_A, ON_A_EDGE, 2),
        (ON_B, ON_B_EDGE, 2),
        (ON_A, TAP, 3),
    ]
    frames = []
    for fill, edge, width in looks:
        def paint(d, s, fill=fill, edge=edge, width=width):
            rounded(d, (0, 0, CELL * s - 1, CELL * s - 1), 8 * s, fill, edge, max(1, width * s) if edge else 1)
        frames.append(supersampled(CELL, CELL, paint))
    return strip(frames, CELL, CELL)


def row_playhead_strip():
    """16 frames, see updatePlayhead(): 0 stopped; 1-8 one row (1x64); 9-12 a row in each of
    2 lanes (2x32); 13-14 a row in each of 4 lanes (4x16); 15 every row (8x8)."""
    frames = [Image.new("RGBA", (BAR, GRID), CLEAR)]
    for lanes in LAYOUT_LANES:
        rows_per_lane = 8 // lanes
        for r in range(rows_per_lane):
            rows = [b * rows_per_lane + r for b in range(lanes)]

            def paint(d, s, rows=rows):
                for row in rows:
                    a = cell_pos(row)
                    rounded(d, (0, a * s, BAR * s - 1, (a + CELL) * s - 1), 5 * s, PLAYHEAD)
            frames.append(supersampled(BAR, GRID, paint))
    assert len(frames) == 16
    return strip(frames, BAR, GRID)


def col_playhead_strip():
    """9 frames: frame 0 empty (stopped), frame k marks column k."""
    frames = [Image.new("RGBA", (GRID, BAR), CLEAR)]
    for k in range(1, 9):
        a = cell_pos(k - 1)

        def paint(d, s, a=a):
            rounded(d, (a * s, 0, (a + CELL) * s - 1, BAR * s - 1), 5 * s, PLAYHEAD)
        frames.append(supersampled(GRID, BAR, paint))
    return strip(frames, GRID, BAR)


def lane_strip():
    """4 frames (one per layout): a bar per lane beside its rows, alternating colours A and B."""
    frames = []
    for lanes in LAYOUT_LANES:
        rows_per_lane = 8 // lanes

        def paint(d, s, lanes=lanes, rows_per_lane=rows_per_lane):
            for b in range(lanes):
                top = cell_pos(b * rows_per_lane)
                bottom = cell_pos((b + 1) * rows_per_lane - 1) + CELL
                rounded(d, (0, top * s, BAR * s - 1, bottom * s - 1), 5 * s, ON_B if b % 2 else ON_A)
        frames.append(supersampled(BAR, GRID, paint))
    return strip(frames, BAR, GRID)


def background():
    """One rounded panel per MPC pad behind its four cells."""
    def paint(d, s):
        for py in range(4):
            for px in range(4):
                x = GRID_X - AREA_X + px * (PAD + OUTER) - 4
                y = GRID_Y - AREA_Y + py * (PAD + OUTER) - 4
                rounded(d, (x * s, y * s, (x + PAD + 8) * s - 1, (y + PAD + 8) * s - 1), 12 * s,
                        PANEL, PANEL_EDGE, 2 * s)
    return supersampled(AREA_W, AREA_H, paint)


def ctl(param, widget="knob", **extra):
    c = {"param": param, "widget": widget}
    c.update(extra)
    return c


def by_columns(columns):
    """ui.json lists a page's 16 slots row by row; build them from 4 columns of 4."""
    cols = [list(c) + ["empty"] * (4 - len(c)) for c in columns]
    cols += [["empty"] * 4] * (4 - len(cols))
    return [cols[c][r] for r in range(4) for c in range(4)]


def grid_page():
    art = [{"image": "grid_bg.png", "x": AREA_X, "y": AREA_Y, "w": AREA_W, "h": AREA_H}]
    for cell in range(64):
        row, col = divmod(cell, 8)
        art.append({
            "image": "cell_beat.png" if col % 4 == 0 else "cell.png",
            "x": GRID_X + cell_pos(col), "y": GRID_Y + cell_pos(row),
            "w": CELL, "h": CELL, "param": f"Cell {cell + 1}", "frames": 6})
    art.append({"image": "play_row.png", "x": AREA_X + 6, "y": GRID_Y, "w": BAR, "h": GRID,
                "param": "Play Row", "frames": 16})
    art.append({"image": "play_col.png", "x": GRID_X, "y": GRID_Y + GRID + 6, "w": GRID, "h": BAR,
                "param": "Play Col", "frames": 9})
    art.append({"image": "lane_strip.png", "x": STRIP_X, "y": GRID_Y, "w": BAR, "h": GRID,
                "param": "Layout", "frames": 4})
    controls = by_columns([
        [ctl("Mode", "switch"), ctl("Pattern", overlay="menu"), ctl("Length"), ctl("Swing")],
        [ctl("Layout", "switch"), ctl("Lane"), ctl("Page"), ctl("Trigger", "switch")],
    ])
    return {"name": "GRID", "controls": controls, "art": art}


def ui():
    sound = {"name": "SOUND", "controls": by_columns([
        [ctl("Sound", overlay="menu"), ctl("Level", "fader"), ctl("Pan", polarity="bipolar"), ctl("Mute", "switch")],
        [ctl("Tune", polarity="bipolar"), ctl("Decay"), ctl("Start"), ctl("Vel Sens")],
        [ctl("Filter"), ctl("Reso"), ctl("Drive")],
    ])}
    setup = {"name": "SETUP", "controls": by_columns([
        [ctl("Master", "fader"), ctl("Bus Drive"), ctl("Bus Tone"), ctl("Voices", "switch")],
        [ctl("Pad Note"), ctl("Pad Order", "switch"), ctl("Pad Axes", "switch"), ctl("Pad Flip", "switch")],
        [ctl("Pad Bank"), ctl("Edit Vel"), ctl("Play Vel", "switch"), ctl("Playing")],
        [ctl("Pad In"), ctl("Pad XY")],
    ])}
    return {
        "kit": "amber",
        "qlinkGroups": "columns",
        "pages": [grid_page(), sound, setup],
        "style": {"background": "ff211a16", "accent": "ffe08b35", "text": "ffffffff", "muted": "ff9b8b7b"},
    }


def main():
    os.makedirs(ASSETS, exist_ok=True)
    for old in ("cell.png", "cell_beat.png", "play_row.png", "play_col.png", "grid_bg.png", "lane_strip.png"):
        path = os.path.join(ASSETS, old)
        if os.path.exists(path):
            os.remove(path)
    cell_strip(False).save(os.path.join(ASSETS, "cell.png"))
    cell_strip(True).save(os.path.join(ASSETS, "cell_beat.png"))
    row_playhead_strip().save(os.path.join(ASSETS, "play_row.png"))
    col_playhead_strip().save(os.path.join(ASSETS, "play_col.png"))
    lane_strip().save(os.path.join(ASSETS, "lane_strip.png"))
    background().save(os.path.join(ASSETS, "grid_bg.png"))
    with open(os.path.join(HERE, "ui.json"), "w") as f:
        json.dump(ui(), f, indent=2)
        f.write("\n")
    print("wrote assets/ and ui.json")


if __name__ == "__main__":
    main()
