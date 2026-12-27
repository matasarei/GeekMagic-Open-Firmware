# Cube Remix

[![Build and tests](https://github.com/matasarei/cube-remix/actions/workflows/ci.yml/badge.svg?branch=crystal-clock)](https://github.com/matasarei/cube-remix/actions/workflows/ci.yml)
[![Latest release](https://img.shields.io/github/v/release/matasarei/cube-remix)](https://github.com/matasarei/cube-remix/releases/latest)
[![Try it in 3D](https://img.shields.io/badge/try_it-in_3D-ffb95e)](https://matasarei.github.io/cube-remix/)
[![Device: HelloCubic Lite, ESP8266](https://img.shields.io/badge/device-HelloCubic_Lite_(ESP8266)-4a90c2)](#before-you-start)
[![License: GPLv3](https://img.shields.io/badge/license-GPLv3-blue)](LICENSE)

Custom firmware for the **HelloCubic Lite**, the little desk clock with a glass cube. It turns the cube into a large, calm clock that knows the weather, the moon and the special days.

[![Three cubes: rain, a lava lamp and the Earth](docs/preview.jpg)](https://matasarei.github.io/cube-remix/)

**[Try it in 3D](https://matasarei.github.io/cube-remix/)** in your browser. The page runs the same drawing code as the clock.

## What it does

- **Large clock** that you can read across the room, with the date and the temperature.
- **Living weather**: sun, clouds, rain, snow, fog and storms move above the time. At night you see the real phase of the moon.
- **Special days** come by themselves: New Year with fireworks at midnight, Halloween, Lunar New Year, your own birthdays and more. Christmas, Easter and Saint Nicholas are a separate choice, off at first.
- **Photos**: add your own on a web page. They can take turns with the clock, a random one each time.
- **Demos**: Matrix, Fire, Earth with day and night, Game of Life, Northern lights, Lava lamp and Galaxy.
- **Quiet nights**: from the hour you choose, the picture gets darker and warmer.
- **Black is see-through**: everything is drawn on black, so it seems to float in the glass.

### Live demos instead of GIFs

The original firmware plays GIF files. Cube Remix does not play GIFs: it calculates every picture of a demo while you watch. That is better in several ways:

- **No loop.** A GIF repeats the same few seconds. The lava, the fire and the Game of Life go on and are different every time.
- **Real data.** The Earth shows day and night as they are now.
- **Made for the glass.** The demos fill the screen, their black is really black, and they follow your brightness at night.
- **Hardly any space.** One GIF can take more than 100 KB. The whole Galaxy needs about 4 KB, so the storage is free for your photos.

The price: you cannot add your own animations, only photos. GIFs that the original firmware left on the clock stay there. `curl http://<address of your clock>/gifs` lists them, and with `-d do=remove` they are deleted for good, so save the ones you like first.

You set everything on the clock's own page. There is no account and no app. The clock sends the position of your city to [Open-Meteo](https://open-meteo.com) to get the weather, and asks `pool.ntp.org` for the time. Your photos and dates stay on the clock.

## Before you start

> [!WARNING]
> **You install this at your own risk.** The USB-C port of the cube only gives power. If an update goes wrong in a way the clock cannot repair, you have to open the case and connect a serial adapter.

- Keep the clock on a stable power supply during an update.
- Made for and tested on the **HelloCubic Lite** with the original firmware 7.0.17. The SmallTV Ultra has similar hardware, but nobody has tried this version on it.

## Install

Please read [Before you start](#before-you-start) first.

1. Download `cube-remix-v….bin` from the [latest release](https://github.com/matasarei/cube-remix/releases/latest).
2. Open `http://<address of your clock>/update` and choose the file. You only need this one. The files of the original firmware stay on the clock, so do not upload a file system.
3. The clock restarts. If it does not know your Wi-Fi, it shows what to do: join the network `CubeRemix` with the password `$str0ngPa$$w0rd`, open `http://192.168.4.1` and enter your Wi-Fi.
4. Open the address that the clock shows, choose your city and press Save.

Later versions are installed the same way, on the page **Wi-Fi and firmware**. The clock checks the file first and refuses one that is damaged or too large.

### Back to the original firmware

The original program is the first part of the [backup](backup/hellocubic-lite). Cut it out and install it on the same update page:

```bash
head -c 498352 backup/hellocubic-lite/7.0.17_backup_full.bin > stock-7.0.17.bin
```

This was tested on a real clock: the original came back with its files and settings.

### If something goes wrong

After several failed starts in a row the clock starts in **rescue mode**. It opens the same Wi-Fi network as above and shows the address where you can install another version.

## Settings page and safety

Everybody in your Wi-Fi can open the clock's page and change things, so use it only in a network you trust. Other websites cannot change anything on the clock. Do not make it reachable from the internet.

## For developers

| Folder | What is in it |
| --- | --- |
| `lib/ClockFace` | everything that draws; runs on the clock and on a computer |
| `src`, `include` | Wi-Fi, time, weather, settings, photos and updates |
| `web` | the pages of the clock; the build packs them into the program |
| `docs` | the 3D page; `docs/build.sh` compiles the drawing code for the browser |
| `test/native` | tests of the settings, the weather, updates and the screen output |
| `test/drawing` | tests of everything that draws |

To build the program yourself, get [PlatformIO](https://docs.platformio.org/en/latest/core/installation/index.html):

```bash
git clone https://github.com/matasarei/cube-remix.git
cd cube-remix
pio run
```

The result is `.pio/build/esp12e/firmware.bin`. The program must stay **under 520,192 bytes**, otherwise the next update does not fit beside it.

The tests run on a computer, after the first `pio run`:

```bash
head -c 498352 backup/hellocubic-lite/7.0.17_backup_full.bin > stock.bin
test/native/run.sh .pio/build/esp12e/firmware.bin stock.bin
pip install pillow && test/drawing/run.sh
pio check --fail-on-defect high
```

GitHub runs the same tests for every push. For a tag like `v2.0.0` it also prepares a release with the tested file, as a draft that is published after a try on a real clock. They cannot replace a look at a real clock: Wi-Fi, speed and the picture in the glass are tested by hand.

To see the 3D page on your computer, run `python3 -m http.server -d docs` and open `http://localhost:8000`.

## Based on

This is a fork of **[GeekMagic Open Firmware](https://github.com/Times-Z/GeekMagic-Open-Firmware)** by [Times-Z](https://github.com/Times-Z), who found out how the device works and made the first open firmware for it. Thank you!

Its documentation also covers the hardware used here:

- [Teardown](https://github.com/Times-Z/GeekMagic-Open-Firmware#teardown)
- [Screen and pin wiring](https://github.com/Times-Z/GeekMagic-Open-Firmware#screen-hardware-configuration)
- [How the screen works](https://github.com/Times-Z/GeekMagic-Open-Firmware#how-the-screen-works)
- [Backup and restore over a serial adapter](https://github.com/Times-Z/GeekMagic-Open-Firmware/blob/main/backup/readme.md)

This project is not connected to GeekMagic, the maker of the clock.

## License

[GPLv3](LICENSE), like the original.

The fonts keep their own licence, the SIL Open Font License 1.1: [Barlow](lib/ClockFace/FONT-LICENSE-OFL.txt) for the clock and [M PLUS 1 Code](lib/ClockFace/MATRIX-FONT-LICENSE-OFL.txt) for the Matrix signs.
