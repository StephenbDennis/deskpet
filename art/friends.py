"""The fox, the dragon and the fairy, drawn like the owl: the same size, face and way of moving,
so that every hat, prop and room suits them all.

Run:  python3 art/friends.py            writes a sheet of each to art/out/
"""

from creatures import (BLUSH, EYE, HEAD, INK, OUT, OUTFITS, WHITE, Grid, add_symbols, cheeks, glasses, look, note, owl, owl_back, prop, rgb,
                       shade_chin, tilted)
import creatures

C = 19.5   # the centre line falls between columns 19 and 20

FOX = {"coat": rgb("e07f3c"), "light": rgb("f3a562"), "dark": rgb("b4562a"), "tip": rgb("5c3827"), "belly": rgb("fdf3e0"), "belly_dk": rgb("eed9b8"),
       "inner": rgb("f7c9a8"), "petal": rgb("8fb4ee"), "pollen": rgb("fbe08e")}
DRAGON = {"coat": rgb("55b394"), "light": rgb("8ad6b4"), "dark": rgb("327f6c"), "belly": rgb("f8ecc0"), "belly_dk": rgb("e3cd92"), "horn": rgb("f6dfae"), "horn_dk": rgb("d3ac6c"),
          "wing": rgb("ee8b5c"), "wing_dk": rgb("bf5d3c"), "petal": rgb("fbd75f"), "pollen": rgb("ee8b5c"), "toe": rgb("f6dfae")}
FAIRY = {"coat": rgb("f3c19a"), "light": rgb("fbdcc0"), "dark": rgb("cf8f6c"), "hair": rgb("9b7fd4"), "hair_lt": rgb("c0a8ee"), "hair_dk": rgb("6c54a6"),
         "dress": rgb("e87fa6"), "dress_lt": rgb("f8b2ca"), "dress_dk": rgb("b9557f"), "wing": rgb("c9ecf4"), "wing_lt": rgb("eefafc"), "wing_dk": rgb("7fb6cf"),
         "petal": rgb("fffaf0"), "pollen": rgb("fbd75f"), "toe": rgb("7cb86a"), "slim": 0.8}
SICK = {FOX["coat"]: "c0957a", FOX["light"]: "d3b196", FOX["dark"]: "94705c", FOX["belly"]: "eee8d2", FOX["belly_dk"]: "d8d2b4", FOX["inner"]: "d8c4ae",
        DRAGON["coat"]: "97a98a", DRAGON["light"]: "b7c5a6", DRAGON["dark"]: "6c7d66", DRAGON["belly"]: "ecead0", DRAGON["wing"]: "c9a184", BLUSH: "b9cc9a",
        FAIRY["coat"]: "d3cda6", FAIRY["light"]: "e2dfc0", FAIRY["dark"]: "a39a74", FAIRY["hair"]: "a195b8", FAIRY["hair_lt"]: "bcb3ca", FAIRY["hair_dk"]: "7a6f92",
        FAIRY["dress"]: "cf9fae", FAIRY["dress_lt"]: "dfc0c8", FAIRY["dress_dk"]: "a17a88"}


def pale(g):
    for y in range(g.h):
        for x in range(g.w):
            if g.p[x, y] in SICK:
                g.p[x, y] = rgb(SICK[g.p[x, y]])


def flower(g, x, y, p):
    g.rows(x, y, ["_pp_", "pyyp", "pyyp", "_pp_"], {"p": p["petal"], "y": p["pollen"]})


def both(g, x, y, rows, key):
    """Stamps something on the left, and its mirror image on the right."""
    g.rows(x, y, rows, key)
    g.rows(40 - x - len(rows[0]), y, [r[::-1] for r in rows], key)


# ------------------------------------------------------------------------ fox


def fox_ears(h, front=True):
    both(h, 6, 1, ["__tt_____", "__ttt____", "_ttttt___", "_tcctcc__", "_ciicccc_", "cciiicccc", "cciiiiccc", "ccciiiccc", "_cccccccc"],
         {"t": FOX["tip"], "c": FOX["coat"], "i": FOX["inner"] if front else FOX["dark"]})


def fox_tail(g, wag):
    """On the left, behind the body, with a pale tip."""
    g.ellipse(10.5, 32.4, 6.0, 3.4, FOX["coat"])
    g.ellipse(5.8, 29.0, 4.2, 5.0, FOX["coat"])
    g.ellipse(4.6 + wag, 25.0, 3.2, 4.2, FOX["coat"])
    g.ellipse(3.8 + wag, 28.0, 1.3, 3.4, FOX["light"])
    g.rows(2 + wag, 19, ["__bb__", "_bbbb_", "bbbbbb", "bbbbbb", "b_bb_b"], {"b": FOX["belly"]})


def fox_paw(g, x, y, low):
    g.ellipse(x, y, 2.4, low, FOX["dark"])
    g.ellipse(x, y - 0.6, 1.5, low - 1.2, FOX["coat"])
    g.ellipse(x, y + low - 1.4, 2.3, 1.9, FOX["tip"])


def raised(g, sides, head, light, dark, paw, slim=0):
    """Front legs held up beside the cheeks, in front of the head."""
    w = Grid(40, 40)
    for s in sides:
        for k in range(6):
            w.ellipse(C + s * (9.6 + k * 1.0), 26.5 - k * 1.3 + head, 2.5 - slim, 2.4 - slim, dark)
        for k in range(5):
            w.ellipse(C + s * (9.8 + k * 1.0), 25.8 - k * 1.3 + head, 1.5 - slim / 2, 1.5 - slim / 2, light)
        w.ellipse(C + s * 15.2, 18.8 + head, 2.6 - slim, 2.5 - slim, paw)
    w.outline(INK)
    g.paste(w, 0, 0)


def fox(mood="content", symbols=True, eyes=None, breath=0, wings=None, yawn=False, wave=False, feet=True, ears=False):
    """Takes the same poses as owl(), with its front paws for wings."""
    p, head = FOX, HEAD.get(mood, 0) + breath
    up = mood in ("excited", "startled") if wings is None else wings
    lean = mood == "curious"
    g = Grid(40, 40)
    fox_tail(g, 1 if breath or wings else 0)
    b = Grid(40, 40)
    b.ellipse(C, 27.2, 9.4, 9.4, p["coat"])
    if not up and not ears:
        for s in (-1,) if wave else (-1, 1):
            b.ellipse(C + s * 9.0, 27.2, 2.4, 5.8, p["dark"])
    line = Grid(40, 40)
    line.paste(b, 0, 0)
    line.outline(p["dark"])
    for y in range(40):
        for x in range(40):
            if b.get(x, y)[3] or g.get(x, y)[3]:   # the line only matters over the tail
                g.px(x, y, line.p[x, y] if line.p[x, y][3] else g.p[x, y])
    g.ellipse(C, 28.4, 6.2, 7.6, p["belly_dk"])
    g.ellipse(C, 27.8, 5.8, 7.4, p["belly"])
    for x, y in ((15, 27), (19, 29), (23, 27)):   # a fluffy chest
        g.rows(x - 1, y, ["f_f", "_f_"], {"f": p["belly_dk"]})
    if not up and not ears:
        for s in (-1,) if wave else (-1, 1):
            fox_paw(g, C + s * 9.0, 27.2, 5.8)
    if mood in ("proud", "wistful"):
        spread, low = {"proud": (8.2, 28.5), "wistful": (7.4, 30.0)}[mood]
        for s in (-1, 1):
            g.ellipse(C + s * spread, low, 3.2, 2.5, p["tip"])

    h = Grid(40, 40)
    fox_ears(h)
    h.ellipse(C, 13.8, 12.0, 8.8, p["coat"])
    both(h, 6, 14, ["_c____", "ccc___", "bbbb__", "_bbbbb", "__bbbb"], {"c": p["coat"], "b": p["belly"]})   # cheek fur
    for s in (-1, 1):
        h.ellipse(C + s * 6.0, 19.0, 5.4, 3.6, p["belly"])
    h.ellipse(C, 19.0, 5.0, 4.0, p["belly"])
    h.rows(17, 5, ["_llll_", "_llll_", "llllll", "_llll_", "_llll_", "__ll__", "__ll__"], {"l": p["light"]})
    look(h, mood, eyes)
    cheeks(h, mood)
    h.rows(18, 16, ["nnnn", "_nn_"], {"n": INK})
    if yawn or mood in ("excited", "startled"):
        h.rows(17, 18, ["__mm__", "_mrrm_", "__rr__"], {"m": p["tip"], "r": rgb("e2706f")})
    elif mood in ("grumpy", "worried", "unwell", "wistful"):
        h.rows(17, 18, ["__mm__", "_m__m_"], {"m": p["tip"]})
    elif mood != "mischievous":
        h.rows(16, 18, ["m__mm__m", "_mm__mm_"], {"m": p["tip"]})
    glasses(h, mood)
    if mood == "unwell":
        pale(g)
        pale(h)
    sides = (1,) if wave else (-1, 1) if up else ()
    return finish(g, h, p, mood, head, lean, ears, feet, symbols, p["tip"], ["ffff", "ffff"], sides)


def fox_back(breath=0):
    p, head = FOX, 1 + breath
    g = Grid(40, 40)
    g.ellipse(C, 27.2, 9.4, 9.4, p["coat"])
    for s in (-1, 1):
        fox_paw(g, C + s * 9.0, 27.2, 5.8)
    h = Grid(40, 40)
    fox_ears(h, front=False)
    h.ellipse(C, 13.8, 12.0, 8.8, p["coat"])
    h.ellipse(C, 9.0, 6.6, 3.2, p["light"])
    both(h, 6, 14, ["_c____", "ccc___", "ccccc_", "_ccccc"], {"c": p["coat"]})
    shade_chin(g, h, head, p["dark"])
    g.paste(h, 0, head)
    t = Grid(40, 40)   # the tail lies over its back
    t.ellipse(18, 32, 6.6, 4.6, p["light"])
    t.ellipse(24.5, 28.5, 4.6, 4.6, p["light"])
    t.ellipse(26.5, 25, 3.0, 3.2, p["belly"])
    t.ellipse(19, 33.6, 5.2, 2.4, p["coat"])
    t.outline(p["dark"])
    g.paste(t, 0, 0)
    g.outline(INK)
    flower(g, 8, 5 + head, p)
    return g


# --------------------------------------------------------------------- dragon


def dragon_horns(h):
    both(h, 7, 1, ["_hh____", "_hhh___", "__hhh__", "__hddh_", "___hhhh", "___hddh", "____hhh", "____hhh"], {"h": DRAGON["horn"], "d": DRAGON["horn_dk"]})


def dragon_crest(h, low):
    for x, y in ((18, 2), (18, 6)) if low else ((18, 2),):
        h.rows(x, y, ["_ww_", "_ww_", "wwww", "wdDw"], {"w": DRAGON["wing"], "d": DRAGON["wing_dk"], "D": DRAGON["wing_dk"]})


def dragon_wing(g, s, y, up):
    """One small wing behind the body, spread wide when it is up."""
    rows = (["_______kk", "_____kkww", "___kkwwww", "_kkwwkwww", "kwwwwkwww", "kwwwkwwww", "_kwwkwwww", "__kkwwwww", "___k_wwww"] if up else
            ["____kk___", "___kwwk__", "__kwwwwk_", "__kwkwwww", "_kwwkwwww", "_kwkwwwww", "_kwkwwwww", "_kkwwwwww", "__k_kwwww"])
    key = {"w": DRAGON["wing"], "k": DRAGON["wing_dk"]}
    x = 1 if up else 3
    g.rows(x if s < 0 else 40 - x - 9, y, rows if s < 0 else [r[::-1] for r in rows], key)


def dragon_tail(g, wag):
    """On the left, ending in a point like a leaf."""
    g.ellipse(10.5, 34.0, 6.0, 2.3, DRAGON["coat"])
    g.ellipse(5.4, 33.2, 2.2, 1.9, DRAGON["coat"])
    g.rows(1 + wag, 27, ["__w__", "_www_", "wwwww", "wwdww", "_wdw_", "__c__", "__cc_"], {"w": DRAGON["wing"], "d": DRAGON["wing_dk"], "c": DRAGON["coat"]})


def dragon_arm(g, x, y):
    g.ellipse(x, y, 2.2, 3.8, DRAGON["dark"])
    g.ellipse(x, y - 0.5, 1.4, 2.8, DRAGON["coat"])


def dragon(mood="content", symbols=True, eyes=None, breath=0, wings=None, yawn=False, wave=False, feet=True, ears=False):
    """Takes the same poses as owl()."""
    p, head = DRAGON, HEAD.get(mood, 0) + breath
    up = mood in ("excited", "startled") if wings is None else wings
    lean = mood == "curious"
    g = Grid(40, 40)
    for s in (-1, 1):
        dragon_wing(g, s, (16 if up else 18) + head, up)
    dragon_tail(g, 1 if breath or wings else 0)
    g.ellipse(C, 27.2, 9.6, 9.4, p["coat"])
    g.ellipse(C, 28.8, 6.4, 7.4, p["belly_dk"])
    g.ellipse(C, 28.4, 6.0, 7.2, p["belly"])
    for y, half in ((26, 6), (29, 6), (32, 5)):   # plates across the belly
        g.rect(20 - half, y, half * 2, 1, p["belly_dk"])
    if not ears:
        for s in (-1, 1):
            if not (wave and s > 0):
                dragon_arm(g, C + s * 8.8, 26.6)
    if mood in ("proud", "wistful"):
        spread, low = {"proud": (8.2, 28.5), "wistful": (7.4, 30.0)}[mood]
        for s in (-1, 1):
            g.ellipse(C + s * spread, low, 3.0, 2.3, p["dark"])
            g.ellipse(C + s * (spread + 0.6), low - 0.4, 1.8, 1.2, p["coat"])

    h = Grid(40, 40)
    dragon_horns(h)
    both(h, 4, 12, ["w____", "ww___", "_wwww", "_wwww", "__www"], {"w": p["wing"]})   # frills where ears would be
    h.ellipse(C, 14, 11.8, 9.0, p["coat"])
    h.ellipse(C, 8.6, 6.0, 2.8, p["light"])
    dragon_crest(h, low=False)
    h.ellipse(C, 18.6, 7.4, 4.0, p["light"])
    look(h, mood, eyes)
    cheeks(h, mood)
    h.rows(17, 16, ["n____n"], {"n": p["dark"]})
    if yawn or mood in ("excited", "startled"):
        h.rows(16, 18, ["_mmmmmm_", "_mrrrrm_", "__mrrm__"], {"m": p["dark"], "r": rgb("e2706f")})
    elif mood in ("grumpy", "worried", "unwell", "wistful"):
        h.rows(16, 19, ["_mmmmmm_", "m______m"], {"m": p["dark"]})
    elif mood != "mischievous":
        h.rows(15, 18, ["m________m", "_mmmmmmmm_", "__w_______"], {"m": p["dark"], "w": WHITE})
    glasses(h, mood)
    if mood == "unwell":
        pale(g)
        pale(h)
    g = finish(g, h, p, mood, head, lean, ears, feet, symbols, p["coat"], ["ffff", "tftf"], (1,) if wave else ())
    if yawn:   # a very small flame
        g.rows(17, 21 + head, ["_oooo_", "_oyyo_", "__oo__"], {"o": rgb("f0a63c"), "y": rgb("fbe08e")})
    return g


def dragon_back(breath=0):
    p, head = DRAGON, 1 + breath
    g = Grid(40, 40)
    g.ellipse(C, 27.2, 9.6, 9.4, p["coat"])
    for s in (-1, 1):   # wings folded over its back
        g.ellipse(C + s * 6.6, 27.0, 4.6, 6.6, p["wing_dk"])
        g.ellipse(C + s * 7.0, 26.2, 3.6, 5.2, p["wing"])
    for y in (25, 29, 33):
        g.rows(18, y, ["_ww_", "wddw"], {"w": p["wing"], "d": p["wing_dk"]})
    h = Grid(40, 40)
    dragon_horns(h)
    both(h, 4, 12, ["w____", "ww___", "_wwww", "_wwww", "__www"], {"w": p["wing"]})
    h.ellipse(C, 14, 11.8, 9.0, p["coat"])
    h.ellipse(C, 9.2, 6.8, 3.2, p["light"])
    for y in (2, 7, 12, 17):
        h.rows(18, y, ["_ww_", "_ww_", "wddw"], {"w": p["wing"], "d": p["wing_dk"]})
    shade_chin(g, h, head, p["dark"])
    g.paste(h, 0, head)
    g.outline(INK)
    flower(g, 8, 5 + head, p)
    return g


# ---------------------------------------------------------------------- fairy


def fairy_wing(g, s, y, up, flutter=0):
    """A large wing above a small one, behind the body, and raised when it is up."""
    rows = (["kkk______", "kwwkk____", "kwllwkk__", "kwlllwwk_", "kwlllwwwk", "_kwllwwww", "_kwwwwwww", "__kwwwwww", "___kkwwww", "__kwwwwww", "_kwllwwww", "_kwlwwww_", "__kwwwk__", "___kkk___"] if up else
            ["kk_______", "kwkk_____", "kwwwkk___", "kwllwwkk_", "kwlllwwww", "_kwllwwww", "_kwwwwwww", "__kkwwwww", "__kwwwwww", "_kwllwwww", "_kwlwwwww", "__kwwwww_", "___kkkk__"])
    key = {"w": FAIRY["wing"], "l": FAIRY["wing_lt"], "k": FAIRY["wing_dk"]}
    x = flutter
    g.rows(x if s < 0 else 40 - x - 9, y, rows if s < 0 else [r[::-1] for r in rows], key)


def fairy_dress(g):
    """Made of petals, wider at the hem."""
    p = FAIRY
    for y in range(20, 36):
        half = 5.6 + (y - 20) * 0.30
        for x in range(40):
            if abs(x - C) <= half:
                g.px(x, y, p["dress"])
    for x in (11.6, 19.5, 27.4):   # three in front, over two behind
        g.ellipse(x, 32.6, 3.9, 4.0, p["dress"])
    for x in (15, 23):
        g.rows(x, 28, ["_d", "_d", "_d", "_d", "dd", "dd", "dd"] if x < 20 else ["d_", "d_", "d_", "d_", "dd", "dd", "dd"], {"d": p["dress_dk"]})
    for x in (12.4, 19.5, 26.6):
        g.ellipse(x, 31.6, 1.9, 3.6, p["dress_lt"])
    g.rows(14, 24, ["dddddddddddd"], {"d": p["dress_dk"]})   # the waist


def fairy_arm(g, x, y):
    g.ellipse(x, y, 2.1, 4.0, FAIRY["dark"])
    g.ellipse(x, y - 0.3, 1.4, 3.2, FAIRY["coat"])
    g.ellipse(x, y - 3.0, 2.2, 1.6, FAIRY["dress_lt"])   # a short sleeve


def fairy_hair(h, front=True):
    p = FAIRY
    if front:
        h.ellipse(C, 12.6, 12.6, 9.8, p["hair"])
        for s in (-1, 1):   # down to the shoulders
            h.ellipse(C + s * 10.4, 18.6, 2.8, 5.0, p["hair"])
            h.ellipse(C + s * 11.4, 19.4, 1.2, 3.2, p["hair_dk"])


def fairy_ears(h):
    both(h, 3, 12, ["s_____", "ss____", "slss__", "ksllss", "_kksss", "___kkk"], {"s": FAIRY["coat"], "l": FAIRY["light"], "k": FAIRY["dark"]})


def feelers(h):
    both(h, 11, 1, ["yy___", "yyk__", "__kk_", "___kk"], {"y": FAIRY["pollen"], "k": FAIRY["hair_dk"]})


def fairy(mood="content", symbols=True, eyes=None, breath=0, wings=None, yawn=False, wave=False, feet=True, ears=False):
    """Takes the same poses as owl()."""
    p, head = FAIRY, HEAD.get(mood, 0) + breath
    up = mood in ("excited", "startled") if wings is None else wings
    lean = mood == "curious"
    g = Grid(40, 40)
    for s in (-1, 1):
        fairy_wing(g, s, (8 if up else 17) + head, up, 0 if up else breath)
    fairy_dress(g)
    if not ears:
        for s in (-1, 1):
            if not (wave and s > 0):
                fairy_arm(g, C + s * 8.2, 26.4)
    if mood in ("proud", "wistful"):
        spread, low = {"proud": (8.2, 28.5), "wistful": (7.4, 30.0)}[mood]
        for s in (-1, 1):
            g.ellipse(C + s * spread, low, 2.8, 2.1, p["dark"])
            g.ellipse(C + s * (spread + 0.5), low - 0.4, 1.8, 1.2, p["coat"])

    h = Grid(40, 40)
    feelers(h)
    fairy_hair(h)
    fairy_ears(h)
    h.ellipse(C, 15.0, 11.2, 7.9, p["coat"])
    h.rows(8, 7, ["____hhhhhhhhhhhhhhhh____", "__hhhhhhhhhhhhhhhhhhhh__", "_hhhhhhhhhhhhhhhhhhhhhh_", "hhhhhhh_hhhhhh_hhhhhhhhh", "hhhhh____hhhh____hhhhhhh", "hhh_______hh_______hhhhh", "hh___________________hhh", "h_____________________hh"], {"h": p["hair"]})   # a fringe
    h.rows(12, 5, ["__llllll____", "_llllllll___", "lll____lll__"], {"l": p["hair_lt"]})
    look(h, mood, eyes)
    cheeks(h, mood)
    h.rows(19, 17, ["nn"], {"n": p["dark"]})
    if yawn or mood in ("excited", "startled"):
        h.rows(17, 19, ["_mmmm_", "_mrrm_", "__rr__"], {"m": rgb("a5533f"), "r": rgb("e2706f")})
    elif mood in ("grumpy", "worried", "unwell", "wistful"):
        h.rows(17, 19, ["_mmmm_", "m____m"], {"m": rgb("a5533f")})
    elif mood != "mischievous":
        h.rows(17, 19, ["m____m", "_mmmm_"], {"m": rgb("a5533f")})
    glasses(h, mood)
    if mood == "unwell":
        pale(g)
        pale(h)
    return finish(g, h, p, mood, head, lean, ears, feet, symbols, p["coat"], ["tttt", "tttt"], (1,) if wave else ())


def fairy_back(breath=0):
    p, head = FAIRY, 1 + breath
    g = Grid(40, 40)
    fairy_dress(g)
    for s in (-1, 1):
        fairy_arm(g, C + s * 8.2, 26.4)
        fairy_wing(g, s, 18 + head, False, 6)   # folded over its back
    h = Grid(40, 40)
    feelers(h)
    fairy_ears(h)
    h.ellipse(C, 13.4, 12.4, 9.6, p["hair"])
    h.ellipse(C, 19.0, 9.6, 6.0, p["hair"])
    h.ellipse(C, 9.0, 7.0, 3.2, p["hair_lt"])
    for x, y in ((14, 17), (19, 18), (24, 17)):
        h.rect(x, y, 1, 6, p["hair_dk"])
    shade_chin(g, h, head, p["dress_dk"])
    g.paste(h, 0, head)
    g.outline(INK)
    flower(g, 8, 5 + head, p)
    return g


# ----------------------------------------------------------------------- both


def finish(g, h, p, mood, head, lean, ears, feet, symbols, paw, foot, sides):
    """Puts the head on the body, then the outline, the flower and the symbols."""
    out, slim = Grid(40, 40), p.get("slim", 0)   # of its arms
    out.paste(g, 0, 0)
    if lean:
        h = tilted(h)
    shade_chin(out, h, head, p["dark"])
    out.paste(h, 0, head) if head >= 0 else out._paste_clip(h, 0, head)
    if ears:   # paws reaching up over the ears, in front of the head
        w = Grid(40, 40)
        for s in (-1, 1):
            for k in range(9):
                w.ellipse(C + s * (13.2 - k * 0.32), 22.5 - k * 1.7 + head, 2.7 - slim, 2.6 - slim, p["dark"])
            for k in range(8):
                w.ellipse(C + s * (13.0 - k * 0.32), 21 - k * 1.6 + head, 1.4 - slim / 3, 1.8 - slim / 3, p["coat"])
            w.ellipse(C + s * 10.6, 9 + head, 3.0 - slim, 2.6 - slim, paw)
        w.outline(INK)
        out.paste(w, 0, 0)
        out.rows(12, 12 + head, ["#____", "_##__", "___##", "_##__", "#____"], {"#": EYE})
        out.rows(23, 12 + head, ["____#", "__##_", "##___", "__##_", "____#"], {"#": EYE})
    if sides:
        raised(out, sides, head, p["coat"], p["dark"], paw, slim)
    if feet:
        for x in (13, 23):
            out.rows(x, 36, foot, {"f": paw, "t": p.get("toe", paw)})
    out.outline(INK)
    fx, fy = (31, 9) if lean else (27, 3 + head) if ears else (30, 6 + head)
    flower(out, fx - 1, fy - 1, p)
    if symbols:
        add_symbols(out, mood)
    return out


def dangling(kind, kick):
    """Held up by a finger, kicking one foot and then the other."""
    if kind == "owl":
        return creatures.dangling(kick)
    p, paw = {"fox": (FOX, FOX["tip"]), "dragon": (DRAGON, DRAGON["coat"]), "fairy": (FAIRY, FAIRY["toe"])}[kind]
    g = Grid(40, 44)
    for x, drop in ((13, 1 + 2 * kick), (23, 3 - 2 * kick)):
        g.rect(x, 34, 4, 3 + drop, p["dark"])
        g.rows(x, 37 + drop, ["ffff", "ffff"], {"f": paw})
    g.outline(INK)
    g.paste(PETS[kind]("happy", symbols=False, wings=True, feet=False), 0, 0)
    return g


PETS = {"owl": owl, "fox": fox, "dragon": dragon, "fairy": fairy}
BACKS = {"owl": owl_back, "fox": fox_back, "dragon": dragon_back, "fairy": fairy_back}
MOODS = ["content", "happy", "excited", "playful", "mischievous", "curious", "focused", "proud", "loving", "sleepy", "asleep", "daydreaming", "wistful", "grumpy", "worried", "startled", "unwell"]


LOWER = {"dragon": 3}   # hats sit this much lower than on the owl; as in firmware/src/pet/scene.cpp


def sheet(kind, k=5, per_row=9):
    cells = [PETS[kind](m) for m in MOODS] + [PETS[kind]("sleepy", yawn=True), BACKS[kind](), PETS[kind]("happy", wave=True), PETS[kind]("happy", wings=True), dangling(kind, 0),
                                              PETS[kind]("content", ears=True, eyes="none")]
    cells = [(c, None) for c in cells]
    for hat in ("hat", "sunhat", "bobble", "partyhat"):
        cells.append((PETS[kind]("content"), hat))
    rows = (len(cells) + per_row - 1) // per_row
    g = Grid(per_row * 46 + 4, rows * 56 + 4, rgb("f6d8b6"))
    for i, (c, hat) in enumerate(cells):
        x, y = 4 + i % per_row * 46, 13 + i // per_row * 56
        g.paste(c, x, y)
        if hat:
            g.paste(prop(hat), x + OUTFITS[hat][0], y + OUTFITS[hat][1] + LOWER.get(kind, 0))
    return g.scaled(k)


def together(k=6):
    """All of them side by side, for choosing."""
    moods = ["content", "happy", "curious", "excited", "sleepy", "focused"]
    g = Grid(len(moods) * 48 + 4, len(PETS) * 50 + 4, rgb("a9dcc8"))
    for row, kind in enumerate(PETS):
        for i, mood in enumerate(moods):
            g.paste(PETS[kind](mood), 6 + i * 48, 8 + row * 50)
    return g.scaled(k)


if __name__ == "__main__":
    OUT.mkdir(exist_ok=True)
    together().save(OUT / "together.png")
    for kind in PETS:
        sheet(kind).save(OUT / f"{kind}.png")
