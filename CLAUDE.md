# BoatRogue notes

- When a card or upgrade is added or changed in `Source/BoatRogue/BRCardLibrary.cpp`, update the owner's Google Sheet
  "BoatRogue Cards" (id `1kYcZMcxXTqDPV8IfZeAKkqHAzghS6WTsxSnvmBUIeS0`, tabs "Cards" and "Upgrades") with the Google Sheets tools.
  Read it first, so the owner's own edits are kept.
  The "Cards" tab also shows the upgrades below the cards (from row 8), as formulas pointing at "Upgrades": extend that block for a new upgrade,
  and keep it clear when adding card rows (insert rows above it). Also update `docs/make_card_sheet.py`.
- If Google Sheets isn't connected, rebuild `BoatRogue_Cards.xlsx` with that script and send the file instead.
