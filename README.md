# Charmera EX

![Charmera EX](assets/banner.png)

**Unofficial custom firmware for the Kodak Charmera keychain camera.** Film looks, borders and
frames, photo effects and interface themes, loaded from the SD card at every boot.

> **Not affiliated with or endorsed by Kodak, GeneralPlus or the camera's maker.** Changing
> firmware can leave a camera unbootable and may void its warranty. Use this at your own risk.

> *A note from the author:* I used an LLM (Claude) to reverse-engineer the firmware, write the
> code and write these docs, and I tested the results on my own cameras.

Charmera EX is based on [charmera-film-mods](https://github.com/Hyperlite-Media/charmera-film-mods)
by Hyperlite Media, which added the SD card loader, film looks, film borders and the settings
menu. See [Credits](#credits).

## What it adds
**Looks**
- **16 film looks** in place of the stock filters, each with its own color, contrast, sharpness
  and exposure: Gold 200, Portra 160/400/800, Ektar 100, UltraMax 400, ColorPlus 200,
  Ektachrome E100, Kodachrome 64, Vision3 500T, Tri-X 400, BW400CN, plus Coral, Honey, Teal and
  Violet
- **Settings menu** in photo mode (press PLAY): exposure, contrast, fade, saturation, warmth,
  white balance, sharpness, border, flash, burst, lottery, grain and PIXEL

**On saved photos**
- **Borders:** a film edge with sprocket holes, the film's name and the frame number, or one of
  the camera's four built-in frames (film strip, retro desktop, pixel stickers, 1987 camera)
- **PIXEL modes:** two-tone black/white, red, blue and amber, an ordered dither, and a four-green
  handheld-console look, all previewed live
- **Color lottery:** every photo gets a new random color interpretation, previewed live
- **Film grain**, **burst** (up to 5 shots per press) and **JPEG quality 92** (stock is 85)

**Interface**
- **13 themes** for the yellow interface: azure, mint, sakura, grape, cherry, silver, GB green,
  and the patterns rainbow, sunset, candy stripes, polka dots and gingham. Change them with
  THEME on the camera's Settings page.
- Boot straight to photo mode, flash auto/on/off, button clicks off

## Which cameras
Charmera cameras shipped with one of two firmware builds, depending on their image sensor. Every
build reports the same version, `202505201029`.

| Build | Sensor | Status |
|---|---|---|
| **v012** | OmniVision OV9732 (later cameras, including the Millennium Edition) | **supported**, tested on a camera |
| **v008** | SuperPix SP140A-class (first cameras) | **experimental**: built and emulator-tested, not yet run on a camera |

To tell which one your camera needs, run `python3 tools/which_build.py` on a photo it took on its
**original** firmware. Flashing the wrong build leaves photo and video mode frozen until you
flash the right one.

## Install
See [docs/INSTALL.md](docs/INSTALL.md). In short: you build an install file from the public
firmware image for your camera's build (or your own dump), and the camera's own SD updater
installs a small loader. After that the camera runs `HACK.BIN` from the card at every boot, so
removing that file turns Charmera EX off. [docs/RESTORE.md](docs/RESTORE.md) goes back to
factory firmware.

**Always update the card with a card reader,** not through the camera's USB connection. In the
camera's USB disk mode, changed files can be left truncated and the card's file system damaged.
If the camera looks completely stock, `HACK.BIN` is missing, damaged or for the other build:
it checks itself and does nothing rather than run damaged.

## Using it
- **Photo mode:** up/down switch films. PLAY opens the settings menu: up/down change a value,
  PLAY moves to the next row, SHUTTER closes and saves. The last row opens the gallery.
- **Settings page:** THEME (page 2, where FORMAT was) switches to the next theme on each press.
- **HACK.INI** on the card holds every setting, with explanations. Edit it on a computer; no
  rebuild needed. **HACKLOG.TXT** says what was applied at the last boot, starting with the
  version.

## Build from source
Needs `arm-none-eabi-gcc` on your PATH (Arm GNU Toolchain 15.2 is what releases are built with)
and Python 3. The emulator tools also need `pip install unicorn capstone pillow`.

```bash
python3 build_payload.py --fw v012 -o build/v012/HACK.BIN
```
```bash
python3 build_payload.py --fw v008 -o build/v008/HACK.BIN
```

Run a payload against the real firmware in the emulator before trying it on a camera (it uses
`charmera_loader.bin` from `build.py`):

```bash
python3 tools/emulate.py build/v012/HACK.BIN --ini HACK.INI
```

Firmware addresses for both builds are in `tools/fwaddrs.py`. What is known about the camera is in
[docs/NOTES.md](docs/NOTES.md) and [docs/PORTING_V012.md](docs/PORTING_V012.md).

### Rules for payloads
- ARMv4 only (`-mcpu=arm7tdmi`); the build script sets this.
- No static tables of pointers: only the GOT is relocated. Use `char name[n][len]` tables for
  strings, and integer tables freely.
- Up to 64 KB including `.bss`. `HACK.BIN` is always padded to 64 KB, so updating it never
  changes its size.
- Check an instruction is what you expect before patching it (`patch32` does).

## Files
- `loader.S`, `build.py`: the SD card loader, and the firmware image built from a factory image
- `tools/make_sd_update.py`, `tools/emulate_updater.py`: the SD card install and restore files,
  and their emulator check
- `tools/which_build.py`: which build a camera needs, from one of its photos
- `tools/emulate.py`, `tools/emulate_loader.py`: run the payload and the loader in an emulator
- `tools/fwaddrs.py`: every firmware address, per build
- `flasher/`: read and write the flash chip through an Adafruit Trinket M0
- `mods/film.c`: film looks, on-screen names, settings menu, flash control, borders
- `mods/border.c`, `mods/frames.c`: the film border, and the camera's built-in frames
- `mods/extras.c`, `mods/pixel.c`: color lottery, grain, burst, date stamp, PIXEL modes
- `mods/theme.c`: interface themes and the THEME row on the Settings page
- `mods/presets.c`, `mods/sounds.c`, `mods/boot.c`, `mods/keys.c`, `mods/language.c`,
  `mods/restore.c`: stock-filter presets, sounds, boot to photo mode, key hook, language lock,
  factory restore

## Credits
- **[charmera-film-mods](https://github.com/Hyperlite-Media/charmera-film-mods)** by Hyperlite
  Media: the loader, film looks, film border and menu that Charmera EX grew from (MIT).
- **[the-dumping-grounds](https://github.com/the-dumping-grounds)**: the public v006, v008_test and
  v012 firmware images.
- **kpark9662**, in charmera-film-mods issue #1: identified the OV9732 sensor in later cameras.
- The banner is set in **Sazanami Gothic** (`assets/make_banner.py` draws it).

## License
Everything written for Charmera EX is under the **Zero-Clause BSD license (0BSD)**: use it for
anything, with no conditions. Code that comes from charmera-film-mods stays under its original
**MIT license**, so keep Hyperlite Media's notice if you copy that code. Details are in
[LICENSE](LICENSE).

Neither covers Kodak's or GeneralPlus's firmware, names or trademarks. Film stock names identify
the look each mode imitates. No firmware images are included or distributed here.
