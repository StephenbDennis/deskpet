"""Exports the pet's art as a C++ header for the firmware.

Pictures are stored one byte per grid cell, as an index into one shared palette
of 16-bit colours. Index 0 is transparent.

Run:  python3 art/export.py     writes firmware/src/deskpet_art.h, and the web page's
                                pictures in docs/pictures
"""

from pathlib import Path

from creatures import EYES, PROPS, Grid, dizzy, eye, mirrored, note, owl, pale, prop, somersault
from friends import BACKS, MOODS, PETS, dangling
from screens import DIGITS, HANDS, NOTES, back_soon, blocks, bunting, computer, cookie, cropped, desk_front, dream, fort, hand, hands_poster, hiding_box, hourglass, jar, made, outside, parcel, plant, room_bed, room_desk, room_living, room_play, room_workshop, sticky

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
CORNERS = {}
# Added after the sheets, so that the older art stays as it was
LATER = {f"prop_{kind}": prop(kind) for kind in ("breaksign", "bedsign", "wreath", "sunhat", "acorn", "bobble", "partyhat", "cake", "cakeout", "newspaper")}
LATER["prop_bunting"] = bunting()
LATER["prop_box"] = hiding_box()
LATER["prop_letter"] = prop("letter")
LATER["prop_backsoon"] = back_soon()
LATER.update(prop_parcel=parcel(False), prop_parcelopen=parcel(True))
LATER.update({f"hand_{kind}": hand(kind) for kind in HANDS})
LATER.update(prop_hands=hands_poster(), prop_dream=dream(), fort_back=fort(False), fort_front=fort(True))
LATER.update({f"made_{kind}": made(kind) for kind in ("drawing", "tower", "crane")})
for room, w, h in (("living", 30, 20), ("desk", 46, 21), ("bed", 46, 19)):   # what the windows show; see outside()
    LATER.update({f"{room}_{season}": outside(w, h, season) for season in ("spring", "autumn", "winter")})
    LATER[f"{room}_winternight"] = outside(w, h, "winter", night=True)


for name, thing in (("plant", plant()), ("blocks", blocks()), ("computer", computer())):   # to hide behind; the rooms have them too
    LATER[f"front_{name}"], *corner = cropped(thing)
    CORNERS[f"front_{name}"] = corner


def poses(kind):
    """Every drawing of one animal. All of them have the same poses in the same order."""
    pet, back = PETS[kind], BACKS[kind]

    def body(mood, **how):
        return pet(mood, symbols=False, eyes="none", **how)

    return {
        "emotions/content/body": [body("content"), body("content", breath=1)],
        "emotions/happy/body": [body("happy"), body("happy", wings=True)],
        "emotions/grumpy/body": [body("grumpy"), back(), back(breath=1)],
        "emotions/sleepy/body": [body("sleepy"), body("sleepy", breath=1), body("sleepy", yawn=True)],
        "emotions/asleep/body": [body("asleep"), body("asleep", breath=1)],
        "emotions/excited/body": [body("excited"), body("excited", wings=False)],
        "emotions/curious/body": [pet("curious", symbols=False), pet("curious", symbols=False, eyes="closed")],   # the tilt turns the eyes too
        "emotions/startled/body": [body("startled")],
        **{f"emotions/{m}/body": [body(m), body(m, breath=1)] for m in ("playful", "mischievous", "focused", "proud", "loving", "daydreaming", "wistful", "worried", "unwell")},
        "tricks/all/body": [pet("happy", symbols=False, wave=True), back(), somersault(1, pet), somersault(2, pet), somersault(3, pet),
                            pet("happy", symbols=False), pet("happy", symbols=False, wings=True)],
        "tricks/held/body": [dangling(kind, 0), dangling(kind, 1), dizzy(0, pet), dizzy(1, pet)],
        "tricks/ears/body": [pet("content", symbols=False, eyes="none", ears=True), pet("content", symbols=False, eyes="none", ears=True, breath=1)],
    }


# Animation sheets, which the pet keeps on its SD card as /<path>.pet. Raise
# VERSION after changing one, so the pet replaces its old copy.
VERSION = 2
ANIMALS = {kind: poses(kind) for kind in PETS}   # the owl's are at the top of the card, the others in folders of their own
ROOMS = {
    "rooms/living/room": [room_living("sun"), room_living("night"), room_living("rain")],
    "rooms/desk/room": [room_desk("sun"), room_desk("night")],
    "rooms/deskfront/room": [desk_front()],
    "rooms/playroom/room": [room_play()],
    "rooms/workshop/room": [room_workshop()],
    "rooms/bedroom/room": [room_bed("night"), room_bed("lamp"), room_bed("day")],
}



# What the pet does in its small window on the computer: its tricks, being held, and the
# things it plays with. docs/tricks.js uses these names.
WEB_POSES = {"tricks/all/body": ("wave", "back", "turned1", "turned2", "turned3", None, "arms"), "tricks/held/body": ("hang1", "hang2", "dizzy1", "dizzy2")}
WEB_THINGS = {"cookie": cookie(), "parcel": parcel(False), **{kind: prop(kind) for kind in ("ball", "plane", "cup", "thought", "smoke")},
              **{name: PICTURES[f"symbol_{name}"] for name in ("note", "puff", "small_z", "big_z", "heart", "spark", "steam")}}


def portrait(kind, mood):
    """The pet for the web page, with whatever fits beside or in front."""
    g = PETS[kind](mood, symbols=False)
    for kind, x, y in PROPS.get(mood, ()):
        if x >= 0 and x + prop(kind).w <= 40:
            g.paste(prop(kind), x, y)
    return g


def sheet_name(path, kind="owl"):   # emotions/happy/body is sheet_happy, or fox_happy
    folder, name, _ = path.split("/")
    return ("sheet_" if kind == "owl" else kind + "_") + (folder if name == "all" else name)


def rgb565(c):
    return (c[0] >> 3) << 11 | (c[1] >> 2) << 5 | c[2] >> 3


def main():
    palette, index, parts = [0], {}, []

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
        parts.append(f"const uint8_t {name}_cells[] = {{\n{rows}\n}};\nconst Picture {name} = {{{g.w}, {g.h}, {name}_cells}};\n")

    for name, g in PICTURES.items():
        add(name, g)

    def add_sheet(name, path, frames):
        for i, g in enumerate(frames):
            add(f"{name}_{i}", g)
        refs = ", ".join(f"{name}_{i}" for i in range(len(frames)))
        parts.append(f'const Picture {name}_frames[] = {{{refs}}};\nconst Sheet {name} = {{"/{path}.pet", {len(frames)}, {name}_frames}};\n')

    for path, frames in {**ANIMALS["owl"], **ROOMS}.items():
        add_sheet(sheet_name(path), path, frames)
    for name, g in LATER.items():
        add(name, g)
    for name, (x, y) in CORNERS.items():
        parts.append(f"constexpr int {name}_x = {x}, {name}_y = {y};\n")
    for kind in list(ANIMALS)[1:]:
        for path, frames in ANIMALS[kind].items():
            add_sheet(sheet_name(path, kind), f"{kind}/{path}", frames)
    names = ", ".join("&" + sheet_name(path) for path in ROOMS)
    parts.append(f"const Sheet* const room_sheets[] = {{{names}}};\n")
    order = [f"emotions/{mood}/body" for mood in MOODS] + ["tricks/all/body", "tricks/held/body", "tricks/ears/body"]   # as in mood.h
    rows = "\n".join("  {" + ", ".join("&" + sheet_name(path, kind) for path in order) + "}," for kind in ANIMALS)
    parts.append(f"// One row for each animal: its {len(MOODS)} emotions, tricks, being held, and covered ears\n"
                 f"constexpr int POSES = {len(order)};\nconst Sheet* const animal_sheets[{len(ANIMALS)}][POSES] = {{\n{rows}\n}};\n")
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
        f"const uint16_t digit_bits[10] = {{{', '.join(digits)}}};\n\n" + "\n".join(parts)
    )
    for kind in ANIMALS:
        (WEB / kind).mkdir(parents=True, exist_ok=True)
        for mood in MOODS:
            portrait(kind, mood).img.save(WEB / kind / f"{mood}.png")
        for path, names in WEB_POSES.items():
            for name, g in zip(names, ANIMALS[kind][path], strict=True):
                if name:   # standing upright is its happy portrait
                    g.img.save(WEB / kind / f"{name}.png")
    (WEB / "things").mkdir(exist_ok=True)
    for name, g in WEB_THINGS.items():
        g.img.save(WEB / "things" / f"{name}.png")
    sheets = [frames for kind in ANIMALS for frames in ANIMALS[kind].values()] + list(ROOMS.values())
    cells = sum(g.w * g.h for frames in sheets for g in frames)
    print(f"{HEADER.name}: {len(sheets)} sheets ({cells / 1024:.1f} KB), {len(palette)} colours")


if __name__ == "__main__":
    main()
