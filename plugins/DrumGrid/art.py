#!/usr/bin/env python3
"""Generate DrumGrid's skin pictures (assets/) and ui.json.

    python3 plugins/DrumGrid/art.py

Needs Pillow. The PNGs and ui.json are committed, so the build itself does not run this.
The GRID page shows the selected lane's 64 steps as an 8x8 grid in the right half of the
screen: each MPC pad covers 2x2 cells (one per quadrant), and two thin bars show the playhead.
"""

import json
import os

from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
ASSETS = os.path.join(HERE, "assets")

LANES = ["Kick", "Snare", "Clap", "CHat", "OHat", "LTom", "HTom", "Perc",
         "Rim", "Shaker", "Cowbell", "Crash", "Ride", "Conga", "Bongo", "Clave"]

# Colours (RGBA)
BG = (0x21, 0x1A, 0x16, 255)
PANEL = (0x2C, 0x24, 0x1F, 255)
PANEL_EDGE = (0x45, 0x38, 0x2F, 255)
CELL_OFF = (0x3B, 0x31, 0x2B, 255)
CELL_OFF_BEAT = (0x52, 0x44, 0x3A, 255)
CELL_ON = (0xE0, 0x8B, 0x35, 255)
CELL_ON_EDGE = (0xFF, 0xC2, 0x7A, 255)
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
BAR = 12                              # playhead bar thickness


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


def cell_strip(off_colour):
    frames = []
    for on in (False, True):
        def paint(d, s, on=on):
            if on:
                rounded(d, (0, 0, CELL * s - 1, CELL * s - 1), 8 * s, CELL_ON, CELL_ON_EDGE, 2 * s)
            else:
                rounded(d, (0, 0, CELL * s - 1, CELL * s - 1), 8 * s, off_colour)
        frames.append(supersampled(CELL, CELL, paint))
    strip = Image.new("RGBA", (CELL, CELL * 2), CLEAR)
    for k, f in enumerate(frames):
        strip.paste(f, (0, k * CELL))
    return strip


def playhead_strip(vertical):
    """9 frames: frame 0 empty (stopped), frame k marks row/column k."""
    w, h = (BAR, GRID) if vertical else (GRID, BAR)
    strip = Image.new("RGBA", (w, h * 9), CLEAR)
    for k in range(1, 9):
        a = cell_pos(k - 1)

        def paint(d, s, a=a):
            if vertical:
                rounded(d, (0, a * s, BAR * s - 1, (a + CELL) * s - 1), 5 * s, PLAYHEAD)
            else:
                rounded(d, (a * s, 0, (a + CELL) * s - 1, BAR * s - 1), 5 * s, PLAYHEAD)
        strip.paste(supersampled(w, h, paint), (0, k * h))
    return strip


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


def lane_page(name, suffix, widget, **extra):
    return {"name": name, "controls": by_columns(
        [[ctl(f"{LANES[c * 4 + r]} {suffix}", widget, **extra) for r in range(4)] for c in range(4)])}


def grid_page():
    art = [{"image": "grid_bg.png", "x": AREA_X, "y": AREA_Y, "w": AREA_W, "h": AREA_H}]
    for step in range(64):
        row, col = divmod(step, 8)
        art.append({
            "image": "cell_beat.png" if col % 4 == 0 else "cell.png",
            "x": GRID_X + cell_pos(col), "y": GRID_Y + cell_pos(row),
            "w": CELL, "h": CELL, "param": f"G{step + 1}", "frames": 2})
    art.append({"image": "play_row.png", "x": AREA_X + 6, "y": GRID_Y, "w": BAR, "h": GRID,
                "param": "Play Row", "frames": 9})
    art.append({"image": "play_col.png", "x": GRID_X, "y": GRID_Y + GRID + 6, "w": GRID, "h": BAR,
                "param": "Play Col", "frames": 9})
    controls = by_columns([
        [ctl("Lane", overlay="menu"), ctl("Pads", "switch"), ctl("Pad Note"), ctl("Pad Order", "switch")],
        [ctl("Pad In"), ctl("Pad XY"), ctl("Pad Axes", "switch"), ctl("Pad Flip", "switch")],
    ])
    return {"name": "GRID", "controls": controls, "art": art}


def ui():
    steps = {"name": "STEPS", "controls": by_columns([
        [ctl("Lane", overlay="menu"), ctl("Page", overlay="menu"), ctl("Length", "switch"), ctl("Swing")],
        [ctl(f"Step {i}", "switch") for i in range(1, 5)],
        [ctl(f"Step {i}", "switch") for i in range(5, 9)],
        [ctl("Master", "fader")],
    ])}
    velocity = {"name": "VELOCITY", "controls": by_columns([
        [ctl("Lane", overlay="menu"), ctl("Page", overlay="menu")],
        [ctl(f"Vel {i}", "fader") for i in range(1, 5)],
        [ctl(f"Vel {i}", "fader") for i in range(5, 9)],
    ])}
    fx = {"name": "FX", "controls": by_columns([
        [ctl("Bus Drive"), ctl("Bus Tone"), ctl("Master", "fader")],
    ])}
    return {
        "kit": "amber",
        "qlinkGroups": "columns",
        "pages": [
            steps,
            grid_page(),
            velocity,
            lane_page("MIXER", "Lvl", "fader"),
            lane_page("TUNE", "Tune", "knob", polarity="bipolar"),
            lane_page("DECAY", "Decay", "knob"),
            lane_page("DRIVE", "Drive", "knob"),
            fx,
        ],
        "style": {"background": "ff211a16", "accent": "ffe08b35", "text": "ffffffff", "muted": "ff9b8b7b"},
    }


def main():
    os.makedirs(ASSETS, exist_ok=True)
    cell_strip(CELL_OFF).save(os.path.join(ASSETS, "cell.png"))
    cell_strip(CELL_OFF_BEAT).save(os.path.join(ASSETS, "cell_beat.png"))
    playhead_strip(True).save(os.path.join(ASSETS, "play_row.png"))
    playhead_strip(False).save(os.path.join(ASSETS, "play_col.png"))
    background().save(os.path.join(ASSETS, "grid_bg.png"))
    with open(os.path.join(HERE, "ui.json"), "w") as f:
        json.dump(ui(), f, indent=2)
        f.write("\n")
    print("wrote assets/ and ui.json")


if __name__ == "__main__":
    main()
