<img src="icon.jpg" width="96" alt="">

# BGH

[Русский](README.ru.md)

[![Release](https://img.shields.io/github/v/release/vystoria/BGH)](https://github.com/vystoria/BGH/releases/latest)
[![License](https://img.shields.io/github/license/vystoria/BGH)](LICENSE)

Turn your Nintendo Switch boot logo into an old-school BIOS screen with your console’s real specs. Two layouts: the classic Award-style BIOS and an AMI POST-style screen.

![BIOS-style boot screen showing Switch specs](preview.png)

## [⬇ Download the latest release](https://github.com/vystoria/BGH/releases/latest)

## Holiday screens

| Halloween | New Year |
|---|---|
| ![Halloween boot screen](docs/halloween.png) | ![New Year boot screen](docs/newyear.png) |

The big year changes by itself: in December it shows the coming year, in January the current one.

## Screen styles

![All eight screen styles](docs/screens.png)

## Layouts

Pick **Layout** in the app (or `layout` in `config.ini`):

- **Classic** (default) — the Award-style BIOS screen with the Energy Star logo and the eight VGA / holiday themes above.
- **AMI POST** — an AMI POST-style screen with the AMI logo, in any of the six color themes:

![AMI POST-style boot screen](docs/ami.png)

The AMI layout takes the color theme (`vga`, `vga_mono`, `green`, `amber`, `inverse`, `blue`; **Color Theme** in the menu). Holiday pictures, the side logo, the serial number and `line1`–`line4` do not apply there, and holiday switching is off while it is selected. The console data, copyright lines, Hold hint and `board_line` / `bios_id` still work.

![AMI POST color themes](docs/ami-themes.png)

With **AMI POST** selected the app menu switches to an AMIBIOS **BIOS SETUP UTILITY** style with a preview in the corner. The controls are the same as in the classic menu: **Up/Down** select a row, **Left/Right** change it, **A** saves.

![AMI-style setup menu](docs/ami-setup.png)

The `Speed` line shows the CPU clock read from the system when you save (so an overclock shows up). The core count is 4: the system only reports the 3 cores an app may use.

## What’s new in 1.4.1

- The AMI layout is closer to a real AMIBIOS: the `AMIBIOS(C)` banner, memory in MB and the `BIOS SETUP UTILITY` menu.
- Fixed outdated comments in the default `config.ini`.

## What’s new in 1.4.0

- Optional Energy Star logo on the AMI POST screen (**Energy Star** in the menu).
- Code cleanup.

## What’s new in 1.3.1

- The AMI menu now works like the classic one (**Left/Right** change, **A** saves) and has a preview.

## What’s new in 1.3.0

- Second layout: AMI POST-style screen (`Layout` in the app, `layout = ami`) with the six color themes.
- The `custom` theme is now called `blue` and is white on blue by default. Old configs keep working.

## What’s new in 1.2.0

- The project is now called **BGH**. Settings move to `sd:/config/BGH/` by themselves; you can delete the old `sd:/switch/bootscreen-vga-hekate/` folder.
- A new BIOS Setup style interface with a preview.

## What’s new in 1.1.0

- Halloween and New Year screens with automatic switching by date.
- New styles: monochrome VGA, green, amber, inverse, custom colors.
- Full-screen preview, and the chosen style is remembered.
- The app has its own icon.
- Fixed: a boot logo you replaced by hand is no longer overwritten without a backup.
- Fixed: the app no longer saves its own picture as the backup of your logo.
- Fixed: very long lines and a BOM in `config.ini`.

## Features

- Runs on the console. No PC or website needed.
- Two layouts: the classic Award-style BIOS and the AMI POST-style screen.
- Halloween and New Year screens that can switch on by themselves (classic layout).
- Eight screen styles with a full-screen preview.
- Reads the model, firmware, memory, storage, SD card, Atmosphère version and emuMMC type.
- Lets you change the logo, the texts and add your own lines.
- Never throws away a boot logo you made or had before: it is kept as a backup.

## Install

You need a Switch that can already run hekate and homebrew.

1. Download `BGH.nro` from the latest release.
2. Copy it to `sd:/switch/BGH/`.
3. Open it from hbmenu. **Up/Down** select a row, **Left/Right** change it, **A** saves, **X** opens the full-screen preview (**B** goes back), **Y** shows the console details, **+** exits. Run it from emuMMC if you want the emuMMC firmware version.
4. In hekate, open **Options**, set **Auto Boot** to the entry you normally use, and set **Boot time delay** (for example, 3 seconds).

Without the delay the logo only flashes.

## Holidays

Turn **Switch by date** on and press **A**. The app saves your everyday picture and the holiday pictures to `sd:/config/BGH/auto/` and installs a small Atmosphère background module. Reboot once to start it. Holiday switching belongs to the classic layout: while **Layout** is **AMI POST**, saving writes one AMI picture and removes the module flag (your holiday setting is kept in `config.ini` and works again when you switch back).

On every boot the module checks the console date and puts the matching picture in place, so you don’t need to open the app.

- hekate shows the logo before the module runs, so a change is visible from the **next** boot.
- It works when you boot into Atmosphère.
- The pictures are made in advance. After a firmware or Atmosphère update, or after editing `config.ini`, open the app and press **A**. The date in the bottom line is the day the picture was made.
- New Year pictures are prepared for five years ahead.
- If you put your own `bootlogo.bmp` there by hand, the module leaves it alone.
- The holiday art takes the place of the side logo, and long `line1`…`line4` are cut at about 38 characters.
- What the module did last is written to `sd:/config/BGH/module.log`.

To turn it off, set **Switch by date** to OFF and press **A**. To remove the module completely, delete `sd:/atmosphere/contents/4200000000B007AE/`. If the console has trouble booting after installing it, delete that folder with the SD card in a PC.

## Settings

The app creates `sd:/config/BGH/config.ini` on first start. After editing it, start the app again and press **A**.

- Use Latin characters only.
- Put comments on their own lines, starting with `#`.
- Wrap text in `_underscores_` to make it white.

```ini
logo = energystar_atmosphere
line1 = Owner : Player
line2 = Press _DEL_ to enter SETUP
```

| Key | Default | What it does |
|---|---|---|
| `layout` | `classic` | `classic` (Award-style BIOS) or `ami` (AMI POST-style screen). The AMI layout ignores `logo`, holidays, `show_serial` and `line1`–`line4` |
| `cfw` | `atmosphere` | Preset: `atmosphere`, `reinx`, `rajnx`, `sxos`. Sets name and copyright holder. Put it first. |
| `name` | `Atmosphere` | Name in the top line |
| `version` | auto | Version after the name. Empty hides it. |
| `holder` | `Team ReSwitched` | Copyright holder |
| `year` | `2018` | Copyright year |
| `logo` | `energystar` | Classic only: `none`, `energystar`, `energystar_atmosphere`, `atmosphere` |
| `product` | auto | Console name |
| `firmware` | auto | Firmware version |
| `cpu` | auto | Processor line |
| `cpu_speed` | auto | `Speed` line of the AMI layout. Default: current CPU clock read from the system |
| `cpu_count` | `4` | CPU cores on the AMI layout |
| `ami_energystar` | `0` | AMI layout only: Energy Star logo in the top right corner (`1` or `0`, **Energy Star** in the menu) |
| `memory` | auto | Memory test line. The AMI layout shows the detected value in MB |
| `emmc` | auto | Internal storage size |
| `sd` | auto | SD card size |
| `secondary_master` | auto | emuMMC type or `None` |
| `secondary_slave` | `None` | Any text |
| `board_line` | auto | BIOS revision line. Empty hides it. With `layout = ami`, auto adds `ACPI` (`Nintendo HAC-001-01 ACPI BIOS Revision …`). |
| `bios_id` | auto | Bottom ID line. Empty hides it. |
| `monitor` | `vga` | `vga`, `vga_mono`, `green`, `amber`, `inverse`, `blue`; Classic only: `halloween`, `newyear` |
| `color`, `highlight`, `background`, `logo_color` | `light_cyan`, `yellow`, `blue`, `white` | For `monitor = blue`: your own colors, as a VGA color name (`light_red`, `brown`…) or `#RRGGBB`. The menu then shows `CUSTOM` |
| `holidays` | `off` | Classic only: switch holiday screens by date (`on` or `off`, same as **Switch by date**) |
| `halloween_dates` | `10-24..11-01` | `MM-DD..MM-DD`, both days included |
| `newyear_dates` | `12-20..01-10` | `MM-DD..MM-DD`, may cross New Year |
| `hold` | `1` | Show the “Hold …” hint (`1` or `0`) |
| `hold_key` | `VOL DOWN` | Button in the hint |
| `hold_timing` | `on boot` | `on boot` or `now` |
| `bootloader` | `Hekate` | Bootloader name in the hint |
| `show_serial` | `0` | Classic only: show the console serial number (`1` or `0`) |
| `line1` … `line4` | empty | Classic only: your own text lines. With the serial shown and default bottom lines, only 3 fit. |
| `output` | `sdmc:/bootloader/bootlogo.bmp` | Where to save the picture |

“auto” means the value is read or built from your console.

## Restore the old logo

Turn holidays off first. In `sd:/bootloader/`, delete `bootlogo.bmp` and rename `bootlogo.bmp.bak` to `bootlogo.bmp`. Later pictures of your own are kept as `.bak2`, `.bak3` and so on. A backup exists only if you had a logo before.

## FAQ

**Does the picture update by itself?**
Only the holidays do (classic layout). The specs are a still picture: run the app again after a firmware or Atmosphère update.

**A value is wrong. What can I do?**
Set it by hand in `config.ini`, for example `sd = 512G`.

**Will my serial number be visible?**
Only if you set `show_serial = 1`. Keep that in mind before sharing photos.

## Build

Install [devkitPro](https://devkitpro.org/wiki/Getting_Started) with `switch-dev`, then run `make`. It builds the module from `sysmodule/` and packs it into the `.nro`.

The holiday drawings are in `art/`. After changing one, run `python3 tools/gen_holidays.py` (needs Pillow) and update the matching picture in `docs/`. PC tests: `make -f Makefile.host holiday_test && ./holiday_test`.

## Credits and license

A C port of the [bootscreennx](https://github.com/KnivezOfficial/bootscreennx) web generator that runs on the console itself. See [LICENSE](LICENSE) and [THIRD_PARTY.md](THIRD_PARTY.md). Not affiliated with Nintendo.

<p align="center"><img src="docs/vibecoded.jpg" width="300" alt="Absolute vibecoded"></p>
