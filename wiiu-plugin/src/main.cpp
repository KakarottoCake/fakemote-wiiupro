/* ProMote as an Aroma plugin: brings the Wii U Pro Controller module into every IOS
 * Wii mode starts, with nothing installed in Wii mode.
 *
 * At the console's start it reads the program that starts Wii mode (c2w.img) from the
 * console, puts the hook and the module into a copy of it on the system's RAM disk
 * (c2w_patch.c, ../hook), and makes the system use that copy (mcp_switch.h). It writes
 * nothing to the console's storage; all of it is gone at the next restart. */
#include "c2w_patch.h"
#include "slot_scan.h"
#include <coreinit/filesystem_fsa.h>
#include <coreinit/time.h>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <malloc.h>
#include <mocha/mocha.h>
#include <mocha/otp.h>
#include <wups.h>
#include <wups/config/WUPSConfigItemBoolean.h>
#include <wups/config/WUPSConfigItemStub.h>
#include <wups/config_api.h>
#include <wups/storage.h>

WUPS_PLUGIN_NAME("ProMote");
WUPS_PLUGIN_DESCRIPTION("Wii U Pro Controller in Wii mode");
WUPS_PLUGIN_VERSION("v0.4 beta 1");
WUPS_PLUGIN_AUTHOR("yossariano, on fakemote by xerpi");
WUPS_PLUGIN_LICENSE("GPLv2");
WUPS_USE_WUT_DEVOPTAB();
WUPS_USE_STORAGE("promote");

/* Written if something didn't work, or if the file is there already (make an empty
 * one to see what happens) */
#define LOG_PATH "fs:/vol/external01/wiiu/promote.log"

/* All three mounted for this plugin alone, by device, at places of its own. (FSA's
 * rule: /vol/storage_... and /vol/sys/... are for global mounts only) */
#define RAM_DEV    "/dev/ramdisk01" /* the system's RAM disk, made anew at each start */
#define RAM_MOUNT  "/vol/promote_ram"
#define SLC_DEV    "/dev/slc01" /* the Wii U's system storage: only read */
#define SLC_MOUNT  "/vol/promote_slc"
#define CMPT_DEV   "/dev/slccmpt01" /* Wii mode's: only read */
#define CMPT_MOUNT "/vol/promote_cmpt"
#define STOCK_PATH SLC_MOUNT "/sys/title/00050010/10004000/code/c2w.img"
/* MCP's /vol/system_ram is the disk's folder "sys": its /vol/system_ram/c2w.img */
#define RAM_PATH   RAM_MOUNT "/sys/c2w.img"
#define ROOM       0x100000 /* free on the RAM disk, at least */

static char log_text[3000];
static size_t log_len;

static void note(const char *fmt, ...)
{
    va_list ap;
    int n;

    va_start(ap, fmt);
    n = vsnprintf(log_text + log_len, sizeof(log_text) - log_len - 1, fmt, ap);
    va_end(ap);
    if (n > 0) {
        log_len += n;
        if (log_len > sizeof(log_text) - 2)
            log_len = sizeof(log_text) - 2;
        log_text[log_len++] = '\n';
        if (log_len > sizeof(log_text) - 2)
            log_len = sizeof(log_text) - 2; /* (full: the last lines are lost) */
        log_text[log_len] = 0;
    }
}

static void write_log(bool failed)
{
    FILE *f = fopen(LOG_PATH, "r");

    if (f)
        fclose(f);
    if ((f || failed) && (f = fopen(LOG_PATH, "w"))) {
        fwrite(log_text, 1, log_len, f);
        fclose(f);
    }
}

#include "mcp_switch.h"

/* The settings, kept on the SD card */
#define KEY_ENABLED    "enabled"
#define KEY_NINTENDONT "leave_nintendont"
static bool enabled = true, leave_nintendont = true;
static bool settings_changed, file_settings_changed;

static bool file_ready;         /* our file is on the RAM disk, whole */
static const char *problem;     /* why not, for the settings menu */
static uint32_t own_slots[8];   /* those with a ProMote of their own */
static bool slots_known;

/* A file, whole or its first `most` bytes. NULL: *size 0 if it isn't there, else 1 */
static uint8_t *read_file(FSAClientHandle fsa, const char *path, size_t most, size_t *size)
{
    FSAFileHandle f;
    FSAStat st;
    uint8_t *buf = nullptr;
    FSError r = FSAOpenFileEx(fsa, path, "r", (FSMode)0, FS_OPEN_FLAG_NONE, 0, &f);

    *size = r == FS_ERROR_NOT_FOUND ? 0 : 1;
    if (r != FS_ERROR_OK) {
        note("  %s: not opened (%d)", path, (int)r);
        return nullptr;
    }
    r = FSAGetStatFile(fsa, f, &st);
    if (r == FS_ERROR_OK && st.size && (most || st.size <= 0x100000)) {
        const size_t n = most && st.size > most ? most : st.size;

        buf = (uint8_t *)memalign(0x40, (n + 0x3f) & ~0x3f);
        if (buf && (r = FSAReadFile(fsa, buf, 1, n, f, 0)) != (FSError)n) {
            free(buf);
            buf = nullptr;
        }
        if (buf)
            *size = n;
    }
    if (!buf)
        note("  %s: not read (%d)", path, (int)r);
    FSACloseFile(fsa, f);
    return buf;
}

static uint8_t *read_slot_file(void *fsa, const char *path, size_t most, size_t *size)
{
    char whole[128];

    snprintf(whole, sizeof(whole), CMPT_MOUNT "%s", path);
    return read_file(*(FSAClientHandle *)fsa, whole, most, size);
}

/* Two ProMotes in one IOS would overwrite each other: which slots have one? Not known
 * for sure: that slot is left alone too, as if it had */
static void find_own_slots(FSAClientHandle fsa)
{
    const OSTime start = OSGetTime();
    FSADirectoryHandle dir;
    FSADirectoryEntry entry;
    FSError r;

    memset(own_slots, 0, sizeof(own_slots));
    slots_known = false;
    r = FSAMount(fsa, CMPT_DEV, CMPT_MOUNT, FSA_MOUNT_FLAG_LOCAL_MOUNT, nullptr, 0);
    note("  " CMPT_DEV ": mount %d", (int)r);
    if (r == FS_ERROR_OK) {
        r = FSAOpenDir(fsa, CMPT_MOUNT "/title/00000001", &dir);
        if (r == FS_ERROR_OK) {
            while ((r = FSAReadDir(fsa, dir, &entry)) == FS_ERROR_OK) {
                char *end;
                const unsigned long slot = strtoul(entry.name, &end, 16);

                if (end != entry.name + 8 || *end || slot < 3 || slot > 255)
                    continue;
                const int own = slot_has_own((int)slot, read_slot_file, &fsa);
                if (own)
                    own_slots[slot >> 5] |= 1u << (slot & 31);
                if (own)
                    note("  slot %u: %s", (unsigned)slot, own > 0 ? "has its own" : "NOT READ");
            }
            slots_known = r == FS_ERROR_END_OF_DIR;
            FSACloseDir(fsa, dir);
        }
        note("  slots looked through: %d; unmount %d", (int)r,
             (int)FSAUnmount(fsa, CMPT_MOUNT, FSA_UNMOUNT_FLAG_NONE));
    }
    if (!slots_known) /* Where cIOSes are put: none of those */
        for (int slot = 200; slot < 256; slot++)
            own_slots[slot >> 5] |= 1u << (slot & 31);
    note("  took %u ms", (unsigned)OSTicksToMilliseconds(OSGetTime() - start));
}

/* Nintendo's file from this console, changed by c2w_patch(). NULL: see problem */
static uint8_t *changed_file(FSAClientHandle fsa, size_t *size)
{
    WiiUConsoleOTP otp;
    uint8_t *img = nullptr;
    FSError r = FSAMount(fsa, SLC_DEV, SLC_MOUNT, FSA_MOUNT_FLAG_LOCAL_MOUNT, nullptr, 0);
    int p;

    note("  " SLC_DEV ": mount %d", (int)r);
    if (r == FS_ERROR_OK) {
        img = read_file(fsa, STOCK_PATH, 0, size);
        note("  unmount %d", (int)FSAUnmount(fsa, SLC_MOUNT, FSA_UNMOUNT_FLAG_NONE));
    }
    if (!img) {
        problem = "the boot file wasn't read";
        return nullptr;
    }
    if (Mocha_ReadOTP(&otp) != MOCHA_RESULT_SUCCESS) {
        problem = "no access to the console's key";
        free(img);
        return nullptr;
    }
    p = c2w_patch(img, *size, otp.wiiUBank.starbuckAncastKey, c2w_stock_sha1, own_slots, leave_nintendont);
    memset(&otp, 0, sizeof(otp));
    note("  %u bytes, patch: %d", (unsigned)*size, p);
    if (p != 0) {
        problem = "another version of the boot file";
        free(img);
        return nullptr;
    }
    return img;
}

/* The changed file to the RAM disk, checked */
static bool make_file(FSAClientHandle fsa)
{
    uint8_t *img = nullptr, *back = nullptr;
    size_t size = 0, size2 = 0;
    uint64_t room = 0;
    FSAFileHandle f;
    bool ok = false;
    FSError r = FSAMount(fsa, RAM_DEV, RAM_MOUNT, FSA_MOUNT_FLAG_LOCAL_MOUNT, nullptr, 0);

    note("  " RAM_DEV ": mount %d", (int)r);
    problem = "no RAM disk";
    if (r != FS_ERROR_OK)
        return false;
    r = FSAGetFreeSpaceSize(fsa, RAM_MOUNT, &room);
    note("  its room: %u KB (%d)", (unsigned)(room / 1024), (int)r);
    if (r == FS_ERROR_OK && room >= ROOM && (img = changed_file(fsa, &size))) {
        problem = "the RAM disk wasn't written";
        r = FSAOpenFileEx(fsa, RAM_PATH, "w", (FSMode)0x666, FS_OPEN_FLAG_NONE, 0, &f);
        if (r == FS_ERROR_OK) {
            r = FSAWriteFile(fsa, img, 1, size, f, 0);
            FSACloseFile(fsa, f);
            back = read_file(fsa, RAM_PATH, 0, &size2);
            ok = r == (FSError)size && back && size2 == size && memcmp(back, img, size) == 0;
        }
        note("  " RAM_PATH ": written %d, read back %s", (int)r, ok ? "the same" : "NOT the same");
    }
    free(back);
    free(img);
    note("  unmount %d", (int)FSAUnmount(fsa, RAM_MOUNT, FSA_UNMOUNT_FLAG_NONE));
    if (ok)
        problem = nullptr;
    return ok;
}

/* Makes it as the settings say. make: the file (again) too; scan: and what goes in it */
static void apply(bool make, bool scan)
{
    bool good;

    if (Mocha_InitLibrary() != MOCHA_RESULT_SUCCESS) {
        problem = "Mocha isn't available";
        note("%s", problem);
        write_log(true);
        return;
    }
    if (make) {
        FSAClientHandle fsa;

        file_ready = false;
        problem = "another system version, or another plugin changed the same place";
        /* (Nothing is to point to the file while it's written) */
        good = switch_to(false, false);
        note("Nintendo's boot file in use: %s", good ? "yes" : "NOT KNOWN");
        FSAInit();
        fsa = FSAAddClient(nullptr);
        if (good && (fsa <= 0 || Mocha_UnlockFSClientEx(fsa) != MOCHA_RESULT_SUCCESS)) {
            problem = "no access to the storage";
            note("%s", problem);
        } else if (good) {
            if (scan)
                find_own_slots(fsa);
            file_ready = make_file(fsa);
        }
        if (fsa > 0)
            FSADelClient(fsa);
    }
    good = switch_to(enabled && file_ready, file_ready);
    note("setting: %s, Nintendont: %s, file: %s, switch: %s", enabled ? "on" : "off",
         leave_nintendont ? "left alone" : "too", file_ready ? "ready" : problem, good ? "done" : "FAILED");
    if (good && file_ready)
        problem = nullptr;
    else if (!good && file_ready)
        problem = "the system software wasn't changed";
    Mocha_DeInitLibrary();
    write_log(!good || !file_ready);
}

static void enabled_changed(ConfigItemBoolean *, bool value)
{
    enabled = value;
    settings_changed = true;
    WUPSStorageAPI_StoreBool(nullptr, KEY_ENABLED, value);
}

static void nintendont_changed(ConfigItemBoolean *, bool value)
{
    leave_nintendont = value;
    settings_changed = file_settings_changed = true;
    WUPSStorageAPI_StoreBool(nullptr, KEY_NINTENDONT, value);
}

static WUPSConfigAPICallbackStatus menu_opened(WUPSConfigCategoryHandle root)
{
    char line[160];
    size_t n = 0;

    WUPSConfigItemBoolean_AddToCategoryEx(root, KEY_ENABLED, "Pro Controller in Wii mode", true, enabled,
                                          enabled_changed, "on", "off");
    WUPSConfigItemBoolean_AddToCategoryEx(root, KEY_NINTENDONT, "In Nintendont", true, leave_nintendont,
                                          nintendont_changed, "Nintendont's own support", "ProMote");
    if (problem) {
        snprintf(line, sizeof(line), "NOT WORKING: %s", problem);
        WUPSConfigItemStub_AddToCategory(root, line);
    }
    if (!slots_known) {
        WUPSConfigItemStub_AddToCategory(root, "Slots 200-255 left alone: they couldn't be checked");
    } else {
        for (int slot = 3; slot < 256; slot++)
            if (own_slots[slot >> 5] >> (slot & 31) & 1 && n < sizeof(line) - 60)
                n += snprintf(line + n, sizeof(line) - n, "%s%d", n ? "," : "Detected fakemote cIOS in slots: ", slot);
        if (n)
            WUPSConfigItemStub_AddToCategory(root, line);
    }
    return WUPSCONFIG_API_CALLBACK_RESULT_SUCCESS;
}

/* (After the callbacks of what was changed) */
static void menu_closed()
{
    if (!settings_changed)
        return;
    WUPSStorageAPI_SaveStorage(false);
    apply(file_settings_changed, false);
    settings_changed = file_settings_changed = false;
}

INITIALIZE_PLUGIN()
{
    WUPSConfigAPIOptionsV1 options = { .name = "ProMote" };

    if (WUPSStorageAPI_GetBool(nullptr, KEY_ENABLED, &enabled) != WUPS_STORAGE_ERROR_SUCCESS)
        enabled = true;
    if (WUPSStorageAPI_GetBool(nullptr, KEY_NINTENDONT, &leave_nintendont) != WUPS_STORAGE_ERROR_SUCCESS)
        leave_nintendont = true;
    WUPSConfigAPI_Init(options, menu_opened, menu_closed);
    apply(true, true);
}
