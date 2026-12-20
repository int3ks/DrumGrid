#!/usr/bin/env python3
"""Generate DrumGrid's skin pictures (assets/) and ui.json.

    python3 plugins/DrumGrid/art.py

Needs Pillow. The PNGs and ui.json are committed, so the build itself does not run this.

The GRID page shows the selected pattern as an 8x8 grid in the right half of the screen. Every
cell is a picture following its "Cell n" parameter (128 frames, see CellState in DrumGrid.cpp:
beyond the end, off, and "on" in 8 velocity shades, in each of the 8 lane colours). The generator cannot make
pictures touchable, so scripts/patch_skin.py puts an invisible toggle button over each cell
after the build. Two thin bars show the playhead, and labels on the left name the lane of each
block of rows in its colour (they follow the "Row n" parameters, which the plugin sets from the
pattern's length, "Lanes" and the lane colours).

The PATTERN page shows the 14 patterns as pads, laid out like the MPC's pads (pattern 1 bottom
left, 13 top left; the last two places stay empty). The generator has no such widget either:
art.py writes their pictures and skin_buttons.json, and patch_skin.py adds them to the page as
one 14-button radio group bound to "Pattern". The same way the GRID page gets the momentary
"Clear Lane" button.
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
ON_A = (0xE0, 0x8B, 0x35, 255)          # PATTERN page: the selected pad (amber)
ON_A_EDGE = (0xFF, 0xC2, 0x7A, 255)
# Lane colours, in the order of the "Color" choices (kColorNames in DrumGrid.cpp).
LANE_COLORS = (
    (0xF2, 0xC9, 0x2E, 255),   # Yellow
    (0xF0, 0x8A, 0x2C, 255),   # Orange
    (0xE8, 0x4F, 0x4F, 255),   # Red
    (0xEC, 0x6F, 0xB4, 255),   # Pink
    (0xA7, 0x78, 0xF0, 255),   # Purple
    (0x4F, 0x93, 0xF2, 255),   # Blue
    (0x3F, 0xC7, 0xD0, 255),   # Cyan
    (0x62, 0xCC, 0x5C, 255),   # Green
)
WHITE = (0xFF, 0xFF, 0xFF, 255)
OFF_BASE = (0x33, 0x2B, 0x26, 255)      # an off cell: this, tinted with the lane colour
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
CELL_FRAMES = 128                     # CellState range 0..127
VEL_LEVELS = 7
OFF_FRAME, OFF_PLAY_FRAME, ON_FRAME, ON_PLAY_FRAME = 1, 9, 64, 120   # CellState
LABEL_FRAMES = 1 + 16 * len(LANE_COLORS)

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


def off_look(colour, beat):
    return mix(OFF_BASE, colour, 0.26 if beat else 0.16)


def cell_strip(beat):
    """128 frames (CellState): 0 beyond the end, 1-8 off in lane colour 1-8, 9-16 off under the
    playhead, 17-63 unused (drawn as beyond the end), 64 + colour * 7 + level on, from the softest
    to the loudest velocity, 120-127 on under the playhead (bright, with a white rim)."""
    out = (OUT, OUT_EDGE, 1)
    looks = [out] + [(off_look(c, beat), None, 0) for c in LANE_COLORS]
    looks += [(mix(mix(off_look(c, beat), c, 0.25), WHITE, 0.1), WHITE, 3) for c in LANE_COLORS]
    looks += [out] * (ON_FRAME - len(looks))
    for colour in LANE_COLORS:
        off = off_look(colour, beat)
        edge = mix(colour, WHITE, 0.45)
        for level in range(VEL_LEVELS):
            t = 0.35 + 0.65 * level / (VEL_LEVELS - 1)
            looks.append((mix(off, colour, t), mix(off, edge, t), 2))
    assert len(looks) == ON_PLAY_FRAME
    looks += [(mix(colour, WHITE, 0.45), WHITE, 4) for colour in LANE_COLORS]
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
    """129 frames for the "Row n" parameters: 0 empty, 1 + lane * 8 + colour = the lane's number
    and name (right-aligned), the name in the lane colour."""
    frames = [Image.new("RGBA", (LABEL_W, CELL), CLEAR)]
    for k, name in enumerate(LANE_NAMES, start=1):
        for colour in LANE_COLORS:
            def paint(d, s, k=k, name=name, colour=colour):
                right = (LABEL_W - 4) * s
                for text, size, fill, top in ((str(k), 17, LABEL_NUMBER, 4), (name, 21, colour, 26)):
                    f = font(size * s, "SemiBold")
                    box = d.textbbox((0, 0), text, font=f)
                    d.text((right - box[2], top * s - box[1]), text, font=f, fill=fill)
            frames.append(supersampled(LABEL_W, CELL, paint))
    assert len(frames) == LABEL_FRAMES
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
    raise SystemExit("art.py: TitilliumWeb-%s.ttf not found (run python scripts/build.py once to fetch the SDK)" % weight)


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


PATTERNS = 14
CLEAR_X, CLEAR_Y, CLEAR_W, CLEAR_H = 352, 512, 260, 76   # GRID page, column 2, last slot


def clear_button(on):
    """The "Clear Lane" button: lit while pressed."""
    def paint(d, s):
        fill, edge, text = ((0xE8, 0x4F, 0x4F, 255), (0xFF, 0x9C, 0x9C, 255), WHITE) if on else \
                           (PAD_OFF, PANEL_EDGE, LABEL_TEXT)
        rounded(d, (0, 0, CLEAR_W * s - 1, CLEAR_H * s - 1), 12 * s, fill, edge, 3 * s)
        f = font(28 * s, "SemiBold")
        label = "Clear Lane"
        box = d.textbbox((0, 0), label, font=f)
        x = (CLEAR_W * s - (box[2] - box[0])) / 2 - box[0]
        y = (CLEAR_H * s - (box[3] - box[1])) / 2 - box[1]
        d.text((x, y), label, font=f, fill=text)
    return supersampled(CLEAR_W, CLEAR_H, paint)


def pattern_buttons():
    """skin_buttons.json for patch_skin.py: the PATTERN page pads, in reading order
    (pattern 1 top left, 4 top right, 13 and 14 in the bottom row), and the GRID page's Clear Lane button."""
    buttons = []
    for i in range(PATTERNS):
        row, col = i // 4, i % 4
        x = GRID_X + col * (PAD + OUTER)
        y = GRID_Y + row * (PAD + OUTER)
        buttons.append({"name": "pattern pad %d" % (i + 1), "param": "Pattern",
                        "onImage": pattern_pad_name(i + 1, True), "offImage": pattern_pad_name(i + 1, False),
                        "buttonId": i, "numButtonsInGroup": PATTERNS, "bounds": "%d %d %d %d" % (x, y, PAD, PAD)})
    buttons.append({"name": "clear lane", "tab": "GRID", "param": "Clear Lane", "momentary": True,
                    "onImage": "clear_on.png", "offImage": "clear_off.png", "buttonId": 1, "numButtonsInGroup": 1,
                    "bounds": "%d %d %d %d" % (CLEAR_X, CLEAR_Y, CLEAR_W, CLEAR_H)})
    return {"tab": "PATTERN", "buttons": buttons, "strings": {"Pattern": [str(n) for n in range(1, PATTERNS + 1)]}}


HELP_X, HELP_Y, HELP_W, HELP_H = 23, 45, 1238, 559   # the whole page

# The HILFE page: three panels of short German notes. "**...**" lines are headings.
HELP_TEXT = [
    ["**Tasten (nur weiße)**",
     "C-1 bis B0: Pattern 1–14 abfeuern,",
     "  immer, in jedem Mode",
     "ab C1, Mode Edit: Steps einschalten,",
     "  mit Anschlagstärke",
     "ab C1, Mode Sound: Sounds 1–16",
     "  spielen, wählt auch die Lane",
     "",
     "**Pads einrichten**",
     "Pad-Modus Notes, C, Major,",
     "Start on root note",
     "Pad 1 = C-1: Pads feuern Pattern",
     "Pad 1 = C1: Pads = Steps / Sounds"],
    ["**GRID**",
     "Zelle antippen: Step an / aus",
     "  (Ausschalten nur hier)",
     "Velocity: der zuletzt",
     "  eingeschaltete Step",
     "Length 1–64: das Raster zeigt",
     "  1, 2, 4 oder 8 Lanes",
     "Top Lane: Lane der ersten Zeile",
     "Clear Lane: löscht die zuletzt",
     "  geänderte Lane",
     "Loop: Pattern läuft mit der MPC",
     "Weißer Rand: der Step, der spielt"],
    ["**PATTERN**",
     "Pattern zum Bearbeiten wählen",
     "Trigger (je Pattern): Fire / Gate / Loop",
     "Voices: Mono / Poly",
     "Pressure (je Pattern): Druck auf die",
     "  gehaltene Taste = Lautstärke",
     "",
     "**SOUND**",
     "Alle Regler einer Lane, Sample",
     "aus Content, Reverb / Delay",
     "",
     "**SETUP**",
     "Master, Bus, Reverb Size / Tone,",
     "Delay Time / Feedback, Note In"],
]


def help_page_art():
    """The HILFE page picture."""
    cols = len(HELP_TEXT)
    gap = 16
    col_w = (HELP_W - gap * (cols - 1)) // cols

    def paint(d, s):
        head, body = font(30 * s), font(23 * s, "Regular")
        for c, lines in enumerate(HELP_TEXT):
            x0 = c * (col_w + gap)
            rounded(d, (x0 * s, 0, (x0 + col_w) * s - 1, HELP_H * s - 1), 14 * s, PANEL, PANEL_EDGE, 2 * s)
            y = 18
            for line in lines:
                if line.startswith("**"):
                    d.text(((x0 + 22) * s, y * s), line.strip("*"), font=head, fill=ON_A)
                    y += 42
                elif line == "":
                    y += 16
                else:
                    d.text(((x0 + 22) * s, y * s), line, font=body, fill=LABEL_TEXT)
                    y += 33
    return supersampled(HELP_W, HELP_H, paint, 2)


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
                    "param": f"Row {row + 1}", "frames": LABEL_FRAMES})
    art.append({"image": "play_row.png", "x": ROW_BAR_X, "y": GRID_Y, "w": BAR, "h": GRID,
                "param": "Play Row", "frames": 16})
    art.append({"image": "play_col.png", "x": GRID_X, "y": GRID_Y + GRID + 6, "w": GRID, "h": BAR,
                "param": "Play Col", "frames": 9})
    controls = by_columns([
        [ctl("Mode", "switch"), ctl("Pattern", overlay="menu"), ctl("Length"), ctl("Swing")],
        [ctl("Velocity", "fader"), ctl("Top Lane", overlay="menu"), ctl("Loop", "switch")],
    ])
    return {"name": "GRID", "controls": controls, "art": art}


def ui():
    sound = {"name": "SOUND", "controls": by_columns([
        [ctl("Lane", overlay="menu"), ctl("Sample"), ctl("Color", overlay="menu"), ctl("Mute", "switch")],
        [ctl("Level", "fader"), ctl("Pan", polarity="bipolar"), ctl("Tune", polarity="bipolar"), ctl("Decay")],
        [ctl("Start"), ctl("Vel Sens"), ctl("Filter"), ctl("Reso")],
        [ctl("Mode", "switch"), ctl("Drive"), ctl("Reverb"), ctl("Delay")],
    ])}
    pattern = {"name": "PATTERN", "controls": by_columns([
        [ctl("Mode", "switch"), ctl("Pattern", overlay="menu"), ctl("Length"), ctl("Playing")],
        [ctl("Trigger", "switch"), ctl("Voices", "switch"), ctl("Play Vel", "switch"), ctl("Pressure", "switch")],
    ])}
    setup = {"name": "SETUP", "controls": by_columns([
        [ctl("Master", "fader"), ctl("Bus Drive"), ctl("Bus Tone")],
        [ctl("Rev Size"), ctl("Rev Tone")],
        [ctl("Dly Time", overlay="menu"), ctl("Dly Feedback")],
        [ctl("Note In")],
    ])}
    help_page = {"name": "HILFE", "controls": ["empty"] * 16,
                 "art": [{"image": "help.png", "x": HELP_X, "y": HELP_Y, "w": HELP_W, "h": HELP_H}]}
    return {
        "kit": "amber",
        "qlinkGroups": "columns",
        "pages": [grid_page(), pattern, sound, setup, help_page],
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
    for n in range(1, PATTERNS + 1):
        for on in (False, True):
            pattern_pad(n, on).save(os.path.join(ASSETS, pattern_pad_name(n, on)))
    for on in (False, True):
        clear_button(on).save(os.path.join(ASSETS, "clear_%s.png" % ("on" if on else "off")))
    help_page_art().save(os.path.join(ASSETS, "help.png"))
    with open(os.path.join(HERE, "skin_buttons.json"), "w") as f:
        json.dump(pattern_buttons(), f, indent=2)
        f.write("\n")
    with open(os.path.join(HERE, "ui.json"), "w") as f:
        json.dump(ui(), f, indent=2)
        f.write("\n")
    print("wrote assets/ and ui.json")


if __name__ == "__main__":
    main()
