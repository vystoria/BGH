# Сторонний код и ассеты

[English](THIRD_PARTY.md)

Проект — C-порт веб-генератора bootscreennx. Ниже перечислено, что откуда взято и под какой
лицензией распространяется.

## bootscreennx — MIT

- https://github.com/KnivezOfficial/bootscreennx (основа этого порта)
- Авторы: Sebastián Contreras, Harry Peach. Copyright (c) 2019.
- Цепочка: [sebascontre/bootscreen3ds](https://github.com/sebascontre/bootscreen3ds) →
  [HarryPeach/bootscreennx](https://github.com/HarryPeach/bootscreennx) →
  [D3fau4/bootscreennx](https://github.com/D3fau4/bootscreennx) →
  [KnivezOfficial/bootscreennx](https://github.com/KnivezOfficial/bootscreennx).

Что взято:

- `src/render.c`, `src/render.h` — перевод `assets/js/core.js` с JS на C: те же координаты,
  размеры экрана 1280×720, шрифт CP437 9×16, порядок отрисовки строк и логотипов.
- `src/sprites.h` — растровая копия `assets/img/symbols.png` (энергозвёзды и логотипы CFW).
- Пресеты CFW и тексты экрана (`src/render.c`).
- `test/reference/assets/{js/core.js,css,img,font}` — файлы апстрима без изменений, нужны только для
  пиксельного теста и в сборку `.nro` не попадают. `test/reference/index.html` — урезанная тестовая
  страница на основе апстрима, `test/reference/shoot.py` — свой скрипт проекта.

## Perfect DOS VGA 437 — Freeware

- Автор: Zeh Fernando, http://www.fatorcaos.com.br (2002–2003).
- `src/font437.h` — производное от шрифта (растр глифов).
- `test/reference/assets/font/*` — файлы шрифта из апстрима.

## jQuery — MIT

- `test/reference/assets/js/jquery.min.js`, только для тестов.

## American Megatrends logo

- `src/ami_logo.h` — логотип American Megatrends из официального SVG с Wikimedia Commons
  (`American_Megatrends_logo.svg`), растеризован в 384×102 и приведён к палитре VGA (#FF5555 / #FFFFFF).
- American Megatrends и логотип AMI — товарные знаки American Megatrends, Inc.; используются только
  для узнаваемого оформления альтернативного лаяута.

## Прочее

- hekate и Atmosphère — их авторам; логотипы принадлежат соответствующим проектам.
- Экран и оформление воспроизводят старый BIOS / заставку hekate и не связаны с Nintendo, EPA и American Megatrends.

## curl, zlib

Встроены в `.nro` для обновления из программы (`switch-curl`, `switch-zlib` от devkitPro).
curl: [лицензия](licenses/curl.txt). zlib: [лицензия zlib](https://zlib.net/zlib_license.html).
