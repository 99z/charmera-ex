# Back to factory firmware

This rewrites the camera's firmware with the stock firmware from the image you installed from
(the public v012 or v008_test image, or your own dump). Do it at your own risk.

It restores **that image's** firmware. If your camera originally had a different firmware (a
Millennium Edition, for example), only a dump of its own chip can bring that back.

## Restore
1. Charge the battery fully. A power cut during the update can leave the camera unbootable.
2. With the card in a card reader, back it up, then on the card's **root** (not inside DCIM):
   - copy the restore file `JH_5408202505201029_<checksum>.bin` (built in
     [INSTALL.md](INSTALL.md) step 3), name unchanged;
   - make sure `HACK.BIN` is there: Charmera EX starts the restore;
   - delete any other `JH_5408…` file.
3. Put the card in the camera and switch it on. An "Upgrade" screen counts to 100%. Don't touch
   the camera until it reaches 100%.
4. At 100% the camera waits: hold the power button for about 2 seconds to switch it off.
5. Switch it on again. The camera now runs factory firmware and opens on the options screen.
6. Delete the `JH_5408…`, `HACK.BIN`, `HACK.INI` and `HACKLOG.TXT` files from the card.

## Notes
- The camera's own settings reset to factory defaults. Photos on the SD card are untouched;
  photos in the camera's internal memory will likely no longer be listed, so copy them off first.
- Keep only **one** `JH_5408…` file on the card. With both an install and a restore file
  present, the camera could keep switching between them.
- To install Charmera EX again later, follow [INSTALL.md](INSTALL.md).
- **Switching builds:** see [below](#switching-to-the-other-build).
- **Recovering a stock camera flashed with the wrong build** (photo and video mode freeze, no
  Charmera EX installed): its stock SD updater still works, but it skips any file stamped
  `202505201029`, the version every stock build reports. Build the right image with a different
  stamp instead. The firmware stays unchanged apart from its version string:
  ```bash
  python3 tools/make_sd_update.py charmera-v012-2026-01-12-clean.bin --version 202505201030
  ```
  Then copy that file to the card and update as above, without `HACK.BIN`. Or install
  Charmera EX right away ([INSTALL.md](INSTALL.md)), which works the same way.

## Switching to the other build
If photo and video mode freeze after installing (even without a card, or on the logo at
start-up), the camera has the other sensor. Charmera EX still runs on it, so it can flash the
other build's stock firmware, then you install Charmera EX for that build. Example for a camera
that got v012 but needs v008 (swap the image names for the other way round):

1. Build a restore file from the **other** build's image:
   ```bash
   python3 tools/make_sd_update.py charmera-v008_test-2025-11-19.bin --restore
   ```
2. Follow [Restore](#restore) with that file, keeping the **current** build's `HACK.BIN` (v012
   here) on the card: it's what starts the restore. Afterwards live view works again, on stock
   v008.
3. Install Charmera EX for the new build ([INSTALL.md](INSTALL.md), steps 3 to 5, with the v008
   image and the release's `v008/HACK.BIN`).

This was checked in the emulator (the v012 camera's updater writes stock v008 byte for byte, and
stock v008 then takes the v008 install) and matches what a user did on a camera in
[#1](https://github.com/99z/charmera-ex/issues/1), with one extra step.
