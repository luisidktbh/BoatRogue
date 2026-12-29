"""Builds BoatRogue_Cards.xlsx. Keep in step with Source/BoatRogue/BRCardLibrary.cpp.
Usage: python3 docs/make_card_sheet.py [output.xlsx]"""
import sys
from openpyxl import Workbook
from openpyxl.styles import Alignment, Border, Font, PatternFill, Side

CARDS = [  # name, cost, effect, position rule, colour
    ("Boomerang", 14, "Shots fly out, then return. They pierce enemies.",
     "Cards to its RIGHT trigger twice (out and back). Cards to its LEFT trigger only on the way out.", "CC8C33"),
    ("Explosive", 16, "Shots explode on hit. Blast does 60% damage, base radius 200.",
     "Any 2ndary hits will trigger it again ONCE", "F2591A"),
    ("Chain Lightning", 16, "Hits arc to nearby enemies and trash for 50% damage. 2 jumps.",
     "Any 2ndary hits will trigger it again ONCE", "40CCF2"),
    ("Rock", 10, "Double damage, but range drops to 45%.",
     "Every card to the right gets its damage doubled", "8C8C8C"),
    ("Banana", 12, "20% chance to crit for x2 damage.",
     "Every card to the right gets its damage doubled", "F2D926"),
    ("Tornados", 16, "Tornadoes that go through enemies but slow down your fire rate considerable amount",
     "Cards to the right will re-trigger everytime the tornado hits", "8CB3BF"),
    ("Cocktail reference", 12, "More damage but you shots now have a radius of dispersion",
     "Cards to the right will deal more damage", "D9408C"),
    ("Dragons breath", 14, "Shoot a constant flame that deals damage to the enemies in front of you",
     'Flame hits on a "tick"(0.7s for now) system, everytime it hits it can activate cards like explosions, lighting, etc', "BF261A"),
    ("Cannon", 15, "Shoot cannon balls that explode after a second, unless it hits something", "Explosion caused trigger cards to the right. Right of Tornado: the tornado explodes when it disappears.", "4D4D5C"),
    ("Lifeboat", 12, "If you get sunk you come back with 20% of your health", "NA", "E68019"),
    ("Miltishot", 18, "Fire 3 projectiles", "Cards to its right that affect projectiles will also be affected by multyshot. With Dragon's Breath: wider flame.", "5966D9"),
    ("Oil lamp", 12, "Increase night visibility by 25% after being hit at night, that lasts a full minute. has a cooldown of 2 rounds.", "NA", "D9A626"),
    ("Spiky wood", 12, "Thorns: an enemy that hits you takes damage back", "Damage cards to its LEFT make the thorns hit harder", "73451F"),
    ("Ying-Yang", 16, "2x damage, -50% max health", "Also doubles thorn damage", "333338"),
    ("Leech", 14, "Sinking an enemy heals 8% of max health", "Thorn kills count too. Bigger heals with Diving Suit", "8C0D26"),
    ("SpeedBoat", 10, "+25% boat speed", "Makes up some of the Diving Suit's slowness", "1A998C"),
    ("Diving Suit", 14, "Double max health, but 50% slower", "Bigger Leech heals", "99732E"),
]
UPGRADES = [  # name, first price, effect
    ("Hull Plating", 8, "+25 max health and heals 25"),
    ("Bigger Engine", 8, "+10% move speed"),
    ("Lucky Net", 10, "+25% coins from trash"),
    ("Quick Loader", 10, "+12% fire rate"),
    ("Armor plating", 10, "-5% incoming damage"),
    ("Gunpowder surplus", 8, "+15% range"),
    ("Enhanced rifled barrel", 8, "+10% Bullet speed"),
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
