# Changelog

## 1.0.1 (2026-12-20)
A docs release: `HACK.BIN` is unchanged apart from its version string.

**Cameras**
- **v008 (SP140A-class) is supported:** a user ran 1.0.0's v008 build on a camera, with live view,
  film looks, themes, photos and video all working
  ([#1](https://github.com/99z/charmera-ex/issues/1)).
- **Choosing the build:** a photo without EXIF no longer counts as proof of an OV9732 camera. At
  least one SP140A camera shipped with that header too (#1). `which_build.py` says "probably
  v012" and points to the fix if photo mode freezes.

**Docs**
- **Switching to the other build** from the card (RESTORE.md): a v012 camera that freezes can
  take a v008 restore file, then the v008 install. Checked in the emulator.
- Internal photos (taken without a card) will likely no longer be listed after an install or
  restore; copy them off first.
- The JPEG quality line now gives the photo setting (80 to 90).

## 1.0.0 (2026-12-07)
The first Charmera EX release, based on
[charmera-film-mods](https://github.com/Hyperlite-Media/charmera-film-mods) by Hyperlite Media.
New compared with charmera-film-mods:

**Cameras**
- **Firmware build v012** (OmniVision OV9732 cameras, including the Millennium Edition):
  supported and tested on a camera. The older v008 build (SP140A-class) is still built, but is
  experimental: it hasn't been run on a camera with these changes.
- **No need to open the camera:** install and restore files can be built from the public
  firmware images for either build. `tools/which_build.py` tells from a photo which build a
  camera needs.

**Looks and effects**
- **Four more looks:** Coral, Honey, Teal and Violet, for 16 in all.
- **The camera's four built-in frames** (film strip, retro desktop, pixel stickers, 1987) as
  borders, next to the film border, with their own live-view overlays.
- **One border for all films** (`border = …`), or a separate one per film (`border = per-film`).
- **PIXEL modes:** two-tone black/white, red, blue and amber, an ordered dither, and four greens
  in chunky blocks, on photos and the live view.
- **Color lottery:** a new random color interpretation for every photo, previewed live.
- **Film grain**, **burst** (up to 5 shots per press) and the camera's own **date stamp**.
- All of them in the PLAY menu in photo mode.

**Interface**
- **13 themes** for the camera's yellow interface: azure, mint, sakura, grape, cherry, silver,
  GB green, and the patterns rainbow, sunset, candy, polka and gingham.
- **THEME on the camera's Settings page,** in place of FORMAT (`settings_theme = off` keeps
  FORMAT).
- Menu and film-name text in the theme's color.

**Reliability**
- **HACK.BIN checks its own size and checksum** and does nothing if it was damaged or cut short,
  so the camera runs stock instead of half-modded.
- **HACK.BIN is always 64 KB,** so updating it never changes its size on the card.
- **HACK.INI is read up to 8 KB** (it was 4 KB), and a file that doesn't fit is never written
  back.
- **The docs say to update the card with a card reader:** in the camera's own USB disk mode,
  updated files can come back truncated and the card's file system damaged.

**Other**
- `HACKLOG.TXT` starts with the Charmera EX version and the firmware build.
- American spelling throughout. Setting names are unchanged.
- License: 0BSD for everything written for Charmera EX; the charmera-film-mods code stays MIT.
