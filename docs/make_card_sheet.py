"""Builds BoatRogue_Cards.xlsx. Keep in step with Source/BoatRogue/BRCardLibrary.cpp.
Usage: python3 docs/make_card_sheet.py [output.xlsx]"""
import sys
from openpyxl import Workbook
from openpyxl.styles import Alignment, Border, Font, PatternFill, Side

CARDS = [  # name, cost, effect, position rule, colour
    ("Boomerang", 14, "Shots fly out, then return. They pierce enemies.",
     "Cards to its RIGHT trigger twice (out and back). Cards to its LEFT trigger only on the way out.", "CC8C33"),
    ("Explosive", 15, "Shots explode on hit. Blast does 60% damage, base radius 200.",
     "+25% radius per card to its LEFT. Chain Lightning to its RIGHT arcs again from the blast.", "F2591A"),
    ("Chain Lightning", 16, "Hits arc to nearby enemies and trash for 50% damage. 2 jumps.",
     "+1 jump per card to its RIGHT. Explosive to its RIGHT makes every arc target explode.", "40CCF2"),
    ("Rock", 10, "Double damage, but range drops to 45%.",
     "In the LEFTMOST slot: triple damage instead.", "8C8C8C"),
    ("Banana", 12, "20% chance to crit for x2 damage.",
     "+0.5x crit damage per card to its LEFT.", "F2D926"),
]
UPGRADES = [  # name, first price, effect
    ("Hull Plating", 8, "+25 max health and heals 25"),
    ("Bigger Engine", 8, "+10% move speed"),
    ("Lucky Net", 10, "+25% coins from trash"),
    ("Quick Loader", 10, "+12% fire rate"),
]

thin = Side(style="thin", color="BFBFBF")

def sheet(ws, headers, widths, rows):
    for i, (h, w) in enumerate(zip(headers, widths)):
        col = "ABCDE"[i]
        ws.column_dimensions[col].width = w
        c = ws.cell(1, i + 1, h)
        c.font = Font(name="Arial", bold=True, color="FFFFFF")
        c.fill = PatternFill("solid", fgColor="1F3A5F")
    for r, row in enumerate(rows, start=2):
        for i, v in enumerate(row):
            ws.cell(r, i + 1, v).font = Font(name="Arial")
    for row in ws.iter_rows():
        for c in row:
            c.alignment = Alignment(wrap_text=True, vertical="center")
            c.border = Border(left=thin, right=thin, top=thin, bottom=thin)
    ws.freeze_panes = "B2"

wb = Workbook()
cards = wb.active
cards.title = "Cards"
sheet(cards, ["Card", "Buy price", "Sell price", "What it does", "Position rule"], [20, 12, 12, 48, 62],
      [(n, cost, f"=MAX(1,INT(B{r}/2))", what, rule) for r, (n, cost, what, rule, _) in enumerate(CARDS, start=2)])
for r, card in enumerate(CARDS, start=2):
    cards.cell(r, 1).fill = PatternFill("solid", fgColor=card[4])
    cards.cell(r, 1).font = Font(name="Arial", bold=True)
    cards.row_dimensions[r].height = 36

ups = wb.create_sheet("Upgrades")
sheet(ups, ["Upgrade", "1st price", "2nd price", "3rd price", "What it does (each purchase)"], [20, 12, 12, 12, 40],
      [(n, price, f"=B{r}+4", f"=C{r}+4", what) for r, (n, price, what) in enumerate(UPGRADES, start=2)])
for r in range(2, len(UPGRADES) + 2):
    ups.cell(r, 1).font = Font(name="Arial", bold=True)
    ups.row_dimensions[r].height = 24

wb.save(sys.argv[1] if len(sys.argv) > 1 else "BoatRogue_Cards.xlsx")
