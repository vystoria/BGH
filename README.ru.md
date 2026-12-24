# bootscreen-vga-hekate

[English](README.md)

[![Release](https://img.shields.io/github/v/release/vystoria/bootscreen-vga-hekate)](https://github.com/vystoria/bootscreen-vga-hekate/releases/latest)
[![License](https://img.shields.io/github/license/vystoria/bootscreen-vga-hekate)](LICENSE)

Сделай из заставки Nintendo Switch экран старого BIOS с настоящими характеристиками твоей консоли.

![Заставка в стиле BIOS с характеристиками Switch](preview.png)

## [⬇ Скачать последнюю версию](https://github.com/vystoria/bootscreen-vga-hekate/releases/latest)

## Возможности

- Работает прямо на консоли. ПК и сайт не нужны.
- Сама читает модель, прошивку, память, накопитель, SD-карту, версию Atmosphère и тип emuMMC.
- Можно поменять логотип и тексты, добавить свои строки.
- Сохраняет копию старой заставки.

## Установка

Нужен Switch, на котором уже работают hekate и homebrew.

1. Скачай `bootscreen-vga-hekate.nro` из последнего релиза.
2. Положи в `sd:/switch/bootscreen-vga-hekate/`.
3. Запусти из hbmenu. **X** открывает превью (**L/R** меняют монитор, **B** назад), **A** сохраняет. Запускай из emuMMC, если нужна версия прошивки emuMMC.
4. В hekate открой **Options**, в **Auto Boot** выбери пункт, который обычно загружаешь, и задай **Boot time delay** (например, 3 секунды).

Без задержки логотип только мелькнёт.

## Настройки

При первом запуске создаётся `sd:/config/bootscreen-vga-hekate/config.ini`. После правки запусти программу снова и нажми **A**.

- Только латиница.
- Комментарии пиши отдельной строкой, начиная с `#`.
- Текст между `_подчёркиваниями_` станет белым.

```ini
logo = energystar_atmosphere
line1 = Owner : Player
line2 = Press _DEL_ to enter SETUP
```

| Ключ | По умолчанию | Что делает |
|---|---|---|
| `cfw` | `atmosphere` | Пресет: `atmosphere`, `reinx`, `rajnx`, `sxos`. Задаёт название и автора в копирайте. Ставь первым. |
| `name` | `Atmosphere` | Название в верхней строке |
| `version` | авто | Версия после названия. Пустое значение скрывает её. |
| `holder` | `Team ReSwitched` | Автор в строке копирайта |
| `year` | `2018` | Год в строке копирайта |
| `logo` | `energystar` | `none`, `energystar`, `energystar_atmosphere`, `atmosphere` |
| `product` | авто | Название консоли |
| `firmware` | авто | Версия прошивки |
| `cpu` | авто | Строка процессора |
| `memory` | авто | Строка проверки памяти |
| `emmc` | авто | Объём встроенной памяти |
| `sd` | авто | Объём SD-карты |
| `secondary_master` | авто | Тип emuMMC или `None` |
| `secondary_slave` | `None` | Любой текст |
| `board_line` | авто | Строка BIOS Revision. Пустое значение скрывает её. |
| `bios_id` | авто | Нижняя строка-идентификатор. Пустое значение скрывает её. |
| `monitor` | `vga` | `vga`, `vga_mono`, `green`, `amber` |
| `hold` | `1` | Показывать подсказку «Hold …» (`1` или `0`) |
| `hold_key` | `VOL DOWN` | Кнопка в подсказке |
| `hold_timing` | `on boot` | `on boot` или `now` |
| `bootloader` | `Hekate` | Название загрузчика в подсказке |
| `show_serial` | `0` | Показывать серийный номер консоли (`1` или `0`) |
| `line1` … `line4` | пусто | Свои строки. Если включён серийный номер и обе нижние строки, помещаются только 3. |
| `output` | `sdmc:/bootloader/bootlogo.bmp` | Куда сохранить картинку |

«авто» значит, что значение читается или собирается из данных консоли.

## Как вернуть старый логотип

В `sd:/bootloader/` удали `bootlogo.bmp` и переименуй `bootlogo.bmp.bak` в `bootlogo.bmp`. Копия есть, только если логотип был раньше.

## Вопросы и ответы

**Картинка обновляется сама?**
Нет, это обычное изображение. Запусти программу снова после обновления прошивки или Atmosphère.

**Значение определилось неверно. Что делать?**
Задай его вручную в `config.ini`, например `sd = 512G`.

**Будет ли виден серийный номер?**
Только при `show_serial = 1`. Учти это, прежде чем выкладывать фото.

## Сборка

Установи [devkitPro](https://devkitpro.org/wiki/Getting_Started) с `switch-dev` и запусти `make`.

## Благодарности и лицензия

C-порт веб-генератора [bootscreennx](https://github.com/KnivezOfficial/bootscreennx), который работает прямо на консоли. См. [LICENSE](LICENSE) и [THIRD_PARTY.md](THIRD_PARTY.md). Проект не связан с Nintendo.
