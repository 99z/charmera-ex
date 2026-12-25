/* Sound switches.
 *
 * play_sound(n) (RAM 0x1e850) looks up a resource id in the table at 0x110344 and plays
 * nothing when the id is 0xFFFF. The table is filled once at boot (0x1e240), before the
 * SD card mounts. Muting sets the id to 0xFFFF and also disables the boot-time store,
 * so a later refill cannot bring the sound back.
 *
 * The power-on sound plays before the SD card is read, so its id cannot be muted in time.
 * play_sound also plays nothing when the saved UI sound level (settings byte +0x19, 0-8) is 0.
 * boot_sound = off saves level 0, so the next start-up is silent, and makes the level's getter
 * (0x1f56c) return sound_level from here on, so every later sound still plays. The start-up
 * state does not wait for a sound that did not play. Without HACK.BIN all sounds stay silent
 * until boot_sound = on has run once.
 */
#include "fw.h"
#include "mods.h"

#define SOUND_TABLE FW_SOUND_TABLE

#define SAVED_LEVEL    (*(volatile unsigned char *)(FW_SETTINGS + 0x19))
#define SETTINGS_DIRTY (*(volatile unsigned char *)(FW_SETTINGS + 0xFA))  /* 1 = save to flash */
#define MAX_LEVEL      8
#define STOCK_LEVEL    5
#define LDRB_LEVEL     0xE5D00019u  /* ldrb r0, [r0, #0x19] in the getter */

/* id_offset: offset of the 16-bit resource id in the table;
   init_store: address of the "strh r0, [r4, #id_offset]" in the boot-time init. */
static void mute(const char *name, u32 id_offset, u32 init_store)
{
    volatile unsigned short *id = (volatile unsigned short *)(SOUND_TABLE + id_offset);
    u32 strh = 0xE1C400B0u | ((id_offset & 0xF0) << 4) | (id_offset & 0x0F);  /* strh r0, [r4, #off] */
    if (!patch32(init_store, strh, ARM_NOP)) return;
    log_printf("  %s muted (id %d)\r\n", name, *id);
    *id = 0xFFFF;
}

/* Saves a level the way the stock setter (0x1f578) does: only a change is written to flash. */
static void save_level(int level)
{
    if (SAVED_LEVEL == level) return;
    SAVED_LEVEL = (unsigned char)level;
    SETTINGS_DIRTY = 1;
}

static void boot_sound_apply(void)
{
    int on = cfg_int("boot_sound", -1);
    int level = cfg_int("sound_level", STOCK_LEVEL);
    if (on < 0) return;                        /* not mentioned: leave the saved level alone */
    if (level < 0 || level > MAX_LEVEL) level = STOCK_LEVEL;
    if (on) {
        if (SAVED_LEVEL != 0) return;
        save_level(level);
        log_printf("  power-on sound back on, level %d\r\n", level);
        return;
    }
    /* Patch first: if the getter is not as expected, keep the saved level and all sounds. */
    if (!patch32(FW_SOUND_LEVEL_LDRB, LDRB_LEVEL, arm_mov_imm(0, level))) return;
    log_printf("  power-on sound off (saved level was %d), other sounds at level %d\r\n", SAVED_LEVEL, level);
    save_level(0);
}

void sounds_apply(void)
{
    boot_sound_apply();
    /* Settings default to on (stock behavior) when HACK.INI does not mention them. */
    if (!cfg_int("click_sound", 1))    mute("click (buttons, scrolling)", 0x4, FW_SOUND_CLICK_STORE);
    if (!cfg_int("shutter_sound", 1))  mute("shutter", 0xE, FW_SOUND_SHUTTER_STORE);
    if (!cfg_int("poweroff_sound", 1)) mute("power-off", 0x8, FW_SOUND_POWEROFF_STORE);
}
