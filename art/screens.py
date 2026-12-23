"""The pet's rooms, drawn on a 60 x 80 grid (4 x 4 pixels per cell). The room_* functions
go to the pet through export.py; the screen_* ones are mock-ups with the pet in place.

Run:  python3 art/screens.py              writes art/out/deskpet-rooms.png
"""

from creatures import INK, OUT, WHITE, Grid, note, owl, rgb

DIGITS = {
    "0": ["###", "# #", "# #", "# #", "###"], "1": [" # ", "## ", " # ", " # ", "###"],
    "2": ["###", "  #", "###", "#  ", "###"], "3": ["###", "  #", " ##", "  #", "###"],
    "4": ["# #", "# #", "###", "  #", "  #"], "5": ["###", "#  ", "###", "  #", "###"],
    "6": ["###", "#  ", "###", "# #", "###"], "7": ["###", "  #", "  #", " # ", " # "],
    "8": ["###", "# #", "###", "# #", "###"], "9": ["###", "# #", "###", "  #", "###"],
    ":": [" ", "#", " ", "#", " "],
}


def text(g, x, y, s, c):
    for ch in s:
        g.rows(x, y, DIGITS[ch], {"#": c})
        x += len(DIGITS[ch][0]) + 1


def cloud(g, x, y, c):
    g.rows(x, y, ["___cccc___", "_cccccccc_", "cccccccccc", "_cccccccc_"], {"c": c})


def window(g, x, y, w, h, weather):
    """A framed window that shows the weather outside."""
    pane = Grid(w - 4, h - 4, {"night": rgb("1f2757"), "sun": rgb("a9dcf5"), "rain": rgb("8fa6bd")}[weather])
    pw, ph = pane.w, pane.h
    if weather == "night":
        pane.ellipse(pw - 9, 7, 4, 4, rgb("fff1c4"))
        pane.ellipse(pw - 7, 6, 3.4, 3.4, rgb("1f2757"))
        for i, j in ((4, 4), (12, 9), (17, 3), (pw - 18, 14), (7, 15), (pw - 4, 15)):
            pane.px(i, j, rgb("dfe6ff"))
    elif weather == "sun":
        pane.ellipse(pw - 8, 6, 4, 4, rgb("ffd45e"))
        cloud(pane, 3, 4, WHITE)
        cloud(pane, pw - 15, ph - 9, WHITE)
        pane.ellipse(8, ph + 4, 14, 8, rgb("8fd07a"))
        pane.ellipse(pw - 6, ph + 5, 16, 8, rgb("6fb765"))
    else:
        cloud(pane, 4, 2, rgb("d5dde6"))
        cloud(pane, pw - 16, 3, rgb("c3cedb"))
        for i, j in ((3, 9), (9, 12), (17, 9), (23, 13), (27, 9), (5, 16), (12, 17), (19, 15), (26, 17)):
            pane.rows(i, j, ["_r", "r_"], {"r": rgb("dcecff")})
    g.rect(x, y, w, h, rgb("f0dcc0"))
    g.paste(pane, x + 2, y + 2)
    g.rect(x + w // 2 - 1, y + 2, 2, h - 4, rgb("f0dcc0"))
    g.rect(x - 1, y + h, w + 2, 2, rgb("d9bd98"))


def floor(g, y, top, plank):
    g.rect(0, y, 60, 80 - y, top)
    for j in range(y + 4, 80, 6):
        g.rect(0, j, 60, 1, plank)


NOTES = ["fff3a8", "bfe8c8", "f9c4d4", "c5dcf7", "fbd9b0"]   # sticky notes, one for each task


def sticky(i):
    g = Grid(9, 7, rgb(NOTES[i]))
    g.px(4, 0, rgb("d8354a"))
    g.rect(2, 2, 5, 1, rgb("8d7a66"))
    g.rect(2, 4, 5 if i else 3, 1, rgb("8d7a66"))
    return g


def room_living(weather):
    """The living room without the pet, the clock or the notes on the wall."""
    g = Grid(60, 80, rgb("f3cfa8"))
    for x in range(0, 60, 6):
        g.rect(x, 0, 3, 58, rgb("f6d8b6"))
    window(g, 4, 4, 34, 24, weather)
    floor(g, 58, rgb("b87648"), rgb("9c6039"))
    g.ellipse(24, 66, 23, 5, rgb("5f8fae"))
    g.ellipse(24, 66, 18, 3.4, rgb("86b3cd"))
    plant = Grid(60, 80)
    plant.rows(46, 38, ["____l____", "_l__l__l_", "_ll_l_ll_", "__lllll__", "ll_lll_ll", "_lllllll_", "___lll___"], {"l": rgb("62b35c")})
    plant.rows(46, 45, ["ppppppppp", "ppppppppp", "_ppppppp_", "_ppppppp_", "_ppppppp_", "__ppppp__"], {"p": rgb("d9784f")})
    plant.rect(47, 51, 7, 9, rgb("8f5634"))
    plant.outline(INK)
    g.paste(plant, 0, 0)
    return g


def screen_living():
    """Living room by day: rain in the window, tasks on the wall."""
    g = room_living("rain")
    for i in range(3):
        g.paste(sticky(i), 45, 5 + 9 * i)
    g.paste(owl("content"), 4, 28)
    text(g, 21, 73, "14:20", WHITE)
    return g


def room_desk(weather):
    """The study, seen over the desk. The pet goes between this and desk_front()."""
    night = weather == "night"
    g = Grid(60, 80, rgb("4a4470") if night else rgb("8d86bd"))
    g.rect(0, 0, 60, 62, rgb("574f82") if night else rgb("a49cd0"))
    window(g, 5, 4, 50, 25, weather)
    return g


def desk_front(clipboard=True):
    g = Grid(60, 80)
    g.rect(0, 58, 60, 22, rgb("b87648"))
    g.rect(0, 58, 60, 2, rgb("d99a63"))
    g.rect(0, 66, 60, 1, rgb("8f5634"))
    b = Grid(60, 80)
    b.rows(14, 54, ["_wwwwwwwwwwwwwwwwwwwwww_", "wwllllllwwwwwwwwllllllww", "wwwwwwwwwwwkkwwwwwwwwwww", "wwllllwwwwwkkwwwwlllllww", "wwwwwwwwwwwkkwwwwwwwwwww", "rrrrrrrrrrrrrrrrrrrrrrrr"],
           {"w": rgb("fff8ea"), "l": rgb("b9aa95"), "k": rgb("d8c7ab"), "r": rgb("c44f52")})
    if clipboard:   # tap it for the day's tasks
        b.rows(3, 63, ["___mmmm___", "bbbmmmmbbb", "bwwwwwwwwb", "bwtwlllwwb", "bwwwwwwwwb", "bwtwlllwwb", "bwwwwwwwwb", "bwtwllwwwb", "bwwwwwwwwb", "bwwwwwwwwb", "bbbbbbbbbb"],
               {"b": rgb("8f5634"), "m": rgb("9aa3b2"), "w": rgb("fff8ea"), "l": rgb("b9aa95"), "t": rgb("62b35c")})
    b.outline(INK)
    g.paste(b, 0, 0)
    return g


def hourglass(stage):
    """0 has all its sand at the top, 3 has it all at the bottom."""
    g = Grid(10, 11)
    glass, sand = rgb("d8ecf5"), rgb("f2b84a")
    g.rows(1, 1, ["ffffffff", "_gggggg_", "_gggggg_", "__gggg__", "___gg___", "__gggg__", "_gggggg_", "_gggggg_", "ffffffff"], {"f": rgb("7a4a2e"), "g": glass})
    top, bottom = [(2, 4, 2), (3, 4, 2), (4, 2, 3)], [(8, 4, 2), (7, 4, 2), (6, 2, 3)]
    for i, (y, w, x) in enumerate(top):
        if i >= stage:
            g.rect(x + 1, y, w, 1, sand)
    for i, (y, w, x) in enumerate(bottom):
        if i < stage:
            g.rect(x + 1, y, w, 1, sand)
    if stage < 3:
        g.px(4, 5, sand)
    g.outline(INK)
    return g


def screen_desk():
    g = room_desk("night")
    g.paste(owl("focused"), 6, 24)
    g.paste(desk_front(clipboard=False), 0, 0)
    b = Grid(60, 80)
    b.rows(46, 49, ["ffffffff", "_gssssg_", "_gssssg_", "__gssg__", "___gg___", "__g_sg__", "_g_ss_g_", "_gssssg_", "ffffffff"],
           {"f": rgb("7a4a2e"), "g": rgb("d8ecf5"), "s": rgb("f2b84a")})
    b.outline(INK)
    g.paste(b, 0, 0)
    text(g, 21, 71, "24:10", WHITE)
    return g


def room_play():
    """The Playroom without the pet, the ball or the treats."""
    g = Grid(60, 80, rgb("8ed0c4"))
    for y in range(0, 60, 10):
        for x in range((y // 10 % 2) * 5, 60, 10):
            g.rect(x + 2, y + 3, 2, 2, rgb("a5ddd2"))
    floor(g, 62, rgb("f2c879"), rgb("dcae5c"))
    toys = Grid(60, 80)
    toys.rect(48, 60, 8, 8, rgb("5a8fd6"))
    toys.rect(50, 52, 8, 8, rgb("f0b13c"))
    toys.outline(INK)
    g.paste(toys, 0, 0)
    return g


COOKIE = ["__cccc__", "_cccccc_", "ccdccccc", "ccccccdc", "cdcccccc", "ccccdccc", "_cccccc_", "__cccc__"]


def cookie():
    g = Grid(10, 10)
    g.rows(1, 1, COOKIE, {"c": rgb("d99a53"), "d": rgb("5c3827")})
    g.outline(INK)
    return g


def jar(full):
    """The treat jar on its shelf."""
    g = Grid(15, 18)
    g.rows(2, 1, ["_rrrrrrrrr_", "_rrrrrrrrr_", "ggggggggggg", "ggggggggggg", "ggggggggggg", "ggggggggggg", "ggggggggggg", "ggggggggggg", "ggggggggggg", "_ggggggggg_"],
           {"r": rgb("e2506f"), "g": rgb("d8ecf5")})
    if full:
        g.rows(3, 5, ["_ccc_ccc_", "ccdcccdcc", "cccccdccc", "cdccccccd", "ccccdcccc"], {"c": rgb("d99a53"), "d": rgb("5c3827")})
    g.rect(1, 12, 13, 2, rgb("b87648"))
    g.outline(INK)
    return g


def screen_play():
    """Playroom: a game of Catch, with treats falling towards the pet."""
    g = room_play()
    toys = Grid(60, 80)
    toys.ellipse(8, 62, 5, 5, rgb("e2506f"))
    toys.ellipse(6.5, 60, 1.6, 1.6, rgb("f7a3b4"))
    toys.outline(INK)
    g.paste(toys, 0, 0)
    g.paste(owl("excited", symbols=False), 9, 31)
    drops = Grid(60, 80)
    for x, y in ((27, 14), (7, 4), (46, 22)):
        drops.rows(x, y, COOKIE, {"c": rgb("d99a53"), "d": rgb("5c3827")})
    drops.outline(INK)
    g.paste(drops, 0, 0)
    for x, y in ((30, 7), (31, 10), (10, 0), (49, 16), (50, 19)):
        g.rect(x, y, 1, 2, WHITE)
    for i in range(3):
        g.rows(24 + i * 8, 73, ["h_h", "hhh", "_h_"], {"h": rgb("e2506f")})
    return g


def room_workshop():
    """The Workshop without the pet: a radio, a panel of buttons, and a computer to tap."""
    g = Grid(60, 80, rgb("c3cfa6"))
    g.rect(0, 0, 60, 32, rgb("d3b48a"))   # pegboard
    for y in range(3, 31, 4):
        for x in range(2, 60, 4):
            g.px(x, y, rgb("b8966a"))
    g.rect(0, 31, 60, 2, rgb("8f6a45"))
    floor(g, 62, rgb("a9805c"), rgb("8f6a49"))
    t = Grid(60, 80)
    # a radio on a shelf
    t.rows(3, 8, ["___________m__", "__________m___", "rrrrrrrrrrrrrr", "rkkkkkkrwwwwwr", "rkgkgkkrwwowwr", "rkkgkgkrwwwwwr", "rkgkgkkrrrrrrr", "rkkkkkkrdrrdrr", "rrrrrrrrrrrrrr"],
           {"m": rgb("9aa3b2"), "r": rgb("c44f52"), "k": rgb("5c3827"), "g": rgb("d99a53"), "w": rgb("fff1c4"), "o": rgb("c44f52"), "d": rgb("fff1c4")})
    t.rect(1, 17, 18, 2, rgb("8f5634"))
    # tools
    t.rows(23, 7, ["ssssss_", "sssssss", "__hh___", "__hh___", "__hh___", "__hh___", "__hh___", "__hh___", "__hh___"], {"s": rgb("9aa3b2"), "h": rgb("d9784f")})
    t.rows(33, 7, ["s_s", "s_s", "sss", "_s_", "_s_", "_s_", "_s_", "sss", "s_s"], {"s": rgb("9aa3b2")})
    # a panel of buttons
    t.rect(41, 5, 16, 19, rgb("574f82"))
    for i, c in enumerate(("e2506f", "f0b13c", "62b35c", "5a8fd6", "f9c4d4", "fff1c4")):
        t.rect(43 + i % 2 * 7, 7 + i // 2 * 6, 5, 4, rgb(c))
    # a computer on a stool
    t.rect(41, 43, 18, 13, rgb("4a4a5c"))
    t.rect(43, 45, 14, 9, rgb("a9dcf5"))
    t.rows(47, 46, ["k____", "kk___", "kkk__", "kkkk_", "kkkkk", "kk___"], {"k": INK})
    t.rect(48, 56, 4, 2, rgb("4a4a5c"))
    t.rect(43, 58, 14, 2, rgb("6d6d80"))
    t.rect(41, 60, 18, 2, rgb("b87648"))
    t.rect(43, 62, 2, 8, rgb("8f5634"))
    t.rect(55, 62, 2, 8, rgb("8f5634"))
    t.outline(INK)
    g.paste(t, 0, 0)
    return g


def screen_workshop():
    g = room_workshop()
    g.paste(owl("content", symbols=False), 1, 30)
    text(g, 21, 73, "14:20", WHITE)
    return g


def room_bed(light="night", lamp=True):
    """The bedroom without pet or the clock. light is "night", "lamp" or "day"."""
    wall, stripe, top, plank, rail = {
        "night": ("2f2d55", "343261", "4a3a55", "3e3049", "8c7f92"),
        "lamp": ("4b4068", "544871", "5f4a5e", "523f52", "b39f9c"),
        "day": ("b7b0dd", "c1bbe4", "9c84a4", "8b7494", "d9c9d6"),
    }[light]
    g = Grid(60, 80, rgb(wall))
    for x in range(0, 60, 8):
        g.rect(x, 0, 4, 60, rgb(stripe))
    if light == "lamp":
        g.ellipse(53, 45, 11, 11, rgb("7a6272"))
        g.ellipse(53, 45, 7.5, 7.5, rgb("a98672"))
    window(g, 5, 5, 50, 23, "sun" if light == "day" else "night")
    g.rect(5, 5, 50, 2, rgb(rail))
    floor(g, 60, rgb(top), rgb(plank))
    if lamp:   # on a small table; tap for light, hold for a white screen
        t = Grid(60, 80)
        shade = {"night": "7d6f8f", "lamp": "ffe08a", "day": "f0d9a0"}[light]
        t.rows(48, 40, ["___sssss___", "__sssssss__", "__sssssss__", "_sssssssss_", "_____p_____", "_____p_____", "____ppp____"], {"s": rgb(shade), "p": rgb("8f5634")})
        t.rect(48, 47, 11, 2, rgb("8f5634"))
        t.rect(49, 49, 2, 13, rgb("6b4a33"))
        t.rect(56, 49, 2, 13, rgb("6b4a33"))
        t.outline(rgb("241a33"))
        g.paste(t, 0, 0)
    bed = Grid(60, 80)
    bed.ellipse(29.5, 66, 22, 5.5, rgb("7a5cc0"))
    bed.ellipse(29.5, 64.5, 19, 3.6, rgb("9478d3"))
    bed.outline(rgb("241a33"))
    g.paste(bed, 0, 0)
    return g


def screen_bed():
    """Bedroom in quiet hours: everything dim, the pet asleep on a cushion."""
    g = room_bed(lamp=False)
    g.paste(owl("asleep", symbols=False), 10, 27)
    note(g, 6, 40, "z")
    note(g, 2, 33, "Z")
    text(g, 21, 73, "22:45", rgb("b9b3dc"))
    return g


def framed(screens, k):
    gap, edge = 8, 2
    w = len(screens) * (60 + 2 * edge) + (len(screens) + 1) * gap
    g = Grid(w, 80 + 2 * edge + 2 * gap, rgb("f4f1ea"))
    x = gap
    for s in screens:
        g.rect(x, gap, 60 + 2 * edge, 80 + 2 * edge, rgb("2b2b33"))
        g.paste(s, x + edge, gap + edge)
        for cx, cy in ((x, gap), (x + 63, gap), (x, gap + 83), (x + 63, gap + 83)):
            g.px(cx, cy, rgb("f4f1ea"))
        x += 60 + 2 * edge + gap
    return g.scaled(k)


if __name__ == "__main__":
    OUT.mkdir(exist_ok=True)
    framed([screen_living(), screen_desk(), screen_play(), screen_bed()], 5).convert("RGB").save(OUT / "deskpet-rooms.png")
