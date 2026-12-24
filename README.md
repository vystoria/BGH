# bootscreen-vga-hekate

[Русский](README.ru.md)

[![Release](https://img.shields.io/github/v/release/vystoria/bootscreen-vga-hekate)](https://github.com/vystoria/bootscreen-vga-hekate/releases/latest)
[![License](https://img.shields.io/github/license/vystoria/bootscreen-vga-hekate)](LICENSE)

Turn your Nintendo Switch boot logo into an old-school BIOS screen with your console’s real specs.

![BIOS-style boot screen showing Switch specs](preview.png)

## [⬇ Download the latest release](https://github.com/vystoria/bootscreen-vga-hekate/releases/latest)

## Features

- Runs on the console. No PC or website needed.
- Reads the model, firmware, memory, storage, SD card, Atmosphère version and emuMMC type.
- Lets you change the logo, the texts and add your own lines.
- Backs up your original boot logo.

## Install

You need a Switch that can already run hekate and homebrew.

1. Download `bootscreen-vga-hekate.nro` from the latest release.
2. Copy it to `sd:/switch/bootscreen-vga-hekate/`.
3. Open it from hbmenu. Press **X** to preview (**L/R** change the monitor, **B** goes back), then **A** to save. Run it from emuMMC if you want the emuMMC firmware version.
4. In hekate, open **Options**, set **Auto Boot** to the entry you normally use, and set **Boot time delay** (for example, 3 seconds).

Without the delay the logo only flashes.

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
| `monitor` | `vga` | `vga`, `vga_mono`, `green`, `amber` |
| `hold` | `1` | Show the “Hold …” hint (`1` or `0`) |
| `hold_key` | `VOL DOWN` | Button in the hint |
| `hold_timing` | `on boot` | `on boot` or `now` |
| `bootloader` | `Hekate` | Bootloader name in the hint |
| `show_serial` | `0` | Show the console serial number (`1` or `0`) |
| `line1` … `line4` | empty | Your own text lines. With the serial shown and default bottom lines, only 3 fit. |
| `output` | `sdmc:/bootloader/bootlogo.bmp` | Where to save the picture |

“auto” means the value is read or built from your console.

## Restore the old logo

In `sd:/bootloader/`, delete `bootlogo.bmp` and rename `bootlogo.bmp.bak` to `bootlogo.bmp`. The backup exists only if you had a logo before.

## FAQ

**Does the picture update by itself?**
No. It is a static image. Run the app again after a firmware or Atmosphère update.

**A value is wrong. What can I do?**
Set it by hand in `config.ini`, for example `sd = 512G`.

**Will my serial number be visible?**
Only if you set `show_serial = 1`. Keep that in mind before sharing photos.

## Build

Install [devkitPro](https://devkitpro.org/wiki/Getting_Started) with `switch-dev`, then run `make`.

## Credits and license

A C port of the [bootscreennx](https://github.com/KnivezOfficial/bootscreennx) web generator that runs on the console itself. See [LICENSE](LICENSE) and [THIRD_PARTY.md](THIRD_PARTY.md). Not affiliated with Nintendo.
