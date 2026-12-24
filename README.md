<img src="icon.jpg" width="96" alt="">

# bootscreen-vga-hekate

[Русский](README.ru.md)

[![Release](https://img.shields.io/github/v/release/vystoria/bootscreen-vga-hekate)](https://github.com/vystoria/bootscreen-vga-hekate/releases/latest)
[![License](https://img.shields.io/github/license/vystoria/bootscreen-vga-hekate)](LICENSE)

Turn your Nintendo Switch boot logo into an old-school BIOS screen with your console’s real specs.

![BIOS-style boot screen showing Switch specs](preview.png)

## [⬇ Download the latest release](https://github.com/vystoria/bootscreen-vga-hekate/releases/latest)

## Holiday screens

| Halloween | New Year |
|---|---|
| ![Halloween boot screen](docs/halloween.png) | ![New Year boot screen](docs/newyear.png) |

The big year changes by itself: in December it shows the coming year, in January the current one.

## Screen styles

![All eight screen styles](docs/screens.png)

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
- Halloween and New Year screens that can switch on by themselves.
- Eight screen styles with a full-screen preview.
- Reads the model, firmware, memory, storage, SD card, Atmosphère version and emuMMC type.
- Lets you change the logo, the texts and add your own lines.
- Never throws away a boot logo you made or had before: it is kept as a backup.

## Install

You need a Switch that can already run hekate and homebrew.

1. Download `bootscreen-vga-hekate.nro` from the latest release.
2. Copy it to `sd:/switch/bootscreen-vga-hekate/`.
3. Open it from hbmenu. Press **X** to preview (**L/R** change the style, **A** keeps it, **B** goes back), then **A** to save the boot logo. Press **Y** to turn holidays on or off. Run it from emuMMC if you want the emuMMC firmware version.
4. In hekate, open **Options**, set **Auto Boot** to the entry you normally use, and set **Boot time delay** (for example, 3 seconds).

Without the delay the logo only flashes.

## Holidays

Press **Y** in the app. It saves your everyday picture and the holiday pictures to `sd:/config/bootscreen-vga-hekate/auto/` and installs a small Atmosphère background module. Reboot once to start it.

On every boot the module checks the console date and puts the matching picture in place, so you don’t need to open the app.

- hekate shows the logo before the module runs, so a change is visible from the **next** boot.
- It works when you boot into Atmosphère.
- The pictures are made in advance. After a firmware or Atmosphère update, or after editing `config.ini`, open the app and press **A**. The date in the bottom line is the day the picture was made.
- New Year pictures are prepared for five years ahead.
- If you put your own `bootlogo.bmp` there by hand, the module leaves it alone.
- The holiday art takes the place of the side logo, and long `line1`…`line4` are cut at about 38 characters.
- What the module did last is written to `sd:/config/bootscreen-vga-hekate/module.log`.

Press **Y** again to turn it off. To remove the module completely, delete `sd:/atmosphere/contents/4200000000B007AE/`. If the console has trouble booting after installing it, delete that folder with the SD card in a PC.

## Settings

The app creates `sd:/config/bootscreen-vga-hekate/config.ini` on first start. After editing it, start the app again and press **A**.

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
| `cfw` | `atmosphere` | Preset: `atmosphere`, `reinx`, `rajnx`, `sxos`. Sets name and copyright holder. Put it first. |
| `name` | `Atmosphere` | Name in the top line |
| `version` | auto | Version after the name. Empty hides it. |
| `holder` | `Team ReSwitched` | Copyright holder |
| `year` | `2018` | Copyright year |
| `logo` | `energystar` | `none`, `energystar`, `energystar_atmosphere`, `atmosphere` |
| `product` | auto | Console name |
| `firmware` | auto | Firmware version |
| `cpu` | auto | Processor line |
| `memory` | auto | Memory test line |
| `emmc` | auto | Internal storage size |
| `sd` | auto | SD card size |
| `secondary_master` | auto | emuMMC type or `None` |
| `secondary_slave` | `None` | Any text |
| `board_line` | auto | BIOS revision line. Empty hides it. |
| `bios_id` | auto | Bottom ID line. Empty hides it. |
| `monitor` | `vga` | `vga`, `vga_mono`, `green`, `amber`, `inverse`, `custom`, `halloween`, `newyear` |
| `color`, `highlight`, `background`, `logo_color` | gray, white, black, gray | Colors for `monitor = custom`: a VGA color name (`light_red`, `brown`, `light_cyan`…) or `#RRGGBB` |
| `holidays` | `off` | Switch holiday screens by date (`on` or `off`, same as **Y**) |
| `halloween_dates` | `10-24..11-01` | `MM-DD..MM-DD`, both days included |
| `newyear_dates` | `12-20..01-10` | `MM-DD..MM-DD`, may cross New Year |
| `hold` | `1` | Show the “Hold …” hint (`1` or `0`) |
| `hold_key` | `VOL DOWN` | Button in the hint |
| `hold_timing` | `on boot` | `on boot` or `now` |
| `bootloader` | `Hekate` | Bootloader name in the hint |
| `show_serial` | `0` | Show the console serial number (`1` or `0`) |
| `line1` … `line4` | empty | Your own text lines. With the serial shown and default bottom lines, only 3 fit. |
| `output` | `sdmc:/bootloader/bootlogo.bmp` | Where to save the picture |

“auto” means the value is read or built from your console.

## Restore the old logo

Turn holidays off first. In `sd:/bootloader/`, delete `bootlogo.bmp` and rename `bootlogo.bmp.bak` to `bootlogo.bmp`. Later pictures of your own are kept as `.bak2`, `.bak3` and so on. A backup exists only if you had a logo before.

## FAQ

**Does the picture update by itself?**
Only the holidays do. The specs are a still picture: run the app again after a firmware or Atmosphère update.

**A value is wrong. What can I do?**
Set it by hand in `config.ini`, for example `sd = 512G`.

**Will my serial number be visible?**
Only if you set `show_serial = 1`. Keep that in mind before sharing photos.

## Build

Install [devkitPro](https://devkitpro.org/wiki/Getting_Started) with `switch-dev`, then run `make`. It builds the module from `sysmodule/` and packs it into the `.nro`.

The holiday drawings are in `art/`. After changing one, run `python3 tools/gen_holidays.py` (needs Pillow) and update the matching picture in `docs/`. PC tests: `make -f Makefile.host holiday_test && ./holiday_test`.

## Credits and license

A C port of the [bootscreennx](https://github.com/KnivezOfficial/bootscreennx) web generator that runs on the console itself. See [LICENSE](LICENSE) and [THIRD_PARTY.md](THIRD_PARTY.md). Not affiliated with Nintendo.
