# Changelog

[Русский](CHANGELOG.ru.md)

## 1.9.0

- Saving and **Restore Old Logo** now end with a result window: **A** reboots the console, **B** does it later. On Erista the reboot goes through hekate (`sd:/bootloader/update.bin`), so the logo can be seen.
- The menu shows whether the logo is installed. Until it is, the action is called **Install Boot Logo** and the boot delay starts at 3 seconds.
- **Restore Old Logo** is greyed out when there is nothing to undo.
- Simpler menu: the holiday date rows are gone (dates are in the **Holiday pictures** help, the pictures are in the full preview with **left/right**), and the AMI system information is shorter.
- Renamed rows: Color style, Hekate hint, Holiday pictures.
- Checking for an update no longer requires saving first.
- Fixed: a diagonal push of the stick changed the value of the neighbouring row.

## 1.8.0

- **Restore Old Logo** has a second answer: **Y** also turns the boot delay off (`bootwait=0`). hekate then boots at once without any boot logo; hold **VOL-** from power on for its menu.
- Update check and download are written to `sd:/config/BGH/update.log`, to see what went wrong.
- The update waits up to 30 seconds for a connection (was 15).

## 1.7.0

- New **Check for Update** item: updates the app from GitHub Releases (SHA-256 checked).
- **A** now changes the value or runs the item; only **SAVE SETUP** writes. **B** exits with a question, popups lost the confusing “(Y/N)”, the full preview shows how to leave it.
- Fixed: a hand-made `*.old` file could be deleted; our temporary name is now `*.bgh.old`.
- Fixed: `config.ini` is brought back if a save was cut off.
- Fixed: `cpu_speed = 1.02 GHz` showed 1 MHz.
- Fixed: the “reboot to start the module” note was never shown.
- Fixed: Restore Old Logo no longer forgets that there are unsaved changes.
- Unchanged pictures are not rewritten; ready-made holiday pictures are deleted when no longer needed; New Year is prepared for two seasons instead of five.

## 1.6.0

- New **Boot delay** row in both layouts: set hekate’s boot time delay (3–6 seconds) from the app. `hekate_ipl.ini` is changed only when you change it, and a backup is kept.
- New **Restore Old Logo** item: removes the BGH picture and holiday module and brings back your previous boot logo and delay.

## 1.5.3

- Fixed: `monitor = halloween` / `newyear` in `config.ini` saved a plain VGA picture.
- Fixed: just opening the app no longer installs or re-enables the holiday module.
- New Year screen: nothing overlaps the text any more.
- Tests moved to `test/`, version history moved to this file, third-party notices are now in English too.

## 1.5.2

- Better quality app icon.

## 1.5.1

- The new BGH logo is the app icon.

## 1.5.0

- The Classic layout and its menu are closer to a real Award BIOS.

## 1.4.1

- The AMI layout is closer to a real AMIBIOS: the `AMIBIOS(C)` banner, memory in MB and the `BIOS SETUP UTILITY` menu.
- Fixed outdated comments in the default `config.ini`.

## 1.4.0

- Optional Energy Star logo on the AMI POST screen (**Energy Star** in the menu).
- Code cleanup.

## 1.3.1

- The AMI menu now works like the classic one (**Left/Right** change, **A** saves) and has a preview.

## 1.3.0

- Second layout: AMI POST-style screen (`Layout` in the app, `layout = ami`) with the six color themes.
- The `custom` theme is now called `blue` and is light cyan on blue by default. Old configs keep working.

## 1.2.1

- The app screen refreshes after HOME and sleep.
- Safer saving of settings and file handling, faster rendering.

## 1.2.0

- The project is now called **BGH**. Settings move to `sd:/config/BGH/` by themselves; you can delete the old `sd:/switch/bootscreen-vga-hekate/` folder.
- A new BIOS Setup style interface with a preview.

## 1.1.0

- Halloween and New Year screens with automatic switching by date.
- New styles: monochrome VGA, green, amber, inverse, custom colors.
- Full-screen preview, and the chosen style is remembered.
- The app has its own icon.
- Fixed: a boot logo you replaced by hand is no longer overwritten without a backup.
- Fixed: the app no longer saves its own picture as the backup of your logo.
- Fixed: very long lines and a BOM in `config.ini`.
