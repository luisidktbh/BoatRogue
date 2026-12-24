# BoatRogue notes

- When a card or upgrade is added or changed in `Source/BoatRogue/BRCardLibrary.cpp`, update the owner's Google Sheet
  "BoatRogue Cards" (id `1kYcZMcxXTqDPV8IfZeAKkqHAzghS6WTsxSnvmBUIeS0`, tabs "Cards" and "Upgrades") with the Google Sheets tools.
  Read it first, so the owner's own edits are kept.
  The owner edits the layout too: find rows by card name, and tick the "Implemented" checkbox (column F) once a card is in the game.
  The "Game Ideas" tab is brainstorming: don't build from it unless asked. Also update `docs/make_card_sheet.py`.
- If Google Sheets isn't connected, rebuild `BoatRogue_Cards.xlsx` with that script and send the file instead.
