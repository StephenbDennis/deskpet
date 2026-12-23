"""Exports the pet's art as a C++ header for the firmware.

Pictures are stored one byte per grid cell, as an index into one shared palette
of 16-bit colours. Index 0 is transparent.

Run:  python3 art/export.py     writes firmware/src/deskpet_art.h, and the web page's
                                pictures in docs/pictures
"""

from pathlib import Path

from creatures import EYES, PROPS, Grid, dangling, dizzy, eye, mirrored, note, owl, owl_back, pale, prop, somersault
from screens import DIGITS, NOTES, cookie, desk_front, hourglass, jar, room_bed, room_desk, room_living, room_play, room_workshop, sticky

ROOT = Path(__file__).parent.parent
HEADER = ROOT / "firmware" / "src" / "deskpet_art.h"
WEB = ROOT / "docs" / "pictures"


def symbol(kind, w, h):
    g = Grid(w, h)
    note(g, 0, 0, kind)
    return g


def eyes(kind):
    big = kind == "wide"   # one cell larger on every side
    g = Grid(7, 8) if big else Grid(5, max(6, len(EYES[kind])))
    eye(g, big, big, kind)
    if kind == "tired":
        pale(g)
    return g


# Whole pictures, used by the board test
PICTURES = {
    "test_content": owl("content", symbols=False),
    "test_blink": owl("content", symbols=False, eyes="closed"),
    "test_happy": owl("happy", symbols=False),
    "test_loving": owl("loving"),
    "test_grumpy": owl("grumpy"),
    "eyes_open": eyes("open"),
    "eyes_closed": eyes("closed"),
    "eyes_happy": eyes("happy"),
    "eyes_half": eyes("half"),
    "eyes_glare": eyes("glare"),
    "symbol_note": symbol("note", 4, 5),
    "symbol_puff": symbol("puff", 3, 3),
    "symbol_small_z": symbol("z", 3, 3),
    "symbol_big_z": symbol("Z", 4, 4),
    "symbol_heart": symbol("heart", 3, 3),
    "symbol_spark": symbol("spark", 3, 3),
    "symbol_glint": symbol("glint", 5, 5),
    "symbol_drop": symbol("drop", 4, 5),
    "symbol_steam": symbol("steam", 2, 3),
    "symbol_question": symbol("?", 4, 5),
    "symbol_exclaim": symbol("!", 2, 5),
}
for kind in ("wide", "heart", "sly", "dreamy", "aside", "tired"):
    PICTURES[f"eyes_{kind}"] = eyes(kind)
for kind in ("ball", "starball", "plane", "trophy", "cup", "thermometer", "thought", "smoke", "scarf", "hat", "crown"):
    PICTURES[f"prop_{kind}"] = prop(kind)
PICTURES["prop_plane_left"] = mirrored(prop("plane"))
for stage in range(4):
    PICTURES[f"hourglass_{stage}"] = hourglass(stage)
for i in range(len(NOTES)):
    PICTURES[f"note_{i}"] = sticky(i)
PICTURES.update(prop_cookie=cookie(), jar_empty=jar(False), jar_full=jar(True))
LATER = {f"prop_{kind}": prop(kind) for kind in ("breaksign", "bedsign", "cursor")}   # added after the sheets, so that the older art stays as it was


def body(mood, **how):
    return owl(mood, symbols=False, eyes="none", **how)


# Animation sheets, which the pet keeps on its SD card as /<path>.pet. Raise
# VERSION after changing one, so the pet replaces its old copy.
VERSION = 2
SHEETS = {
    "emotions/content/body": [body("content"), body("content", breath=1)],
    "emotions/happy/body": [body("happy"), body("happy", wings=True)],
    "emotions/grumpy/body": [body("grumpy"), owl_back(), owl_back(breath=1)],
    "emotions/sleepy/body": [body("sleepy"), body("sleepy", breath=1), body("sleepy", yawn=True)],
    "emotions/asleep/body": [body("asleep"), body("asleep", breath=1)],
    "emotions/excited/body": [body("excited"), body("excited", wings=False)],
    "emotions/curious/body": [owl("curious", symbols=False), owl("curious", symbols=False, eyes="closed")],   # the tilt turns the eyes too
    "emotions/startled/body": [body("startled")],
    **{f"emotions/{m}/body": [body(m), body(m, breath=1)] for m in ("playful", "mischievous", "focused", "proud", "loving", "daydreaming", "wistful", "worried", "unwell")},
    "tricks/all/body": [owl("happy", symbols=False, wave=True), owl_back(), somersault(1), somersault(2), somersault(3),
                        owl("happy", symbols=False), owl("happy", symbols=False, wings=True)],
    "tricks/held/body": [dangling(0), dangling(1), dizzy(0), dizzy(1)],
    "tricks/ears/body": [owl("content", symbols=False, eyes="none", ears=True), owl("content", symbols=False, eyes="none", ears=True, breath=1)],
    "rooms/living/room": [room_living("sun"), room_living("night"), room_living("rain")],
    "rooms/desk/room": [room_desk("sun"), room_desk("night")],
    "rooms/deskfront/room": [desk_front()],
    "rooms/playroom/room": [room_play()],
    "rooms/workshop/room": [room_workshop()],
    "rooms/bedroom/room": [room_bed("night"), room_bed("lamp"), room_bed("day")],
}




def portrait(mood):
    """The pet for the web page, with whatever fits beside or in front."""
    g = owl(mood, symbols=False)
    for kind, x, y in PROPS.get(mood, ()):
        if x >= 0 and x + prop(kind).w <= 40:
            g.paste(prop(kind), x, y)
    return g


def sheet_name(path):   # emotions/happy/body is sheet_happy
    folder, name, _ = path.split("/")
    return "sheet_" + (folder if name == "all" else name)


def rgb565(c):
    return (c[0] >> 3) << 11 | (c[1] >> 2) << 5 | c[2] >> 3


def main():
    palette, index, blocks = [0], {}, []

    def add(name, g):
        cells = []
        for y in range(g.h):
            for x in range(g.w):
                c = g.p[x, y]
                if c[3] == 0:
                    cells.append(0)
                    continue
                key = rgb565(c)
                if key not in index:
                    index[key] = len(palette)
                    palette.append(key)
                cells.append(index[key])
        rows = "\n".join("  " + ",".join(map(str, cells[i : i + g.w])) + "," for i in range(0, len(cells), g.w))
        blocks.append(f"const uint8_t {name}_cells[] = {{\n{rows}\n}};\nconst Picture {name} = {{{g.w}, {g.h}, {name}_cells}};\n")

    for name, g in PICTURES.items():
        add(name, g)
    for path, frames in SHEETS.items():
        name = sheet_name(path)
        for i, g in enumerate(frames):
            add(f"{name}_{i}", g)
        refs = ", ".join(f"{name}_{i}" for i in range(len(frames)))
        blocks.append(f'const Picture {name}_frames[] = {{{refs}}};\nconst Sheet {name} = {{"/{path}.pet", {len(frames)}, {name}_frames}};\n')
    for name, g in LATER.items():
        add(name, g)
    names = ", ".join("&" + sheet_name(path) for path in SHEETS)
    blocks.append(f"const Sheet* const all_sheets[] = {{{names}}};\n")
    if len(palette) > 200:
        raise SystemExit(f"{len(palette)} colours; keep to 200 so art from the card can add some")

    digits = []
    for ch in "0123456789":
        bits = "".join("1" if c == "#" else "0" for row in DIGITS[ch] for c in row)
        digits.append(f"0x{int(bits, 2):04X}")
    colours = ", ".join(f"0x{c:04X}" for c in palette)
    HEADER.write_text(
        "// Generated by art/export.py. Change the art there, not here.\n#pragma once\n"
        '#include "canvas.h"\n\n'
        f"constexpr uint16_t ART_VERSION = {VERSION};\n"
        f"const uint16_t deskpet_palette[{len(palette)}] = {{{colours}}};\n"
        "// Clock digits, 3 x 5 cells each, first row in the highest bits\n"
        f"const uint16_t digit_bits[10] = {{{', '.join(digits)}}};\n\n" + "\n".join(blocks)
    )
    moods = [path.split("/")[1] for path in SHEETS if path.startswith("emotions/")]
    for mood in moods:
        portrait(mood).img.save(WEB / f"{mood}.png")
    cells = sum(g.w * g.h for frames in SHEETS.values() for g in frames)
    print(f"{HEADER.name}: {len(SHEETS)} sheets ({cells / 1024:.1f} KB), {len(palette)} colours")


if __name__ == "__main__":
    main()
