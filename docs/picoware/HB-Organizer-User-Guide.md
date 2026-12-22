# HB Organizer

Version 0.1.0. A standalone, local-first pocket organizer for the Clockwork PicoCalc running PicoWare. Keep notes, track tasks, record dated journal entries and plan your day, entirely offline. Independent MIT implementation inspired by Satchel/OS productivity features, not a port of its GPL code.

## Install and start

Copy HB_Organizer.py into picoware/apps on the PicoWare SD card, safely eject and reinsert, and open Library > Applications > Custom. Minimum screen 240 x 240; designed for 320 x 320 PicoCalc. No firmware modifications, accounts or network.

## Main menu

Choose Notes, Tasks, Journal or Daily plan with Up/Down and Enter. The menu indicates how many records each category contains. Journal and Daily plan are ordered by date (oldest first). Notes and Tasks retain creation order.

## Add and edit

Choose the category, then press N to add. For Journal and Daily plan entries, enter a date in YYYY-MM-DD form and press Enter; valid dates range from 1900-01-01 to 2099-12-31. Enter the text and press Enter to confirm. The app reports Saved if data was written and verified. To edit an existing record, highlight the record and press Enter. Left/Right move the text cursor; Backspace erases a character. Back/Esc cancels unconfirmed edits. In the desktop simulator, Delete erases and Backspace acts as Back; verify the physical erase key on PicoCalc.

Example: Tasks > N > type "check sd card" > Enter. Press C to mark the selected task complete; the list shows [x]. Press C again to reopen it.

## Controls

| Key | Action |
|---|---|
| Up / Down | Navigate menu and record list |
| Enter / Center | Open category, edit or confirm |
| N | New record from list |
| C | Toggle the selected task's completion |
| D | Request deletion (confirmation required) |
| Left / Right | Move edit cursor |
| Backspace | Delete previous character |
| Back / Esc | Cancel or return to menu |
| Q | Exit from main menu |

To delete, highlight the record, press D, then Enter to confirm or Back to cancel. Changes are saved automatically only when confirmed.

## Storage and recovery

The app stores up to 80 records across all categories, each with 1-120 printable ASCII characters. A serialized size limit of 14500 characters also applies. Two alternating checksummed save slots, picoware/hborganizer-a.txt and picoware/hborganizer-b.txt, protect the last verified state. At launch the newest valid slot is loaded automatically. If both existing slots are invalid, the app preserves them and becomes read-only. Back up the original files before removing invalid data manually.

If saving fails, the previous in-memory record list and the preceding valid save remain intact; an unconfirmed edit remains available for retry. Do not store sensitive information: the files are plain text with a checksum, not encryption. Back up both slots regularly.

## Hardware checklist

- Create and edit a note; cancel an edit.
- Add, complete and reopen a task; confirm and cancel deletion.
- Add dated journal and plan entries; try an invalid date.
- Verify scrolling, text editing, screen layout and Back navigation.
- Save, exit, power cycle, and confirm records survive.
- Test with a backup SD card and synthetic records; never deliberately corrupt real data.
- Confirm offline operation and repeated launch/exit before Store submission.

## License and support

Free MIT software from Honey Badger Universe LLC. Complete license in source. Contact james@honeybadgeruniverse.com.
