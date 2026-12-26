# Satchel/OS Ready-to-Go application collection

Launch Home or type the app's short name. All applications work offline.

| Application | Purpose | Controls |
|---|---|---|
| RADIX | Unsigned 32-bit decimal, hex and binary conversion | D/H/B; Q exit |
| UNITDESK | Five fixed-point whole-unit conversions | 1–5; Q exit |
| DATEDESK | Signed elapsed-day interval, 1900–2099 | D; enter YYYYMMDD dates |
| RESISTOR | Four-band resistor decoder, multipliers 0–6 | R; three digits, then tolerance |
| FOCUS | Countdown 1–99 minutes; wraps safely across timer rollover | S; Space pause/resume; Q exit |
| WORKSHOP | Gear ratios and nominal metric spindle RPM (6.0 development) | G gear ratio, R RPM, Q exit |
| COURIER | Original three-level graphical delivery puzzle | Arrows/WASD; R reset; Q exit |

UnitDesk estimates pounds, miles and US gallons using rounded conversion factors;
exact inches/mm and feet/cm conversions are also included. Resistor Desk is for
identification, not a substitute for measuring components or electrical safety
checks. Courier Trail uses 160×160 graphics.

Built-in applications: Burrows Micro, RASH, file browser, editors, notes, planner,
todo, journal, habits, bookmarks, calculator, clock, sprite editor, BASIC,
Tiny C, HB PILOT, Forth, terminal, hardware tools, package tools, graphical
TesseraGrid, HB Galaga and HB Tetris. See USER_GUIDE.md and COMMANDS.md for
the rest of the native command set. No legacy starter demos are included.

Trial qualification: the original six standalone applications compiled against the
unmodified ABI; functional scripted host tests under ASan/UBSan passed; each
BITE image is below the 16 KiB module arena. Physical keyboard, LCD and BITE
loader acceptance remains required before commercial distribution.

## License
Copyright 2026 Honey Badger Universe LLC. All applications are GPL-3.0-only; see LICENSE. The external SDK and ABI retain MIT.

Workshop Desk uses whole positive inputs, rounds ratios to three decimals and RPM to a whole number. Calculations are mathematical only, not operating recommendations. The 6.0 app is not hardware qualified.
