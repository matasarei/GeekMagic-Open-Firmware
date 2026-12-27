# Instructions for agents

Cube Remix is firmware for the HelloCubic Lite, a desk clock with a glass cube: ESP8266, 240 x 240 screen, 4 MB flash. The [readme](readme.md) says what it does and how to build it. This file says how to work on it.

## Never do this

- **Never install on a clock without a yes from its owner**, each time. The USB-C port only gives power, so a bad update means opening the case.
- **Never rename** `/crystal-clock.json`, `/crystal-clock.new` or the value of `KV_SALT_STR`. They look like old names, but a change erases the settings and the Wi-Fi password of every clock.
- **Never format the storage and never upload a file system image.** The files of the stock firmware must survive, so that one file brings it back. Delete files on a clock only if the owner asked for it.
- **Never commit private data.** The repository is public: no addresses in a home network, city, birthdays, Wi-Fi names, passwords, or dumps of somebody's own clock.
- Do not remove the "GeekMagic Open Firmware" notices from the source files. The GPL needs them.

## Limits of the device

- The program must stay **under 520,192 bytes**, or it cannot be installed over Wi-Fi. v2.0.0 leaves only 1.7 KB. Say what a new feature costs before you build it, and what could go to make room.
- About 15 KB of memory is free while it runs. All scenes, demos and photos share one buffer of `kBufBytes` (14,400 bytes); a `static_assert` checks each of them.
- A picture should take about 50 ms. Call `yield()` every few milliseconds, or the Wi-Fi suffers.
- Do not use `%f` (prints nothing here), `strtod` (+9 KB, use `parseNumber()`), `powf`, `expf` and similar, or HTTPS. Prefer whole numbers.
- Draw a line while the one before is being sent: `ScreenFeed` and `feedScreen()`.
- Changes to the backlight need a test on a real clock, by ear too. They have caused noise in power supplies and trouble with the Wi-Fi.

## Where things belong

- `lib/ClockFace` draws. It must compile without Arduino, because the tests and the 3D page use it as well.
- `src/clock` has the time, weather, settings and photos. `ClockData.cpp` is free of Arduino, so that it can be tested.
- `web` has the two pages. The build packs them; do not edit `settings_page.h`, `gallery_page.h` or `project_version.h`.
- `pictures.h`, `fonts.h`, `matrix_font.h` and `earth_map.h` are generated. Do not edit the data by hand.
- `docs` is the 3D page on GitHub Pages. After a change to a scene that it shows, run `docs/build.sh` and commit `clock.wasm`.

A new setting needs: `ClockData.h` with a default, `valid()` and `parseSettings()` in `ClockData.cpp`, `writeSettings()` in `ClockApp.cpp`, `sendStatus()` and saving in `ClockPage.cpp`, the page, and a test. Older settings files do not have it, so the default must fit.

A new scene needs: the `Holiday` list in `scene.h` (add at the end), its date in `activeHoliday()`, the list in `drawScene()`, `PREVIEWS` in `ClockApp.cpp`, a button in `settings.html`, and a test of the date and the days around it.

## How it should look

- Large, bold and bright, but calm. No flicker, no blur, no stretched shapes.
- The background is black, because black is see-through in the glass. Dark grey is not black.
- Emoji-like pictures stand still. Only the background behind them moves.
- Demos are calculated, not played. Show real data where there is some, like the sun on the Earth.
- Pages work like an iPhone app: back at the top left, large buttons, clear words. Show a number only if it helps the user to decide something.
- Church holidays are off by default.

**Show a picture of a new design before you build it in, and a preview before you install it.** The owner chooses.

## Tests

Run all of this before a commit. The commands are in the readme under "For developers".

1. `pio run`, and check the size of `firmware.bin`
2. `test/native/run.sh`
3. `test/drawing/run.sh`
4. `pio check --fail-on-defect high`

- The tests must also run on Linux with g++, not only on a Mac.
- A new feature gets a test, and a test must fail when the feature is broken. Try that once.
- After making something faster, compare the pixels with the old version.
- Computer tests say nothing about Wi-Fi, speed and the picture in the glass. Say plainly what was not tested on a real clock.

## Installing on a clock

After the yes of the owner:

1. Check the SHA-256 of the file and that `ping` loses nothing. Save `/clock.json` and `/photos`.
2. `curl -H 'Expect:' -F "firmware=@FILE;type=application/octet-stream" http://ADDRESS/update` must answer `200`.
3. Wait for `/clock.json`, then compare: settings and photos the same, the new version, no `problem`.
4. Watch `free`, `largest`, `frame` (the slowest picture in ms) and `wifiDrops`.

The owner may use the settings page at the same time. If you change a setting for a test, check that it is still yours before you put it back.

## Commits and releases

- Collect small changes and commit them as a few larger ones. Push only when the owner says so.
- Messages: `feat:`, `fix:`, `docs:`, `ci:`, `test:`, `refactor:`, and what changed for the user. End with `Assisted-by: <tool>`. No `Co-Authored-By` and no session links.
- Work happens on `crystal-clock`. `main` and `develop` are from the original project; leave them alone.
- Versions are our own since v2.0.0: v2.0.1 for fixes, v2.1.0 for something new, v3.0.0 if settings are lost.

A release:

1. Push the commits and wait until the CI is green.
2. Push a tag like `v2.0.1`. The CI builds a **draft** release with the firmware.
3. Download that file and, after a yes, install it on a real clock.
4. If all is well, add short notes and publish. Never move a tag that is public; make a new version.

## Working with the owner

- Use short, simple English, and say first what matters.
- Ask before anything that is public, cannot be undone, or goes further than what was asked. Then name the exact step.
- Report mistakes and open questions plainly, also your own.
- Prefer the simple solution. The calendar connection was dropped because it was too complicated; do not bring it back.
