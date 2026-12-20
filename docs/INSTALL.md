# Installing Charmera EX

This changes the camera's firmware—do it at your own risk. You'll need:
- a computer with Python 3 and the Arm GNU Toolchain (`arm-none-eabi-*` on `PATH`)
- a clone/download of this repository (for the helper scripts)
- a microSD card (FAT32, up to 32 GB) and a **card reader**

## 1. Find your camera's build
Copy a photo the camera took on its **original** firmware to your computer, then:

```bash
python3 tools/which_build.py PICT0001.jpg
```

- **v006/v008_test** (1,424-byte header with EXIF): SP140A-class cameras. Use the v008 image.
- **v012** (624-byte header, no EXIF): most likely an OmniVision OV9732 camera, including the
  Millennium Edition. Use the v012 image. At least one SP140A camera shipped with this header
  too, so if photo mode freezes after installing, switch to v008 (see
  [Troubleshooting](#troubleshooting)).

Photos taken after flashing another firmware can't tell you this. If unsure, see the sensor check in
[charmera-film-mods#1](https://github.com/Hyperlite-Media/charmera-film-mods/issues/1).

## 2. Get the firmware image
Charmera EX doesn't include Kodak's firmware. Download the image for your build:
- **v012:** `charmera-v012-2026-01-12-clean.bin` from
  [the-dumping-grounds/charmera-firmware-v012](https://github.com/the-dumping-grounds/charmera-firmware-v012)
- **v008:** `charmera-v008_test-2025-11-19.bin` from
  [the-dumping-grounds/charmera-firmware-v008_test](https://github.com/the-dumping-grounds/charmera-firmware-v008_test)

A 2 MB dump of your own camera's flash chip works too (`flasher/`). It's also the only way to keep
a copy of your camera's original firmware.

> [!WARNING]
> **Millennium Edition and other special editions:** installing replaces the camera's interface
> graphics and frames with the standard ones from the image, so the edition's own look (blue
> interface, its frames) is gone for good unless you dumped the chip first.

## 3. Build the install and restore files
Substitute `charmera-v008_test-2025-11-19.bin` if your camera is v008:

```bash
python3 build.py charmera-v012-2026-01-12-clean.bin
python3 tools/make_sd_update.py charmera_loader.bin
python3 tools/make_sd_update.py charmera-v012-2026-01-12-clean.bin --restore
```

`build.py` refuses any image that isn't one of the supported builds, unmodified. This gives you:
- `JH_5408<date>_<checksum>.bin`: the install file
- `JH_5408202505201029_<checksum>.bin`: the restore file. Keep it for [RESTORE.md](RESTORE.md).

Keep these files private: they contain Kodak's firmware.

Optional: check the install file on a simulated flash chip (needs `pip install unicorn capstone`):

```bash
python3 tools/emulate_updater.py JH_5408<date>_<checksum>.bin --flash charmera-v012-2026-01-12-clean.bin
```

## 4. Prepare the card
With the card in a card reader, copy these to the card's **root** (not inside DCIM), names
unchanged:
- the install file `JH_5408<date>_<checksum>.bin` (keep only **one** `JH_5408…` file on the card)
- `HACK.BIN` for your build (from the release's `v012` or `v008` folder)
- `HACK.INI`

## 5. Install
1. Charge the battery fully. A power cut during the update can leave the camera unbootable.
2. Put the card in the camera and switch it on. An "Upgrade" screen counts to 100%. Don't touch
   the camera until it reaches 100%.
3. At 100% the camera waits: hold the power button for about 2 seconds to switch it off.
4. Switch it on again. After the logo it opens in photo mode and shows the film's name.
5. Delete the `JH_5408…` file from the card (with the card reader).

**What changes:**
- **Settings:** the camera's own settings reset to factory defaults, as with an official update.
  Charmera EX's settings live in `HACK.INI` and aren't affected.
- **Photos:** photos on the SD card are untouched. Photos in the camera's internal memory (taken
  without a card) will likely no longer be listed, so copy them off first.
- **JPEG quality** of photos goes from 80 to 90 (and the camera's other two quality settings
  from 85 to 92 and 75 to 85).
- **Updater:** the loader takes over the stock SD update check: later `JH_5408…` files are
  ignored, except the restore file (with `HACK.BIN` on the card).

## Updating Charmera EX
Copy the new `HACK.BIN` to the card with a card reader, replacing the old one. Keep your
`HACK.INI`—new options added in a release have defaults.

> [!WARNING]
> Don't update the card through the camera's USB connection. In USB disk mode, updated files can
> be left truncated and the card's file system damaged.

## Troubleshooting
- **The camera looks completely stock** (yellow interface, stock filters): `HACK.BIN` is
  missing, damaged, or for the other build. Re-copy it with a card reader.
- **`HACKLOG.TXT`** on the card shows what was applied at the last boot, starting with the
  version and build.
- **Something misbehaves:** delete `HACK.BIN` from the card, or boot without a card. The loader
  does nothing without it.
- **Photo and video mode freeze** (even without a card, or on the logo at start-up): the
  firmware build doesn't match the camera's sensor. Switch builds from the card, no opening
  needed: see [RESTORE.md, switching builds](RESTORE.md#switching-to-the-other-build).
