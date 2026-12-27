<img src="docs/banner.png" width="100%" alt="BGH: a BIOS boot screen for Nintendo Switch">

# BGH

[Русский](README.ru.md)

[![Release](https://img.shields.io/github/v/release/vystoria/BGH)](https://github.com/vystoria/BGH/releases/latest)
[![License](https://img.shields.io/github/license/vystoria/BGH)](LICENSE)

Turn your Nintendo Switch boot logo into an old-school BIOS screen with your console’s real specs. Two layouts: the classic Award-style BIOS and an AMI POST-style screen.

![BIOS-style boot screen showing Switch specs](docs/preview.png)

## [⬇ Download the latest release](https://github.com/vystoria/BGH/releases/latest)

## Two layouts

Switch with the **Layout** row in the app. Both menus have the same controls: **Up/Down** select a row, **Left/Right** change it. **A** changes the value or runs the item; nothing is written until you choose **Install Boot Logo** (called **Save Changes** once installed). The app then offers to reboot so you can see the result; you do not have to.

| | Boot picture | App menu |
|---|---|---|
| **Classic** (Award, default) | ![Award BIOS screen](docs/classic.png) | ![CMOS Setup Utility menu](docs/classic-setup.png) |
| **AMI POST** | ![AMI POST screen](docs/ami.png) | ![BIOS SETUP UTILITY menu](docs/ami-setup.png) |

## Classic themes and holidays

![All Classic screen styles](docs/screens.png)

Halloween and New Year switch on by date. The big year updates itself: in December it is the coming year, in January the current one.

| Halloween | New Year |
|---|---|
| ![Halloween screen](docs/halloween.png) | ![New Year screen](docs/newyear.png) |

## AMI POST themes

![AMI POST color themes](docs/ami-themes.png)

Holiday pictures, the side logo, the serial number and `line1`–`line4` do not apply to AMI. The Energy Star logo is turned on with the **Energy Star** row.

On both layouts the CPU clock is read from the system when you save (so an overclock shows up). The core count is 4: the system only reports the 3 cores an app may use.

## Changelog

See [CHANGELOG.md](CHANGELOG.md).

## Features

- Runs on the console. No PC or website needed.
- Updates itself from GitHub, only when you ask.
- Two layouts: the classic Award-style BIOS and the AMI POST-style screen.
- Halloween and New Year screens that can switch on by themselves (classic layout).
- Eight screen styles with a full-screen preview.
- Reads the model, firmware, memory, storage, SD card, Atmosphère version and emuMMC type.
- Lets you change the logo, the texts and add your own lines.
- Never throws away a boot logo you made or had before: it is kept as a backup.
- Sets hekate’s boot delay right from the app.
- Brings your old boot logo and delay back with one menu item.

## Install

You need a Switch that can already run hekate and homebrew.

1. Download `BGH.nro` from the latest release.
2. Copy it to `sd:/switch/BGH/`.
3. Open it from hbmenu. **Up/Down** select a row, **Left/Right** change it, **A** selects, **X** opens the full-screen preview (**B** goes back), **Y** shows the console details, **+** or **B** exits. Run it from emuMMC if you want the emuMMC firmware version.
4. In hekate, open **Options** and set **Auto Boot** to the entry you normally use.
5. In BGH, choose **Install Boot Logo**. **Boot delay** starts at 3 seconds; you can raise it.

Without the delay the logo only flashes.

## Boot delay

The **Boot delay** row is hekate’s **Boot time delay**, so you don’t have to open hekate’s options to change it. It works in both layouts.

- Values: 3 to 6 seconds. At least 3, so you have time to see the logo and to press **VOL-** for the hekate menu. No delay at all is offered only by [Restore Old Logo](#restore-the-old-logo).
- `sd:/bootloader/hekate_ipl.ini` is changed only if you changed this row and saved. Only the `bootwait` lines are touched; the previous file is saved next to it as `hekate_ipl.ini.bgh.bak`.
- If the Auto Boot entry has its own `bootwait`, hekate uses that one, so the app changes it too. Entries in `bootloader/ini/` are not edited.
- Auto Boot itself is never changed. While it is off, the delay does nothing.

## Holidays

Turn **Holiday pictures** on and save. The app saves your everyday picture and the holiday pictures to `sd:/config/BGH/auto/` and installs a small Atmosphère background module. Reboot once to start it. Holiday switching belongs to the classic layout: while **Layout** is **AMI POST**, saving writes one AMI picture and removes the module flag (your holiday setting is kept in `config.ini` and works again when you switch back).

On every boot the module checks the console date and puts the matching picture in place, so you don’t need to open the app.

- hekate shows the logo before the module runs, so a change is visible from the **next** boot.
- It works when you boot into Atmosphère.
- The pictures are made in advance. After a firmware or Atmosphère update, or after editing `config.ini`, open the app and save. The date in the bottom line is the day the picture was made.
- New Year pictures are prepared for this season and the next one.
- If you put your own `bootlogo.bmp` there by hand, the module leaves it alone.
- The holiday art takes the place of the side logo, and long `line1`…`line4` are cut at about 38 characters.
- What the module did last is written to `sd:/config/BGH/module.log`.

To turn it off, set **Holiday pictures** to Disabled and save. To remove the module completely, delete `sd:/atmosphere/contents/4200000000B007AE/`. If the console has trouble booting after installing it, delete that folder with the SD card in a PC.

## Settings

The app creates `sd:/config/BGH/config.ini` on first start. After editing it, start the app again and save.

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
| `cpu_speed` | auto | CPU clock on both layouts. Default: current clock read from the system |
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
| `holidays` | `off` | Classic only: switch holiday screens by date (`on` or `off`, same as **Holiday pictures**) |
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

Choose **Restore Old Logo** in the menu, press **A** and confirm with **A**. The app:

- removes its holiday module and turns **Holiday pictures** off;
- puts back the newest boot logo that BGH had replaced. If there was none, it removes its own picture;
- writes back the boot delay you had before BGH changed it.

The app then offers to reboot, and the menu shows that the logo is not installed: **Install Boot Logo** puts it back (with a 3 second delay).

Press **Y** instead of **A** to do the same but turn the boot delay off (`bootwait=0`). hekate then boots at once and shows no boot logo at all, neither yours nor its own; hold **VOL-** from power on to open its menu. **Restore Old Logo** with **A** brings the old delay back.

A logo or a delay that you changed yourself afterwards is left alone. Your settings stay in `config.ini`, so you can come back any time.

By hand, with the SD card in a PC: delete `sd:/atmosphere/contents/4200000000B007AE/`, then in `sd:/bootloader/` delete `bootlogo.bmp` and rename the `bootlogo.bmp.bak` with the highest number to `bootlogo.bmp`.

## Updating

Choose **Check for Update** and press **A**. If there is a newer release, the app asks, downloads `BGH.nro`, checks its SHA-256, replaces itself and starts the new version. Settings are kept. Needs internet; nothing is checked unless you ask. If it fails, the old version stays: download the release by hand. The last check and download are written to `sd:/config/BGH/update.log`.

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
