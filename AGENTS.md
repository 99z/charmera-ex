# AGENTS.md

Developer and agent guide for **Charmera EX** (ARM7TDMI custom firmware payload and SD loader for
the Kodak Charmera camera).

## Builds and verification
Needs `arm-none-eabi-gcc` on `PATH` and Python 3. Emulation needs `unicorn`, `capstone`, and
`pillow`.

Build payloads (always check both builds after code changes):
```bash
python3 build_payload.py --fw v012 -o build/v012/HACK.BIN
python3 build_payload.py --fw v008 -o build/v008/HACK.BIN
```

Run a payload in the ARM emulator against a firmware image (`charmera_loader.bin` from `build.py`):
```bash
python3 tools/emulate.py build/v012/HACK.BIN --ini HACK.INI
```
`emulate.py` lists every firmware word patched (with disassembly) and files written. It also
supports `--call <addr|symbol>:<r0>` (with `r0 = FRAME` + `--png out.png` to render a 160x80
RGB565 preview frame) and `--poke <addr>:<val>`.

Pack a release archive (`dist/charmera-ex-<VERSION>.zip`):
```bash
python3 tools/make_release.py
```

## Rules for payloads
- **ARMv4 only** (`-mcpu=arm7tdmi`, `-marm`, `-fPIE`, `-ffreestanding`); `build_payload.py` sets
  these flags.
- **No static tables of pointers:** only the GOT is relocated by `sdk/crt0.S`. Use
  `char name[n][len]` arrays for strings; integer tables are fine.
- **64 KB max** including `.bss` (`MAX_SIZE = 0x10000`). `HACK.BIN` is always padded to 64 KB
  and sealed with size + checksum words checked by `sdk/crt0.S` before running.
- **Verify instructions before patching:** `patch32` checks the expected original instruction
  before writing.
- **Per-build firmware addresses:** all firmware addresses live in `tools/fwaddrs.py`, which
  `build_payload.py` turns into a generated `fw_addrs.h`. Keep `v012` and `v008` in sync when
  adding hooks.
- **Never commit factory firmware images** or dumps.

## Files
- `build_payload.py`: compiles `mods/*.c` + `sdk/` into a sealed 64 KB `HACK.BIN`
- `loader.S`, `build.py`: the SD card loader, and the patched firmware image built from a factory
  image
- `HACK.INI`: default user settings file copied to the SD card
- `VERSION`: release version string embedded via `-DCEX_VERSION`
- `sdk/`: `crt0.S` (checksum/relocation entry), `payload.ld`, `fw.h`, `lib.c`
- `mods/main.c`, `mods/mods.h`: payload entry point, INI parser, mod declarations
- `mods/film.c`: film looks, on-screen names, settings menu, flash control, borders
- `mods/border.c`, `mods/frames.c`: the film border, and the camera's built-in frames
- `mods/extras.c`, `mods/pixel.c`: color lottery, grain, burst, date stamp, PIXEL modes
- `mods/theme.c`: interface themes and the THEME row on the Settings page
- `mods/presets.c`, `mods/sounds.c`, `mods/boot.c`, `mods/keys.c`, `mods/language.c`,
  `mods/restore.c`: stock-filter presets, sounds, boot to photo mode, key hook, language lock,
  factory restore
- `tools/fwaddrs.py`: every firmware address, per build (`v008`, `v012`)
- `tools/emulate.py`, `tools/emulate_loader.py`: run the payload and the loader in Unicorn
- `tools/make_sd_update.py`, `tools/emulate_updater.py`: SD card install/restore files and
  emulator verification
- `tools/which_build.py`: detect required firmware build from a stock-firmware JPEG
- `tools/make_release.py`: build both payloads and package a release zip
- `flasher/`: SPI flash reader/writer for an Adafruit Trinket M0
- `docs/NOTES.md`, `docs/PORTING_V012.md`: firmware reverse-engineering notes and v012 port map
- `docs/INSTALL.md`, `docs/RESTORE.md`: end-user install and factory restore guides
