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
- [ ] **Reply in [Project-Sirius#2](https://github.com/Khimira/Project-Sirius/issues/2)** with a
  link to the release. The people there may like the themes. Draft it for review first.
  Possibly the same in [charmera-film-mods#1](https://github.com/Hyperlite-Media/charmera-film-mods/issues/1).

## Later
- [ ] **Screenshots in the README,** perhaps as a table, showing some of the additions: a photo
  in the GB GREEN PIXEL mode, a custom theme (e.g. a pattern on the Settings page), a built-in
  frame, the PLAY menu.
- [ ] **Brainstorm the spare payload space.** `HACK.BIN` uses about 55 KB of the loader's 64 KB
  (31.9 KB code and data + 23.2 KB `.bss`), leaving about 9 KB for more fun features.
- [ ] **v008 (SP140A) on a camera.** Built and emulator-tested only.
- [ ] **THEME label in other languages.**
- [ ] **Christmas theme.** A festive interface theme (for example red and green, or a pattern
  such as candy-cane stripes or snowflakes) alongside the existing 13.
- [ ] **Optional boot logo at install time,** with a couple of original logos to choose from.
