# Contributing to Charmera EX

## Build from source
Needs `arm-none-eabi-gcc` on your `PATH` (releases are built with Arm GNU Toolchain 15.2) and
Python 3. The emulator tools also need `pip install unicorn capstone pillow`.

Build payloads for both firmware builds:

```bash
python3 build_payload.py --fw v012 -o build/v012/HACK.BIN
python3 build_payload.py --fw v008 -o build/v008/HACK.BIN
```

Run a payload against the real firmware in the emulator before trying it on a camera (uses
`charmera_loader.bin` from `build.py`):

```bash
python3 tools/emulate.py build/v012/HACK.BIN --ini HACK.INI
```

Build a release archive (`dist/charmera-ex-<VERSION>.zip`):

```bash
python3 tools/make_release.py
```

## Rules for payloads
- ARMv4 only (`-mcpu=arm7tdmi`); `build_payload.py` sets this.
- No static tables of pointers: only the GOT is relocated. Use `char name[n][len]` arrays for
  strings; integer tables are fine.
- Up to 64 KB including `.bss`. `HACK.BIN` is always padded to 64 KB and sealed with size and
  checksum words checked at boot.
- Verify instructions before patching (`patch32` does this).
- Keep `v012` and `v008` addresses in sync in `tools/fwaddrs.py`.
- Never commit factory firmware images or dumps.

## Further reading
- [docs/NOTES.md](docs/NOTES.md): reverse-engineering notes on the camera firmware
- [docs/PORTING_V012.md](docs/PORTING_V012.md): v012 port notes and address mapping
- [AGENTS.md](AGENTS.md): repository file map and agent/developer reference
