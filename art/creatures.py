"""Generates the deskpet's pixel art: a small round owl, and what the pets share. The fox and
the dragon are in friends.py.

Sprig the tree is an earlier design that is not used; its drawing code is kept here.

Everything is drawn on a small grid and scaled up without smoothing. One grid
cell becomes a 4 x 4 block on the pet's 240 x 320 screen.

Run:  python3 art/creatures.py            writes PNG sheets to art/out/
"""

import random
from pathlib import Path

from PIL import Image

OUT = Path(__file__).parent / "out"
CLEAR = (0, 0, 0, 0)


def rgb(h):
    return (int(h[0:2], 16), int(h[2:4], 16), int(h[4:6], 16), 255)


INK = rgb("3a261c")
WHITE = rgb("ffffff")
EYE = rgb("2a1a14")
BLUSH = rgb("f4998c")

# Owl
FEATHER, FEATHER_LT, FEATHER_DK = rgb("9a6240"), rgb("b87c52"), rgb("6d432c")
CREAM, CREAM_DK = rgb("f8e6c4"), rgb("e8cb9c")
BEAK, BEAK_DK = rgb("f0a63c"), rgb("c97f24")

# Sprig
LEAF, LEAF_LT, LEAF_DK, LEAF_INK = rgb("62b35c"), rgb("9ad877"), rgb("3f8a50"), rgb("23513a")
SEED, SEED_LT, SEED_DK = rgb("e9cf9a"), rgb("f8e6c0"), rgb("cfa970")
BARK, BARK_LT, BARK_DK = rgb("84553a"), rgb("a8734e"), rgb("5c3827")
PINK, PINK_LT, PINK_DK, PINK_INK = rgb("f49ac0"), rgb("fcc9dc"), rgb("dc6a9f"), rgb("8a3560")
PETAL, POLLEN = rgb("ffe6ef"), rgb("f6b93f")
SOIL, SOIL_DK = rgb("8d6546"), rgb("6b4a33")


class Grid:
    """A small transparent canvas addressed in grid cells."""

    def __init__(self, w, h, fill=CLEAR):
        self.w, self.h = w, h
        self.img = Image.new("RGBA", (w, h), fill)
        self.p = self.img.load()

    def px(self, x, y, c):
        if 0 <= x < self.w and 0 <= y < self.h:
            self.p[x, y] = c

    def get(self, x, y):
        return self.p[x, y] if 0 <= x < self.w and 0 <= y < self.h else CLEAR

    def rect(self, x, y, w, h, c):
        for j in range(y, y + h):
            for i in range(x, x + w):
                self.px(i, j, c)

    def ellipse(self, cx, cy, rx, ry, c, only=None):
        for y in range(int(cy - ry) - 1, int(cy + ry) + 2):
            for x in range(int(cx - rx) - 1, int(cx + rx) + 2):
                if ((x - cx) / rx) ** 2 + ((y - cy) / ry) ** 2 <= 1:
                    if only is None or self.get(x, y) in only:
                        self.px(x, y, c)

    def rows(self, x, y, lines, key):
        """Stamp a sprite written as text; a space or '.' leaves the cell alone."""
        for j, line in enumerate(lines):
            for i, ch in enumerate(line):
                if ch in key:
                    self.px(x + i, y + j, key[ch])

    def outline(self, c):
        edge = [
            (x, y)
            for y in range(self.h)
            for x in range(self.w)
            if self.p[x, y][3] == 0
            and any(self.get(x + a, y + b)[3] for a, b in ((1, 0), (-1, 0), (0, 1), (0, -1)))
        ]
        for x, y in edge:
            self.p[x, y] = c

    def paste(self, other, x, y):
        self.img.alpha_composite(other.img, (x, y)) if x >= 0 and y >= 0 else self._paste_clip(other, x, y)
        self.p = self.img.load()

    def _paste_clip(self, other, x, y):
        for j in range(other.h):
            for i in range(other.w):
                if other.p[i, j][3]:
                    self.px(x + i, y + j, other.p[i, j])

    def scaled(self, k):
        return self.img.resize((self.w * k, self.h * k), Image.NEAREST)


# ---------------------------------------------------------------- shared faces

EYES = {
    "open": ["_###_", "#oo##", "#oo##", "#####", "###o#", "_###_"],
    "wide": ["__###__", "_#####_", "#ooo###", "#ooo###", "#oo####", "#####o#", "_#####_", "__###__"],
    "happy": ["_____", "_###_", "#___#", "#___#"],
    "closed": ["_____", "_____", "#___#", "#___#", "_###_"],
    "half": ["_____", "_____", "#####", "#oo##", "#####", "_###_"],
    "glare": ["_____", "_____", "#####", "##o##", "#####", "_###_"],
    "heart": ["hh_hh", "hhhhh", "hhhhh", "_hhh_", "__h__"],
    "sly": ["_____", "_____", "#####", "###oo", "_###_"],
    "dreamy": ["_____", "#####", "#oo##", "#oo##", "#####", "_###_"],
    "aside": ["_____", "#####", "oo###", "oo###", "#####", "_###_"],
    "dizzy": ["_###_", "#___#", "#_#_#", "#_##_", "#____", "_###_"],
    "dizzier": ["_###_", "____#", "_##_#", "#_#_#", "#___#", "_###_"],   # half a turn on
    "tired": ["_____", "_____", "#####", "##o##", "_###_", "_____", "_ddd_"],
}


def eye(g, x, y, kind):
    """Draw one eye in a box 5 cells wide with its top left at x, y."""
    if kind == "wide":
        x, y = x - 1, y - 1
    g.rows(x, y, EYES[kind], {"#": EYE, "o": WHITE, "h": rgb("e2506f"), "d": CREAM_DK})


def note(g, x, y, kind):
    """Small floating symbols that show a feeling."""
    red, blue, gold = rgb("e2506f"), rgb("5a8fd6"), rgb("f0a63c")
    art = {
        "heart": (["h_h", "hhh", "_h_"], {"h": red}),
        "z": (["zzz", "_z_", "zzz"], {"z": blue}),
        "Z": (["zzzz", "__z_", "_z__", "zzzz"], {"z": blue}),
        "!": (["!!", "!!", "!!", "__", "!!"], {"!": red}),
        "?": (["_??_", "?__?", "__?_", "____", "__?_"], {"?": blue}),
        "note": (["_nnn", "_n_n", "_n_n", "nn__", "nn__"], {"n": rgb("7a5cc0")}),
        "spark": (["_s_", "sss", "_s_"], {"s": gold}),
        "puff": (["p_p", "_p_", "p_p"], {"p": red}),
        "drop": (["___b", "__bb", "_bbb", "bwbb", "_bb_"], {"b": blue, "w": rgb("cfe4fb")}),
        "steam": (["_s", "s_", "_s"], {"s": rgb("fff8ea")}),
        "glint": (["__g__", "__g__", "ggggg", "__g__", "__g__"], {"g": rgb("7a5cc0")}),
    }[kind]
    g.rows(x, y, *art)


def prop(kind):
    """Something the pet holds or stands beside. Drawn on its own, so it can move."""
    gold, gold_lt, gold_dk = rgb("f2b84a"), rgb("fbe08e"), rgb("c97f24")
    red, red_lt, white = rgb("e2506f"), rgb("f7a3b4"), rgb("fff8ea")
    if kind == "ball":
        g = Grid(12, 12)
        g.ellipse(5.5, 5.5, 4.4, 4.4, red)
        g.rect(2, 5, 8, 2, white)
        g.ellipse(4, 3, 1.2, 1.2, red_lt)
    elif kind == "trophy":
        g = Grid(16, 14)
        g.rows(1, 1, ["__gggggggggg__", "ggGlggggggdGgg", "g_GlggggggdG_g", "g_GlggggggdG_g", "gggGlggggdGggg", "___Gggggdd____", "_____gddg_____",
                      "______dd______", "______gd______", "____gggggd____", "___bbbbbbbb___", "___bbbbbbbb___"],
               {"g": gold, "G": gold, "l": gold_lt, "d": gold_dk, "b": rgb("7a4a2e")})
    elif kind == "cup":
        g = Grid(14, 9)
        g.rows(1, 1, ["wttttttw___", "wwwwwwwwww_", "wbbbbbbw_w_", "wwwwwwwwww_", "_wwwwww____", "__wwww_____"],
               {"w": white, "t": rgb("b87648"), "b": rgb("5a8fd6")})
    elif kind == "thermometer":
        g = Grid(15, 9)
        g.rows(1, 1, ["ww___________", "wwww_________", "__wwww_______", "____wwww_rr__", "______wwrrrr_", "_________rrr_"], {"w": white, "r": red})
    elif kind == "thought":
        g = Grid(23, 19)
        for x, y, rx, ry in ((10, 7, 6.6, 5.4), (4.5, 8, 3.4, 3.4), (15.5, 8, 4.0, 3.8), (10, 9.5, 6.5, 3.4)):
            g.ellipse(x, y, rx, ry, white)
        g.rect(15, 15, 3, 2, white)
        cookie = ["_cccc_", "ccdccc", "cccccd", "cdcccc", "ccccdc", "_cccc_"]
        g.rows(7, 4, cookie, {"c": rgb("d99a53"), "d": rgb("5c3827")})
    elif kind == "starball":
        g = Grid(12, 12)
        g.ellipse(5.5, 5.5, 4.4, 4.4, rgb("5a8fd6"))
        g.rows(3, 3, ["__s__", "sssss", "_sss_", "ss_ss"], {"s": gold_lt})
        g.px(3, 2, rgb("cfe4fb"))
    elif kind == "plane":
        g = Grid(14, 10)
        g.rows(1, 1, ["ww__________", "_wwww_______", "_lwwwwww____", "__lwwwwwwww_", "__ddddddddww", "___ldddd____", "___ll_______", "____l_______"], {"w": white, "l": rgb("b9c6d6"), "d": rgb("d8dfe8")})
    elif kind == "smoke":
        g = Grid(36, 30)
        for x, y, r in ((10, 18, 7), (18, 12, 8.5), (26, 18, 7), (18, 21, 7), (7, 12, 4), (29, 11, 4)):
            g.ellipse(x, y, r, r, rgb("e9e4f2"))
        for x, y, r in ((12, 16, 3), (22, 11, 3.6), (25, 20, 2.6)):
            g.ellipse(x, y, r, r, white)
        g.outline(rgb("9b8fb5"))
        return g
    elif kind == "scarf":
        g = Grid(26, 15)
        g.rows(1, 1, ["_rrrrrrrrrrrrrrrrrrrrrr_", "rrrwrrrrwrrrrwrrrrwrrrrr", "_rrwrrrrwrrrrwrrrrwrrrr_", "__rrrrrrrrrrrrrrrrrrrr__", "_________________rrrr___", "_________________wwww___",
                      "_________________rrrr___", "_________________rrrr___", "_________________wwww___", "_________________rrrr___", "_________________r_r____"], {"r": red, "w": white})
    elif kind == "hat":
        g = Grid(20, 12)
        g.rows(1, 1, ["____kkkkkkkkkk____", "____klkkkkkkkk____", "____klkkkkkkkk____", "____klkkkkkkkk____", "____klkkkkkkkk____", "____rrrrrrrrrr____", "____rrrrrrrrrr____", "_kkkkkkkkkkkkkkkk_", "kkkkkkkkkkkkkkkkkk"],
               {"k": rgb("35304a"), "l": rgb("6a6288"), "r": red})
    elif kind == "crown":
        g = Grid(16, 10)
        g.rows(1, 1, ["r_____bb_____r", "g_____gg_____g", "gg___gggg___gg", "ggg_gggggg_ggg", "gGggggggggggdg", "gGggrgggbgggdg", "gggggggggggggg"], {"g": gold, "G": gold_lt, "d": gold_dk, "r": red, "b": rgb("5a8fd6")})
    elif kind == "wreath":   # spring
        g = Grid(22, 8)
        g.rows(1, 1, ["___p____w____y____p_", "__pyp__wyw__ywy__pyp", "l_lplllllwlllylllpl_", "_lllgllgllllgllgllll", "__llllllllllllllll__"],
               {"p": rgb("f49ac0"), "w": white, "y": gold, "l": rgb("62b35c"), "g": rgb("3f8a50")})
    elif kind == "sunhat":   # summer
        g = Grid(28, 11)
        g.rows(1, 1, ["_________ssssssss_________", "________sSssssssss________", "_______sSsssssssdss_______", "_______ssssssssssds_______", "_______bbbbbbbbbbbb_______", "_______bbbbbbbbbbbb_______",
                      "__ssssssssssssssssssssss__", "ssSssdssSssdssSssdssSssdss", "__dddddddddddddddddddddd__"], {"s": rgb("f0d08a"), "S": rgb("fbe8b8"), "d": rgb("cfa65a"), "b": rgb("5a8fd6")})
    elif kind == "acorn":   # autumn
        g = Grid(22, 12)
        g.rows(1, 1, ["_________kk_________", "________kk__________", "______aaaaaaaa______", "____aadaadaadaaa____", "___aadaadaadaadaa___", "__aadaadaadaadaada__", "_aadaadaadaadaadaaa_", "aadaadaadaadaadaadaa", "adaadaadaadaadaadaad", "_dddddddddddddddddd_"],
               {"k": rgb("7a4a2e"), "a": rgb("d99a3c"), "d": rgb("a86a24")})
    elif kind == "bobble":   # winter
        g = Grid(22, 15)
        g.rows(1, 1, ["_______wwwwww_______", "______wwwwwwww______", "______wwwwwwww______", "_______wwwwww_______", "_____rrrrrrrrrr_____", "___rrrrrrrrrrrrrr___", "__rrwrrwrrwrrwrrwr__", "__rwrwwrwwrwwrwwrr__", "_rrrrrrrrrrrrrrrrrr_", "_rrrrrrrrrrrrrrrrrr_", "wwwwwwwwwwwwwwwwwwww", "wgwwgwwgwwgwwgwwgwwg", "wwwwwwwwwwwwwwwwwwww"],
               {"r": red, "w": white, "g": rgb("d8dfe8")})
    elif kind == "partyhat":
        g = Grid(16, 17)
        g.rows(1, 1, ["_____yyyy_____", "____yyyyyy____", "_____yyyy_____", "______bb______", "______bb______", "_____bbww_____", "_____bwwb_____", "____bwwbbb____", "____wwbbbw____", "___wwbbbww____", "___wbbbwwbb___", "___bbbwwbbb___", "__bbbwwbbbww__", "__bbwwbbbwwb__", "_yyyyyyyyyyyy_"],
               {"b": rgb("5a8fd6"), "w": white, "y": gold})
    elif kind in ("cake", "cakeout"):   # with its candle lit, or not
        g = Grid(18, 20)
        g.rows(1, 1, ["________________", "________________", "________________", "_______bb_______", "_______ww_______", "_______bb_______", "_______ww_______", "__iiiiiiiiiiii__", "_iiiiiiiiiiiiii_", "_iriiiriiiriiir_", "_ippippppippppi_", "_pppppppppppppp_", "_wwwwwwwwwwwwww_", "_pppppppppppppp_", "_pppppppppppppp_", "ssssssssssssssss", "_ssssssssssssss_"],
               {"b": rgb("5a8fd6"), "w": white, "i": rgb("fcc9dc"), "p": rgb("d99a53"), "r": red, "s": rgb("d8ecf5")})
        g.outline(INK)
        if kind == "cake":
            g.rows(7, 0, ["_o__", "_oo_", "oyyo", "_yy_"], {"o": rgb("f0a63c"), "y": gold_lt})
        return g
    elif kind == "letter":   # with a doodle in it
        g = Grid(18, 13)
        g.rows(1, 1, ["wdwwwwwwwwwwwwdw", "wwdwwwwwwwwwwdww", "wwwdwwwwwwwwdwww", "wwwwdwwwwwwdwwww", "wwwwwdhhwhhwwwww", "wwwwwhhhhhhhwwww", "wwwwdwhhhhhwdwww", "wwwdwwwhhhwwwdww", "wwdwwwwwhwwwwwdw", "wdwwwwwwwwwwwwwd", "wwwwwwwwwwwwwwww"],
               {"w": white, "d": rgb("d8c7ab"), "h": red})
    elif kind == "newspaper":   # folded, waiting on the floor
        g = Grid(17, 12)
        g.rows(1, 1, ["wwwwwwwwwwwwww_", "wkkkkkkkkkkkwd_", "wwwwwwwwwwwwwd_", "wllllwbbbbbwwdd", "wwwwwwbbbbbwwdd", "wllllwbbbbbwwdd", "wwwwwwbbbbbwwdd", "wllllwwwwwwwwdd", "wwwwwwwwwwwwwdd", "ddddddddddddddd"],
               {"w": white, "k": rgb("5c3827"), "l": rgb("b9aa95"), "b": rgb("a9dcf5"), "d": rgb("d8c7ab")})
    elif kind in ("breaksign", "bedsign"):   # on a stick, held up in front
        night = kind == "bedsign"
        g = Grid(24, 21)
        g.rect(11, 14, 2, 6, rgb("7a4a2e"))
        g.rect(1, 1, 22, 13, rgb("7a4a2e"))
        g.rect(2, 2, 20, 11, rgb("35304a") if night else white)
        if night:   # a moon and two stars
            g.rows(5, 3, ["__mmm__", "_mm____", "mm_____", "mm_____", "mm_____", "_mm___m", "__mmmm_"], {"m": gold_lt})
            g.rows(15, 4, ["_s_", "sss", "_s_"], {"s": gold_lt})
            g.px(13, 9, gold_lt)
        else:       # a steaming cup
            g.rows(7, 3, ["__s_s_____", "___s_s____", "__________", "bbbbbbbb__", "bbbbbbbbb_", "bbbbbbbb_b", "bbbbbbbbb_", "_bbbbbb___"], {"b": rgb("5a8fd6"), "s": rgb("b9c6d6")})
    elif kind == "cursor":   # the arrow of a computer mouse
        g = Grid(10, 14)
        g.rows(1, 1, ["w_______", "ww______", "www_____", "wwww____", "wwwww___", "wwwwww__", "wwwwwww_", "wwwww___", "ww_ww___", "w___ww__", "____ww__", "_____w__"], {"w": rgb("ffffff")})
    g.outline(INK)
    return g


def pale(g):
    """Turns the pet's colours sickly, with greenish cheeks."""
    sick = {FEATHER: "a48a78", FEATHER_LT: "bda793", FEATHER_DK: "7f6a5c", CREAM: "eee8d2", CREAM_DK: "d8d2b4", BLUSH: "b9cc9a"}
    for y in range(g.h):
        for x in range(g.w):
            if g.p[x, y] in sick:
                g.p[x, y] = rgb(sick[g.p[x, y]])


# What goes with each feeling: props, then symbols, placed from the pet's top left corner
PROPS = {
    "playful": [("ball", 33, 28)],
    "proud": [("trophy", 12, 21)],
    "wistful": [("cup", 14, 27)],
    "unwell": [("thermometer", 21, 19)],
    "daydreaming": [("thought", -14, -14)],
}

# Where outfits go on a 40 x 40 the pet whose head is at its normal height
OUTFITS = {"scarf": (7, 21), "hat": (10, -6), "crown": (12, -4),
           "wreath": (9, 0), "sunhat": (6, -5), "acorn": (9, -6), "bobble": (9, -9), "partyhat": (12, -12)}


def dangling(kick):
    """The pet held up by a finger, kicking one foot and then the other."""
    g = Grid(40, 44)
    for x, drop in ((14, 1 + 2 * kick), (23, 3 - 2 * kick)):
        g.rect(x + 1, 35, 1, 3 + drop, BEAK_DK)
        g.rows(x, 37 + drop, ["bbb", "b_b"], {"b": BEAK})
    g.outline(INK)
    g.paste(owl("happy", symbols=False, wings=True, feet=False), 0, 0)
    return g


def dizzy(turn, pet=None):
    g = Grid(40, 44)
    g.paste((pet or owl)("content", symbols=False, eyes="dizzier" if turn else "dizzy"), 0, 0)
    return g


def mirrored(picture):
    g = Grid(picture.w, picture.h)
    g.img = picture.img.transpose(Image.FLIP_LEFT_RIGHT)
    g.p = g.img.load()
    return g


def somersault(quarter, pet=None):
    """The pet upside down or on one side."""
    g = Grid(40, 40)
    g.img = (pet or owl)("happy", symbols=False).img.rotate(-90 * quarter)
    g.p = g.img.load()
    return g


# ---------------------------------------------------------------- what every pet shares

# How far the head moves with each feeling, down or up
HEAD = {"startled": -2, "excited": -1, "sleepy": 1, "asleep": 2, "grumpy": 1, "mischievous": 1, "proud": -1, "wistful": 1, "unwell": 2}


def look(h, mood, eyes=None):
    """Eyes and brows. Every pet has them in the same place, so the firmware can move them."""
    kind = {
        "happy": "happy", "proud": "happy", "sleepy": "half", "asleep": "closed", "grumpy": "glare",
        "startled": "wide", "excited": "wide", "loving": "heart", "mischievous": "sly", "daydreaming": "dreamy",
        "wistful": "aside", "unwell": "tired",
    }.get(mood, "open")
    kind = eyes or kind
    if kind != "none":
        eye(h, 11, 12, kind)
        eye(h, 24, 12, kind)
    if mood == "grumpy":
        h.rows(10, 11, ["##_____", "_####__", "___###_"], {"#": INK})
        h.rows(23, 11, ["_____##", "__####_", "_###___"], {"#": INK})
    if mood == "playful":   # one brow up
        h.rows(24, 8, ["_###_", "#___#"], {"#": INK})
        h.rows(11, 11, ["#####"], {"#": INK})
    if mood == "mischievous":
        h.rows(10, 11, ["##____", "__###_", "_____#"], {"#": INK})
        h.rows(24, 11, ["____##", "_###__", "#_____"], {"#": INK})
        h.rows(22, 17, ["_____#", "____#_", "####__"], {"#": INK})   # a smirk
    if mood == "wistful":
        h.rows(11, 11, ["__###", "##___"], {"#": INK})
        h.rows(24, 11, ["###__", "___##"], {"#": INK})
    if mood == "worried":
        h.rows(10, 9, ["____##", "__##__", "##____"], {"#": INK})
        h.rows(24, 9, ["##____", "__##__", "____##"], {"#": INK})


def cheeks(h, mood):
    if mood != "grumpy":
        h.rows(8, 18, ["bbb", "_bb"], {"b": BLUSH})
        h.rows(29, 18, ["bbb", "bb_"], {"b": BLUSH})


def glasses(h, mood):
    if mood == "focused":
        frame = rgb("35507a")
        lens = ["_#######_"] + ["#_______#"] * 7 + ["_#######_"]
        for x in (9, 22):
            h.rows(x, 10, lens, {"#": frame})
        h.rect(18, 13, 4, 1, frame)


def tilted(h):
    tilt = Grid(40, 40)
    for y in range(40):
        for x in range(40):
            src = h.get(x + round((y - 15) / 6), y - round((x - 19.5) / 6))
            if src[3]:
                tilt.px(x, y, src)
    return tilt


def shade_chin(g, h, head, c):
    """A thin shadow under the chin separates head from body."""
    for x in range(40):
        for y in range(38, 0, -1):
            if h.p[x, y][3]:
                if g.get(x, y + head + 1)[3]:
                    g.px(x, y + head + 1, c)
                break


def add_symbols(g, mood):
    extra = {
        "asleep": (("z", 3, 6), ("Z", 0, 0)), "loving": (("heart", 1, 4), ("heart", 36, 14)),
        "startled": (("!", 1, 4),), "curious": (("?", 1, 3),), "happy": (("note", 1, 5),),
        "excited": (("spark", 2, 6), ("spark", 36, 18)), "grumpy": (("puff", 2, 5),),
        "mischievous": (("glint", 0, 4),), "worried": (("drop", 34, 9),), "proud": (("spark", 2, 7), ("spark", 36, 14)),
    }.get(mood, ())
    for k, x, y in extra:
        note(g, x, y, k)


# ------------------------------------------------------------------------ owl


def owl(mood="content", symbols=True, eyes=None, breath=0, wings=None, yawn=False, wave=False, feet=True, ears=False):
    """The pet, on a 40 x 40 grid. The centre line falls between columns 19 and 20.

    eyes    overrides the eye shape for the mood, for example "closed"; "none" leaves
            them out, so the firmware can draw them on top
    breath  cells the head sinks by
    wings   True or False raises or lowers the wings whatever the mood
    yawn    opens the beak
    wave    raises only the right wing
    feet    False leaves them out
    ears    True covers them with the wings, against the noise
    """
    head = HEAD.get(mood, 0) + breath
    wings_up = mood in ("excited", "startled") if wings is None else wings
    lean = 1 if mood == "curious" else 0
    c = 19.5

    g = Grid(40, 40)
    # wings behind the body when raised
    if wings_up or wave:
        for s in (1,) if wave else (-1, 1):
            g.ellipse(c + s * 12, 21 + head, 3.4, 5.2, FEATHER_DK)
            g.ellipse(c + s * 12, 20 + head, 2.0, 3.6, FEATHER)
    # body
    g.ellipse(c, 27, 10.2, 9.6, FEATHER)
    g.ellipse(c, 29, 7.0, 7.2, CREAM_DK)
    g.ellipse(c, 28.4, 6.6, 6.8, CREAM)
    for x, y in ((15, 27), (19, 27), (23, 27), (17, 30), (21, 30)):
        g.rows(x - 1, y, ["f_f", "_f_"], {"f": FEATHER_LT})
    if not wings_up and not ears:
        for s in (-1,) if wave else (-1, 1):
            g.ellipse(c + s * 9.6, 27, 2.6, 6.8, FEATHER_DK)
            g.ellipse(c + s * 9.9, 25.5, 1.6, 4.6, FEATHER)

    if mood in ("proud", "wistful"):   # wing tips either side of what the pet holds
        spread, low = {"proud": (8.2, 28.5), "wistful": (7.4, 30.0)}[mood]
        for s in (-1, 1):
            g.ellipse(c + s * spread, low, 3.4, 2.6, FEATHER_DK)
            g.ellipse(c + s * (spread + 0.8), low - 0.5, 2.0, 1.3, FEATHER)

    # head on its own layer so it can move against the body
    h = Grid(40, 40)
    h.ellipse(c, 14, 12.4, 9.4, FEATHER)
    for s in (-1, 1):
        for i, width in enumerate((1, 2, 3, 4, 4)):
            for k in range(width):
                h.px(int(c + s * (11.5 - k)), 3 + i, FEATHER if k else FEATHER_DK)
    h.ellipse(c, 8.6, 6.0, 3.0, FEATHER_LT)
    for s in (-1, 1):
        h.ellipse(c + s * 5.4, 15.2, 5.6, 6.0, CREAM_DK)
        h.ellipse(c + s * 5.4, 14.8, 5.6, 5.8, CREAM)
    h.rows(18, 8, ["ffff", "ffff", "_ff_", "_ff_"], {"f": FEATHER_LT})

    look(h, mood, eyes)
    cheeks(h, mood)
    h.rows(18, 16, ["bbbb", "bddb", "_dd_"], {"b": BEAK, "d": BEAK_DK})
    if yawn or mood in ("excited", "startled"):
        h.rows(18, 18, ["_dd_", "_rr_"], {"d": BEAK_DK, "r": rgb("b0443c")})
    glasses(h, mood)

    if mood == "unwell":
        pale(g)
        pale(h)

    g2 = Grid(40, 40)
    g2.paste(g, 0, 0)
    if lean:
        h = tilted(h)
    shade_chin(g2, h, head, FEATHER_DK)
    g2.paste(h, 0, head) if head >= 0 else g2._paste_clip(h, 0, head)
    if ears:   # wings reaching up over the ears, in front of the head
        w = Grid(40, 40)
        for s in (-1, 1):
            for k in range(9):   # from the shoulder up to the ear
                w.ellipse(c + s * (13.2 - k * 0.32), 22.5 - k * 1.7 + head, 2.7 + k * 0.12, 2.6, FEATHER_DK)
            for k in range(8):
                w.ellipse(c + s * (13.0 - k * 0.32), 21 - k * 1.6 + head, 1.3 + k * 0.1, 1.8, FEATHER_LT)
        w.outline(INK)
        g2.paste(w, 0, 0)
        g2.rows(12, 12 + head, ["#____", "_##__", "___##", "_##__", "#____"], {"#": EYE})
        g2.rows(23, 12 + head, ["____#", "__##_", "##___", "__##_", "____#"], {"#": EYE})
    if feet:
        g2.rows(14, 36, ["bbb", "b_b"], {"b": BEAK})
        g2.rows(23, 36, ["bbb", "b_b"], {"b": BEAK})
    g2.outline(INK)
    # The pet's one ornament: a blossom from Sprig
    fx, fy = (30, 6 + head) if not lean else (31, 9)
    if ears:
        fx, fy = 27, 3 + head   # pushed aside by a wing
    g2.rows(fx - 1, fy - 1, ["_pp_", "pyyp", "pyyp", "_pp_"], {"p": PINK, "y": POLLEN})

    if symbols:
        add_symbols(g2, mood)
    return g2


def owl_back(breath=0):
    """The pet facing away, for sulking. The blossom is on the other side from here."""
    g = Grid(40, 40)
    c, head = 19.5, 1 + breath
    g.ellipse(c, 27, 10.2, 9.6, FEATHER)
    for s in (-1, 1):   # folded wings meeting over the back
        g.ellipse(c + s * 6.4, 27.5, 5.6, 7.6, FEATHER_DK)
        g.ellipse(c + s * 6.8, 26.4, 4.6, 6.0, FEATHER)
    for x, y in ((11, 26), (15, 29), (22, 29), (26, 26)):
        g.rows(x, y, ["f_f", "_f_"], {"f": FEATHER_DK})
    g.rows(16, 34, ["tttttttt", "tdttttdt", "_tdttdt_"], {"t": FEATHER_LT, "d": FEATHER_DK})
    h = Grid(40, 40)
    h.ellipse(c, 14, 12.4, 9.4, FEATHER)
    for s in (-1, 1):
        for i, width in enumerate((1, 2, 3, 4, 4)):
            for k in range(width):
                h.px(int(c + s * (11.5 - k)), 3 + i, FEATHER if k else FEATHER_DK)
    h.ellipse(c, 9.4, 7.0, 3.4, FEATHER_LT)
    for x, y in ((13, 15), (18, 17), (23, 15), (18, 13)):
        h.rows(x, y, ["f_f", "_f_"], {"f": FEATHER_DK})
    shade_chin(g, h, head, FEATHER_DK)
    g.paste(h, 0, head)
    g.outline(INK)
    g.rows(8, 5 + head, ["_pp_", "pyyp", "pyyp", "_pp_"], {"p": PINK, "y": POLLEN})
    return g


# ---------------------------------------------------------------------- sprig


def face(g, cx, cy, mood="content", gap=5, blush=BLUSH):
    """Sprig's face; cx is the left cell of the two centre columns."""
    kind = {"happy": "happy", "asleep": "closed", "sleepy": "half", "loving": "heart",
            "startled": "wide", "grumpy": "glare"}.get(mood, "open")
    left, right = cx - gap - 2, cx + gap - 1
    eye(g, left, cy, kind)
    eye(g, right, cy, kind)
    g.rows(left - 2, cy + 6, ["bbb", "bbb"], {"b": blush})
    g.rows(right + 4, cy + 6, ["bbb", "bbb"], {"b": blush})
    if mood in ("asleep", "sleepy"):
        g.rect(cx, cy + 6, 2, 1, EYE)
    elif mood == "grumpy":
        g.rows(cx - 1, cy + 6, ["_##_", "#__#"], {"#": EYE})
    else:
        g.rows(cx - 1, cy + 5, ["#__#", "_##_"], {"#": EYE})


def blossom(g, x, y, light=PETAL, big=False):
    if big:
        g.rows(x - 2, y - 2, ["_pp__", "ppppp", "ppypp", "_pppp", "_p_p_"], {"p": light, "y": POLLEN})
    else:
        g.rows(x - 1, y - 1, ["_p_", "pyp", "_p_"], {"p": light, "y": POLLEN})


def crown(g, blobs, tones, seed):
    """A fluffy canopy: overlapping circles, lit from the top left."""
    mid, light, dark = tones
    for x, y, r in blobs:
        g.ellipse(x, y, r, r * 0.92, dark)
    for x, y, r in blobs:
        g.ellipse(x - 0.4, y - 1.2, r - 0.9, r * 0.92 - 1.1, mid, only=(dark, mid, light))
    for x, y, r in blobs:
        g.ellipse(x - r * 0.25, y - r * 0.38, r * 0.5, r * 0.36, light, only=(mid, light))
    rnd = random.Random(seed)
    for _ in range(26):
        x, y, r = rnd.choice(blobs)
        a, b = int(x + rnd.uniform(-r, r)), int(y + rnd.uniform(-r, r))
        tone = rnd.choice((light, dark, mid))
        if all(g.get(a + i, b)[3] for i in (0, 1)):
            g.rect(a, b, 2, 1, tone)


LEAVES = {  # how the seedling holds its two leaves
    "up": (["____ll____", "___lllm___", "__lllmmm__", "_lllmmmm__", "_llmmmmd__", "__mmmmdd__", "___mmddd__", "____mddd__", "_____ddd__"],
           ["____ll____", "___mlll___", "__mmmlll__", "__mmmmlll_", "__dmmmmll_", "__ddmmmm__", "__dddmm___", "__dddm____", "__ddd_____"], 12, 22, 12),
    "level": (["___llll____", "_llllmmm___", "lllmmmmmm__", "_mmmmmmddd_", "__mmmddddd_", "____ddddd__"],
              ["____llll___", "___mmmllll_", "__mmmmmmlll", "_dddmmmmmm_", "_dddddmmm__", "__ddddd____"], 10, 23, 14),
    "droop": (["____lll____", "__llllmmm__", "_lllmmmmmm_", "_llmmmmddd_", "_lmmmdd____", "_mmmd______", "_mdd_______", "__d________"],
              ["____lll____", "__mmmllll__", "_mmmmmmlll_", "_dddmmmmll_", "____ddmmml_", "______dmmm_", "_______ddm_", "________d__"], 10, 23, 16),
}
SEASONS = {
    "spring": ((PINK, PINK_LT, PINK_DK), PINK_INK),
    "summer": ((LEAF, LEAF_LT, LEAF_DK), LEAF_INK),
    "autumn": ((rgb("ec8f3c"), rgb("f9c25a"), rgb("c9592f")), rgb("6e2d1c")),
    "winter": ((rgb("dbe8f4"), rgb("ffffff"), rgb("a9c3dd")), rgb("4a6585")),
}


def sprig(stage, mood="content", season="spring"):
    """Sprig at growth stage 1 to 4, on a 44 x 48 grid."""
    g = Grid(44, 48)
    c = 21.5
    if stage == 1:
        g.ellipse(c, 36, 10.4, 9.4, SEED_DK)
        g.ellipse(c - 0.3, 35.2, 9.8, 8.4, SEED)
        g.ellipse(c - 4, 30.2, 3.4, 1.8, SEED_LT)
        g.outline(INK)
        pose = {"happy": "up", "startled": "up", "loving": "up", "asleep": "droop", "sleepy": "droop", "grumpy": "droop"}.get(mood, "level")
        left, right, lx, rx, ly = LEAVES[pose]
        s = Grid(44, 48)
        s.rect(21, 19, 2, 8, LEAF_DK)
        key = {"l": LEAF_LT, "m": LEAF, "d": LEAF_DK}
        s.rows(lx, ly - 2, left, key)
        s.rows(rx, ly - 2, right, key)
        s.rect(20, 18, 4, 2, LEAF_DK)
        s.outline(LEAF_INK)
        g.paste(s, 0, 0)
        face(g, 21, 32, mood, gap=4)
        return g

    # trunk, two short branches and little root feet
    half = {2: 2, 3: 3, 4: 4}[stage]
    g.rect(22 - half, 26, half * 2, 20, BARK)
    g.rect(22 - half, 26, 1, 20, BARK_LT)
    g.rect(22 + half - 1, 26, 1, 20, BARK_DK)
    if stage == 4:
        for i in range(7):
            g.rect(17 - i, 36 - i, 3, 2, BARK)
            g.rect(24 + i, 36 - i, 3, 2, BARK_DK if i < 3 else BARK)
    for i, spread in enumerate((1, 2, 3) if stage > 2 else (0, 1, 2)):
        g.rect(22 - half - spread, 43 + i, half * 2 + spread * 2, 1, BARK if i < 2 else BARK_DK)
    if stage == 4:
        g.rect(23, 40, 2, 2, BARK_DK)
    g.outline(INK)

    k = Grid(44, 48)
    tones, ink = SEASONS[season if stage == 4 else "summer"]
    if stage == 2:
        crown(k, [(c, 25, 9), (c - 6, 27, 6), (c + 6, 27, 6), (c - 4, 19, 5.5), (c + 4, 19, 5.5), (c, 16, 4.5)], tones, 4)
        fy = 22
    elif stage == 3:
        crown(k, [(c, 22, 11), (c - 9, 25, 7.5), (c + 9, 25, 7.5), (c - 6, 14, 7), (c + 6, 14, 7), (c, 11, 6)], tones, 9)
        fy = 20
    else:
        crown(k, [(c, 21, 12), (c - 12, 23, 7.8), (c + 12, 23, 7.8), (c - 9, 14, 8), (c + 9, 14, 8), (c, 9, 7.6)], tones, 21)
        fy = 18
    k.outline(ink)
    if stage == 3:
        for x, y in ((8, 21), (14, 11), (24, 7), (33, 14), (37, 25), (6, 28)):
            k.rect(x, y, 2, 2, PINK)
            k.px(x, y, PINK_LT)
    if stage == 4 and season == "spring":
        for x, y in ((12, 10), (31, 9), (37, 24), (6, 24)):
            blossom(k, x, y, big=True)
        for x, y in ((21, 5), (22, 12), (8, 16), (36, 15), (13, 30), (31, 30)):
            blossom(k, x, y)
    if stage == 4 and season == "summer":
        for x, y in ((8, 17), (30, 8), (35, 27), (15, 8)):
            k.rows(x, y, ["__s_", "_s_s", "rr_r", "rr_r"], {"s": LEAF_INK, "r": rgb("d8354a")})
    if stage == 4 and season == "winter":
        for i, (x, y) in enumerate(((7, 17), (13, 11), (20, 14), (27, 11), (34, 16), (38, 26), (5, 27), (13, 30), (30, 30))):
            k.rect(x, y, 2, 2, (rgb("e2506f"), rgb("f0b13c"), rgb("5a8fd6"))[i % 3])
    g.paste(k, 0, 0)
    face(g, 21, fy, mood, gap=5, blush={"spring": rgb("e2618f"), "autumn": rgb("e2603a")}.get(season, BLUSH) if stage == 4 else BLUSH)
    if stage == 4 and season in ("spring", "autumn"):
        for x, y in ((7, 38), (35, 36), (38, 42), (11, 43)):
            g.rows(x, y, ["pp", "_p"], {"p": PINK if season == "spring" else rgb("ec8f3c")})
    return g


# -------------------------------------------------------------------- sheets


def ground(g, x, y, w):
    g.rect(x + 2, y, w - 4, 1, rgb("d9c3a5"))
    g.rect(x, y + 1, w, 1, rgb("d9c3a5"))
    g.rect(x + 3, y + 2, w - 6, 1, rgb("d9c3a5"))


def owl_sheet(moods, per_row, k):
    cell_w, cell_h = 46, 45
    rows = -(-len(moods) // per_row)
    g = Grid(cell_w * per_row, cell_h * rows, rgb("fdf3e3"))
    for i, m in enumerate(moods):
        x, y = (i % per_row) * cell_w + 3, (i // per_row) * cell_h + 2
        ground(g, x + 7, y + 37, 26)
        g.paste(owl(m), x, y)
    return g.scaled(k)


def scene(mood):
    """The pet with everything that goes with a feeling, on a grid with room around."""
    g = Grid(62, 56)
    ground(g, 21, 51, 26)
    g.paste(owl(mood), 14, 14)
    for kind, x, y in PROPS.get(mood, ()):
        g.paste(prop(kind), 14 + x, 14 + y)
    if mood == "wistful":
        note(g, 14 + 16, 14 + 23, "steam")
        note(g, 14 + 21, 14 + 23, "steam")
    return g


def scene_sheet(moods, per_row, k):
    rows = -(-len(moods) // per_row)
    g = Grid(62 * per_row, 58 * rows, rgb("fdf3e3"))
    for i, m in enumerate(moods):
        g.paste(scene(m), (i % per_row) * 62, (i // per_row) * 58)
    return g.scaled(k)


NEW_MOODS = ["excited", "playful", "mischievous", "proud", "sleepy", "daydreaming", "wistful", "worried", "unwell"]


def sprig_sheet(poses, k):
    rows = len(poses)
    g = Grid(48 * 4, 52 * rows + 2, rgb("eef6ee"))
    for r, row in enumerate(poses):
        for i, args in enumerate(row):
            ground(g, 48 * i + 10, 52 * r + 47, 28)
            g.paste(sprig(*args), 48 * i + 2, 52 * r + 2)
    return g.scaled(k)


if __name__ == "__main__":
    OUT.mkdir(exist_ok=True)
    owl_sheet(["content", "happy", "curious", "focused", "loving", "asleep", "grumpy", "startled"], 4, 8).save(OUT / "owl-moods.png")
    scene_sheet(NEW_MOODS, 3, 8).convert("RGB").save(OUT / "owl-new-moods.png")
