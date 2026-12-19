#!/usr/bin/env python3
"""Generate DrumGrid's skin pictures (assets/) and ui.json.

    python3 plugins/DrumGrid/art.py

Needs Pillow. The PNGs and ui.json are committed, so the build itself does not run this.

The GRID page shows the selected pattern as an 8x8 grid in the right half of the screen. Every
cell is a picture following its "Cell n" parameter (32 frames, see CellState in DrumGrid.cpp:
off, beyond the end, and "on" in 8 velocity shades per lane colour). The generator cannot make
pictures touchable, so scripts/patch_skin.py puts an invisible toggle button over each cell
after the build. Two thin bars show the playhead, and labels on the left name the lane of each
block of rows (they follow the "Row n" parameters, which the plugin sets from the pattern's length
and "Lanes").

The PATTERN page shows the 16 patterns as 4x4 pads (pattern 1 top left). The generator has no
such widget either: art.py writes their pictures and skin_buttons.json, and patch_skin.py adds
them to the page as one 16-button radio group bound to "Pattern".
"""

import json
import os

from PIL import Image, ImageDraw, ImageFont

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
PAD_OFF = (0x3B, 0x31, 0x2B, 255)       # PATTERN page pads
PAD_OFF_TEXT = (0xB8, 0xA6, 0x96, 255)
PAD_ON_TEXT = (0x21, 0x1A, 0x16, 255)
PLAYHEAD = (0xFF, 0xE2, 0xB8, 255)
CLEAR = (0, 0, 0, 0)

# GRID page geometry (page 1280 x 628; columns 3 and 4 hold the grid).
AREA_X, AREA_Y, AREA_W, AREA_H = 663, 45, 598, 559
CELL = 60          # cell size
INNER = 4          # gap between the two cells of one pad
OUTER = 12         # gap between pads
PAD = 2 * CELL + INNER
GRID = 4 * PAD + 3 * OUTER            # 532
LABEL_X, LABEL_W = 633, 78           # lane names left of the grid (column 2's Q-Link frame ends at x 631)
BAR = 12                              # playhead thickness
ROW_BAR_X = LABEL_X + LABEL_W + 4     # row playhead between the names and the grid
GRID_X = ROW_BAR_X + BAR + 6          # 733; the grid ends at 1265
GRID_Y = AREA_Y + 4
LABEL_TEXT = (0xE8, 0xD8, 0xC8, 255)
LABEL_NUMBER = (0x9B, 0x8B, 0x7B, 255)
LANE_NAMES = ("Kick", "Snare", "Clap", "CHat", "OHat", "LTom", "HTom", "Perc",
              "Rim", "Shaker", "Cowbell", "Crash", "Ride", "Conga", "Bongo", "Clave")

LAYOUT_LANES = (1, 2, 4, 8)           # "Layout" choices 1x64, 2x32, 4x16, 8x8
CELL_FRAMES = 32                      # CellState range 0..31
VEL_LEVELS = 8
ON_A_FRAME, ON_B_FRAME = 16, 24

FONT_DIRS = (os.path.join(HERE, "..", "..", ".sdk", "tools", "fonts"),)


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


def mix(a, b, t):
    return tuple(round(a[i] + (b[i] - a[i]) * t) for i in range(4))


def cell_strip(beat):
    """32 frames (CellState): 0 off A, 1 off B, 2 beyond the end, 3-15 unused (drawn as off A),
    16-23 on A and 24-31 on B, each from the softest to the loudest velocity."""
    off_a = OFF_A_BEAT if beat else OFF_A
    off_b = OFF_B_BEAT if beat else OFF_B
    looks = [(off_a, None, 0), (off_b, None, 0), (OUT, OUT_EDGE, 1)]
    looks += [(off_a, None, 0)] * (ON_A_FRAME - len(looks))
    for on, edge, off in ((ON_A, ON_A_EDGE, off_a), (ON_B, ON_B_EDGE, off_b)):
        for level in range(VEL_LEVELS):
            t = 0.35 + 0.65 * level / (VEL_LEVELS - 1)
            looks.append((mix(off, on, t), mix(off, edge, t), 2))
    assert len(looks) == CELL_FRAMES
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


def row_label_strip():
    """17 frames for the "Row n" parameters: 0 empty, k = lane k (number and name, right-aligned)."""
    frames = [Image.new("RGBA", (LABEL_W, CELL), CLEAR)]
    for k, name in enumerate(LANE_NAMES, start=1):
        def paint(d, s, k=k, name=name):
            right = (LABEL_W - 4) * s
            for text, size, colour, top in ((str(k), 17, LABEL_NUMBER, 4), (name, 21, LABEL_TEXT, 26)):
                f = font(size * s, "SemiBold")
                box = d.textbbox((0, 0), text, font=f)
                d.text((right - box[2], top * s - box[1]), text, font=f, fill=colour)
        frames.append(supersampled(LABEL_W, CELL, paint))
    return strip(frames, LABEL_W, CELL)


BG_X, BG_Y, BG_W, BG_H = GRID_X - 6, GRID_Y - 6, GRID + 12, GRID + 12


def background():
    """One rounded panel per block of 2 x 2 cells."""
    def paint(d, s):
        for py in range(4):
            for px in range(4):
                x = GRID_X - BG_X + px * (PAD + OUTER) - 4
                y = GRID_Y - BG_Y + py * (PAD + OUTER) - 4
                rounded(d, (x * s, y * s, (x + PAD + 8) * s - 1, (y + PAD + 8) * s - 1), 12 * s,
                        PANEL, PANEL_EDGE, 2 * s)
    return supersampled(BG_W, BG_H, paint)


def font(size, weight="Bold"):
    for d in FONT_DIRS:
        path = os.path.join(d, "TitilliumWeb-%s.ttf" % weight)
        if os.path.isfile(path):
            return ImageFont.truetype(path, size)
    raise SystemExit("art.py: TitilliumWeb-%s.ttf not found (run scripts/build.sh once to fetch the SDK)" % weight)


def pattern_pad(number, on):
    """One PATTERN page pad: the pattern number on a rounded square."""
    scale = 4

    def paint(d, s):
        fill, edge, text = (ON_A, ON_A_EDGE, PAD_ON_TEXT) if on else (PAD_OFF, PANEL_EDGE, PAD_OFF_TEXT)
        rounded(d, (0, 0, PAD * s - 1, PAD * s - 1), 14 * s, fill, edge, 3 * s)
        f = font(54 * s)
        label = str(number)
        box = d.textbbox((0, 0), label, font=f)
        x = (PAD * s - (box[2] - box[0])) / 2 - box[0]
        y = (PAD * s - (box[3] - box[1])) / 2 - box[1]
        d.text((x, y), label, font=f, fill=text)
    return supersampled(PAD, PAD, paint, scale)


def pattern_pad_name(number, on):
    return "pat_%02d_%s.png" % (number, "on" if on else "off")


def pattern_buttons():
    """skin_buttons.json: the PATTERN page pads for patch_skin.py (pattern 1 top left)."""
    buttons = []
    for i in range(16):
        row, col = divmod(i, 4)
        x = GRID_X + col * (PAD + OUTER)
        y = GRID_Y + row * (PAD + OUTER)
        buttons.append({"name": "pattern pad %d" % (i + 1), "param": "Pattern",
                        "onImage": pattern_pad_name(i + 1, True), "offImage": pattern_pad_name(i + 1, False),
                        "buttonId": i, "numButtonsInGroup": 16, "bounds": "%d %d %d %d" % (x, y, PAD, PAD)})
    return {"tab": "PATTERN", "buttons": buttons, "strings": {"Pattern": [str(n) for n in range(1, 17)]}}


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
    art = [{"image": "grid_bg.png", "x": BG_X, "y": BG_Y, "w": BG_W, "h": BG_H}]
    for cell in range(64):
        row, col = divmod(cell, 8)
        art.append({
            "image": "cell_beat.png" if col % 4 == 0 else "cell.png",
            "x": GRID_X + cell_pos(col), "y": GRID_Y + cell_pos(row),
            "w": CELL, "h": CELL, "param": f"Cell {cell + 1}", "frames": CELL_FRAMES})
    for row in range(8):
        art.append({"image": "row_label.png", "x": LABEL_X, "y": GRID_Y + cell_pos(row), "w": LABEL_W, "h": CELL,
                    "param": f"Row {row + 1}", "frames": 17})
    art.append({"image": "play_row.png", "x": ROW_BAR_X, "y": GRID_Y, "w": BAR, "h": GRID,
                "param": "Play Row", "frames": 16})
    art.append({"image": "play_col.png", "x": GRID_X, "y": GRID_Y + GRID + 6, "w": GRID, "h": BAR,
                "param": "Play Col", "frames": 9})
    controls = by_columns([
        [ctl("Mode", "switch"), ctl("Pattern", overlay="menu"), ctl("Length"), ctl("Swing")],
        [ctl("Velocity", "fader"), ctl("Lanes"), ctl("Loop", "switch")],
    ])
    return {"name": "GRID", "controls": controls, "art": art}


def ui():
    sound = {"name": "SOUND", "controls": by_columns([
        [ctl("Lane", overlay="menu"), ctl("Folder"), ctl("Sample"), ctl("Mute", "switch")],
        [ctl("Level", "fader"), ctl("Pan", polarity="bipolar"), ctl("Tune", polarity="bipolar"), ctl("Decay")],
        [ctl("Start"), ctl("Vel Sens"), ctl("Filter"), ctl("Reso")],
        [ctl("Mode", "switch"), ctl("Drive")],
    ])}
    pattern = {"name": "PATTERN", "controls": by_columns([
        [ctl("Mode", "switch"), ctl("Pattern", overlay="menu"), ctl("Length"), ctl("Playing")],
        [ctl("Trigger", "switch"), ctl("Voices", "switch"), ctl("Play Vel", "switch"), ctl("Pad Note")],
    ])}
    setup = {"name": "SETUP", "controls": by_columns([
        [ctl("Master", "fader"), ctl("Bus Drive"), ctl("Bus Tone")],
        [ctl("Low Key"), ctl("Note In")],
    ])}
    return {
        "kit": "amber",
        "qlinkGroups": "columns",
        "pages": [grid_page(), pattern, sound, setup],
        "style": {"background": "ff211a16", "accent": "ffe08b35", "text": "ffffffff", "muted": "ff9b8b7b"},
    }


def main():
    os.makedirs(ASSETS, exist_ok=True)
    for old in os.listdir(ASSETS):
        if old.endswith(".png"):
            os.remove(os.path.join(ASSETS, old))
    cell_strip(False).save(os.path.join(ASSETS, "cell.png"))
    cell_strip(True).save(os.path.join(ASSETS, "cell_beat.png"))
    row_playhead_strip().save(os.path.join(ASSETS, "play_row.png"))
    col_playhead_strip().save(os.path.join(ASSETS, "play_col.png"))
    row_label_strip().save(os.path.join(ASSETS, "row_label.png"))
    background().save(os.path.join(ASSETS, "grid_bg.png"))
    for n in range(1, 17):
        for on in (False, True):
            pattern_pad(n, on).save(os.path.join(ASSETS, pattern_pad_name(n, on)))
    with open(os.path.join(HERE, "skin_buttons.json"), "w") as f:
        json.dump(pattern_buttons(), f, indent=2)
        f.write("\n")
    with open(os.path.join(HERE, "ui.json"), "w") as f:
        json.dump(ui(), f, indent=2)
        f.write("\n")
    print("wrote assets/ and ui.json")


if __name__ == "__main__":
    main()
