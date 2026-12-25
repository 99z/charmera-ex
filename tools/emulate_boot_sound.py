#!/usr/bin/env python3
"""Check boot_sound (mods/sounds.c) over several start-ups, using the firmware's own code.

Runs the start-up code that plays the power-on sound, then HACK.BIN, then play_sound for the
shutter and power-off sounds, carrying the saved settings from one start-up to the next.
Needs: pip install unicorn
Usage: python3 tools/emulate_boot_sound.py HACK.BIN FIRMWARE.bin
"""
import os
import struct
import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fwaddrs  # noqa: E402
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_ARM, UC_HOOK_CODE
from unicorn.arm_const import *  # noqa: F403

payload, image = (open(p, "rb").read() for p in sys.argv[1:3])
build = fwaddrs.identify(image)
if build is None:
    sys.exit("unknown firmware build")
A = fwaddrs.BUILDS[build]["addr"]
PAYLOAD, STACK, STOP = 0x400000, 0x510000, 0x600000
# Same addresses in both builds: start-up code around the power-on sound, play_sound, and what it calls
BOOT, BOOT_END, PLAY = 0x61A8, 0x61D0, 0x1E850
AUDIO_STATE, SET_GAIN, SEND = 0x130D8, 0x1E198, 0x25990


def start_up(settings, ini):
    """One start-up. Returns (saved settings, results)."""
    mu = Uc(UC_ARCH_ARM, UC_MODE_ARM)
    mu.mem_map(0, 0x200000)
    ram = image[0x200:0x200 + 0x1B0000]
    mu.mem_write(0, ram)
    for base, size in ((PAYLOAD, 0x10000), (STACK - 0x10000, 0x10000), (STOP, 0x1000)):
        mu.mem_map(base, size)
    mu.mem_write(PAYLOAD, payload)
    mu.mem_write(A["SETTINGS"], bytes(settings))
    for i in range(1, 13):                                  # resource ids, as filled at boot
        mu.mem_write(A["SOUND_TABLE"] + 2 * i, struct.pack("<H", i))
    played, gain = [], [None]
    reg = lambda n: mu.reg_read((UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3)[n])
    cstr = lambda a: bytes(mu.mem_read(a, 64)).split(b"\0")[0].decode("latin-1")
    pos = [0]

    def f_open():
        pos[0] = 0
        return 3 if cstr(reg(0)).endswith("HACK.INI") else 0xFFFFFFFF

    def f_read():
        chunk = ini[pos[0]:pos[0] + reg(2)]
        pos[0] += len(chunk)
        mu.mem_write(reg(1), chunk)
        return len(chunk)

    def f_gain():
        gain[0] = reg(0)
        return 0

    def f_send():
        played.append((struct.unpack("<H", mu.mem_read(reg(2) + 2, 2))[0], gain[0]))
        return 0
    stubs = {A["OPEN"]: f_open, A["READ"]: f_read, A["FINDFIRST"]: lambda: 0xFFFFFFFF,
             AUDIO_STATE: lambda: 3, SET_GAIN: f_gain, SEND: f_send}

    def on_code(uc, a, size, _):
        if BOOT <= a <= BOOT_END or PLAY - 0x10 <= a < PLAY + 0x134 or 0x1F56C <= a < 0x1F594:
            return
        uc.reg_write(UC_ARM_REG_R0, stubs.get(a, lambda: 0)() & 0xFFFFFFFF)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
    mu.hook_add(UC_HOOK_CODE, on_code, begin=0, end=0x1FFFFF)

    def run(at, until, r0=0):
        mu.reg_write(UC_ARM_REG_R0, r0)
        mu.reg_write(UC_ARM_REG_SP, STACK - 0x100)
        mu.reg_write(UC_ARM_REG_LR, STOP)
        mu.emu_start(at, until, count=5_000_000)
        assert mu.reg_read(UC_ARM_REG_PC) == until, hex(mu.reg_read(UC_ARM_REG_PC))
        got = list(played)
        played.clear()
        return got
    out = {"boot": run(BOOT, BOOT_END)}
    started = struct.unpack("<I", ram[0x6340:0x6344])[0] + 1   # flag the start-up state waits for
    out["no_wait"] = mu.mem_read(started, 1)[0] != 0
    if ini is not None:
        run(PAYLOAD, STOP, PAYLOAD)
    after = bytearray(mu.mem_read(A["SETTINGS"], 0xFC))
    out["saves"], out["other"] = after[0xFA] == 1, [i for i in range(0xFA) if after[i] != settings[i] and i != 0x19]
    out["shutter"], out["poweroff"] = run(PLAY, STOP, 6), run(PLAY, STOP, 3)
    after[0xFA] = 0
    return after, out


stock = bytearray(0xFC)
stock[0x05] = stock[0x19] = 5
OFF, ON, NONE = b"boot_sound = off\n", b"boot_sound = on\n", b"\n"
SHUT, PWR = 7, 4                                            # table slots +0xE and +0x8
ok = True


def check(name, settings, ini, boot, level, saved, saves):
    global ok
    settings, r = start_up(settings, ini)
    want_snd = lambda i: [(i, level)] if level else []
    good = (bool(r["boot"]) == boot and (boot or r["no_wait"]) and r["shutter"] == want_snd(SHUT)
            and r["poweroff"] == want_snd(PWR) and settings[0x19] == saved and r["saves"] == saves
            and not r["other"])
    ok &= good
    print(f"{'ok  ' if good else 'FAIL'} {name}: power-on {'plays' if r['boot'] else 'silent'}, "
          f"shutter {r['shutter']}, power-off {r['poweroff']}, saved level {settings[0x19]}, "
          f"flash write {r['saves']}, start-up waits for sound {not r['no_wait']}")
    return settings


print("firmware build", build)
s = check("1 stock, then boot_sound = off", stock, OFF, True, 5, 0, True)
s = check("2 next start-up             ", s, OFF, False, 5, 0, False)
check("  same, sound_level = 8     ", s, OFF + b"sound_level = 8\n", False, 8, 0, False)
check("  same, sound_level = 99    ", s, OFF + b"sound_level = 99\n", False, 5, 0, False)
check("  same, no HACK.BIN on card ", s, None, False, 0, 0, False)
s = check("3 boot_sound = on           ", s, ON, False, 5, 5, True)
s = check("4 next start-up             ", s, ON, True, 5, 5, False)
check("  not mentioned in HACK.INI ", stock, NONE, True, 5, 5, False)
print("BOOT SOUND OK" if ok else "BOOT SOUND CHECK FAILED")
sys.exit(0 if ok else 1)
