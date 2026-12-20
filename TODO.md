# TODO

## Before v1.0
- [x] **Camera check: stock frames.** One photo each with STRIP, DESKTOP, STICKERS and 1987.
  This also confirms the 240 KB frame buffer fits in memory at capture time.
- [x] **Camera check: one border for all films.** Switch films; the border should stay the same.
- [x] **Camera check: PIXEL live view.** Is the preview smooth in each mode, especially
  GB GREEN?
- [x] **Camera check: Settings page in another language.** The THEME label is English-only.
- [x] **Camera pass with 1.0.0-rc1** (on the card since 2026-12-07, with the release `HACK.INI`):
  `HACKLOG.TXT` starts with "Charmera EX 1.0.0-rc1", boots to photo mode, and the checks above,
  plus a quick look at themes, the menu and the film looks.
- [x] **Packaging:** `tools/make_release.py` builds `dist/charmera-ex-<VERSION>.zip` (both
  `HACK.BIN` builds, `HACK.INI`, docs, license, changelog, SHA256SUMS), reproducibly.
  License: 0BSD for Charmera EX's own work, MIT kept for the charmera-film-mods code.
- [x] **First release:** set `VERSION` to 1.0.0 and date the changelog, run
  `tools/make_release.py`, attach the zip to a GitHub release, and make the repository public.
- [x] **Reply in [Project-Sirius#2](https://github.com/Khimira/Project-Sirius/issues/2)** with a
  link to the release (posted 2026-12-07).

## Later
- [ ] **Screenshots in the README,** perhaps as a table, showing some of the additions: a photo
  in the GB GREEN PIXEL mode, a custom theme (e.g. a pattern on the Settings page), a built-in
  frame, the PLAY menu.
- [ ] **Brainstorm the spare payload space.** `HACK.BIN` uses about 55 KB of the loader's 64 KB
  (31.9 KB code and data + 23.2 KB `.bss`), leaving about 9 KB for more fun features.
- [x] **v008 (SP140A) on a camera.** Confirmed by a user in
  [#1](https://github.com/99z/charmera-ex/issues/1) (2026-12-19).
- [ ] **Sensor check in `HACK.BIN`** (suggested in #1): `HACK.BIN` still runs on a camera with the
  wrong build, so it can ask which sensor answers on I2C (OV9732 at bus 0x6C, SP140A at 0x78;
  v012 has an unused chip-ID routine, per charmera-toolkit). On a mismatch, log "this camera
  needs the v008/v012 build" to `HACKLOG.TXT` and skip boot-to-photo, so the camera opens its
  menus instead of freezing on the logo and looking bricked.
- [ ] **THEME label in other languages.**
- [ ] **Christmas theme.** A festive interface theme (for example red and green, or a pattern
  such as candy-cane stripes or snowflakes) alongside the existing 13.
- [ ] **Optional boot logo at install time,** with a couple of original logos to choose from.

## Ideas from [charmera-toolkit](https://github.com/daemond-dev/charmera-toolkit)
MIT-licensed; credit it and keep its notice for anything ported. Patch lists are in its
`charmera_toolkit/recipes.json` (v012 file offsets = VA + 0x200); notes in its `docs/`.
- [ ] **THEME as its own row below FORMAT** (and keep FORMAT). Their `v012/volume-led` mod
  (tested on a v012 camera) adds rows after FORMAT: extra IDs in the item list at 0xFFCE9, list
  count 7 → 9 at 0x16E28/0x16E4C, the page drawer (0x174D8–0x17814) placing rows by absolute
  row number, and two small routines for the second row's x and the cursor arrow. Doable as RAM
  patches, with the routines in the payload.
- [ ] **Volume row:** the firmware's own Volume item (string ID 0x3A, handler 0x1966C) is built in
  but not listed; it sets settings record +0x19 (UI sounds 0–8) and +0x05 (playback).
- [ ] **EXIF date in photos** (their v0.26, tested on v012): Make/Model Kodak/Charmera and the
  camera clock's date. Stock v012 writes no EXIF, so photos have no capture date.
- [ ] **Capture flash:** blank the live view for ~120 ms at the shutter, so a shot is visible
  even with sounds off.
- [ ] **More settings via `HACK.INI`:** auto power-off (record +0x01) and audio standby (+0x51).
- [ ] **`which_build.py`:** name photos from their builds: v0.21–v0.24 look like v006 but the
  camera is an OV9732; v0.26+ have a 0x340-byte header with EXIF Software "v0.2x" (OV9732).
- [ ] **Troubleshooting: Android rejects the card.** The camera formats cards exFAT and never
  clears the dirty flag; FAT32 with MBR partition type 0x0C fixes it (their `docs/05-CARDS.md`).
- [ ] **Internal photos after install/restore:** confirm on a camera that photos taken without a
  card stop being listed (their claim: the photo directory at 0x17F000 shares the erased
  settings block). The docs now say so as "likely".
- [ ] **Tell them a custom boot logo works on a camera.** Their `docs/09-RESOURCES.md` says it's
  untested; ours has run since 2026-12-03. Draft a comment for review first.
