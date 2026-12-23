"""Everything the pet can unlock, on one sheet.

Run:  python3 art/growth_sheet.py         writes art/out/deskpet-growth.png
"""

from creatures import OUT, OUTFITS, Grid, ground, note, owl, owl_back, prop, rgb, somersault


def cell():
    g = Grid(58, 58, rgb("fdf3e3"))
    ground(g, 16, 51, 26)
    return g


def wearing(kind):
    g = cell()
    g.paste(owl("content"), 9, 14)
    x, y = OUTFITS[kind]
    g.paste(prop(kind), 9 + x, 14 + y)
    return g


def trick(frame, *things, lift=0):
    g = cell()
    if frame:
        g.paste(frame, 9, 14 - lift)
    for thing, x, y in things:
        g.paste(prop(thing) if isinstance(thing, str) else thing, x, y)
    return g


def sheet():
    from screens import cookie
    cells = [
        trick(owl("happy", symbols=False, wave=True)),
        trick(owl_back()),
        trick(somersault(2), lift=10),
        trick(owl("happy", symbols=False, wings=True), (cookie(), 3, 14), (cookie(), 24, 1), (cookie(), 45, 14)),
        trick(None, ("smoke", 11, 20)),
        trick(owl("playful"), ("starball", 44, 40)),
        trick(owl("happy", symbols=False), ("plane", 43, 6)),
        wearing("scarf"), wearing("hat"), wearing("crown"),
    ]
    g = Grid(58 * 5, 58 * 2, rgb("fdf3e3"))
    for i, c in enumerate(cells):
        g.paste(c, i % 5 * 58, i // 5 * 58)
    return g.scaled(6)


if __name__ == "__main__":
    from creatures import dangling, dizzy
    g = Grid(200, 50, rgb("fdf3e3"))
    for i, pose in enumerate((dangling(0), dangling(1), dizzy(0), dizzy(1))):
        g.paste(pose, 5 + i * 49, 4)
    g.scaled(6).convert("RGB").save(OUT / "deskpet-held.png")
    sheet().convert("RGB").save(OUT / "deskpet-growth.png")
