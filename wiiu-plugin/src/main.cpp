/* ProMote as an Aroma plugin: brings the Wii U Pro Controller module into every IOS
 * Wii mode starts, with nothing installed in Wii mode.
 *
 * At the console's start it reads the two programs that start Wii mode (c2w.img: one for
 * plain Wii mode, one for Wii VC titles) from the console, puts the hook and the module
 * into copies of them on the system's RAM disk (c2w_patch.c, ../hook), and makes the
 * system use those copies (mcp_switch.h). It writes nothing to the console's storage; all
 * of it is gone at the next restart. */
#include "c2w_patch.h"
#include "slot_menu.h"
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
WUPS_PLUGIN_VERSION("v0.5");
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
/* By C2W_WII, C2W_WII_VC. (MCP's /vol/system_ram is the RAM disk's folder "sys") */
static const char *const stock_path[2] = { SLC_MOUNT "/sys/title/00050010/10004000/code/c2w.img",
                                           SLC_MOUNT "/sys/title/00050010/10004001/code/c2w.img" };
static const char *const ram_path[2] = { RAM_MOUNT "/sys/c2w.img", RAM_MOUNT "/sys/c2v.img" };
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
#define KEY_WII_VC     "wii_vc"
static bool enabled = true, leave_nintendont = true, in_wii_vc = true;
static bool settings_changed, file_settings_changed;

static bool file_ready[2];      /* our files are on the RAM disk, whole */
static const char *problem[2];  /* why not, for the settings menu */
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
static uint8_t *changed_file(FSAClientHandle fsa, int which, size_t *size)
{
    WiiUConsoleOTP otp;
    uint8_t *img = nullptr;
    FSError r = FSAMount(fsa, SLC_DEV, SLC_MOUNT, FSA_MOUNT_FLAG_LOCAL_MOUNT, nullptr, 0);
    int p;

    note("  " SLC_DEV ": mount %d", (int)r);
    if (r == FS_ERROR_OK) {
        img = read_file(fsa, stock_path[which], 0, size);
        note("  unmount %d", (int)FSAUnmount(fsa, SLC_MOUNT, FSA_UNMOUNT_FLAG_NONE));
    }
    if (!img) {
        problem[which] = "the boot file wasn't read";
        return nullptr;
    }
    if (Mocha_ReadOTP(&otp) != MOCHA_RESULT_SUCCESS) {
        problem[which] = "no access to the console's key";
        free(img);
        return nullptr;
    }
    p = c2w_patch(which, img, *size, otp.wiiUBank.starbuckAncastKey, nullptr, own_slots, leave_nintendont, slots_now());
    memset(&otp, 0, sizeof(otp));
    note("  %u bytes, patch: %d", (unsigned)*size, p);
    if (p != 0) {
        problem[which] = "another version of the boot file";
        free(img);
        return nullptr;
    }
    return img;
}

/* The changed file to the RAM disk, checked */
static bool make_file(FSAClientHandle fsa, int which)
{
    uint8_t *img = nullptr, *back = nullptr;
    size_t size = 0, size2 = 0;
    uint64_t room = 0;
    FSAFileHandle f;
    bool ok = false;
    FSError r = FSAMount(fsa, RAM_DEV, RAM_MOUNT, FSA_MOUNT_FLAG_LOCAL_MOUNT, nullptr, 0);

    note("  " RAM_DEV ": mount %d", (int)r);
    problem[which] = "no RAM disk";
    if (r != FS_ERROR_OK)
        return false;
    r = FSAGetFreeSpaceSize(fsa, RAM_MOUNT, &room);
    note("  its room: %u KB (%d)", (unsigned)(room / 1024), (int)r);
    if (r == FS_ERROR_OK && room >= ROOM && (img = changed_file(fsa, which, &size))) {
        problem[which] = "the RAM disk wasn't written";
        r = FSAOpenFileEx(fsa, ram_path[which], "w", (FSMode)0x666, FS_OPEN_FLAG_NONE, 0, &f);
        if (r == FS_ERROR_OK) {
            r = FSAWriteFile(fsa, img, 1, size, f, 0);
            FSACloseFile(fsa, f);
            back = read_file(fsa, ram_path[which], 0, &size2);
            ok = r == (FSError)size && back && size2 == size && memcmp(back, img, size) == 0;
        }
        note("  %s: written %d, read back %s", ram_path[which], (int)r, ok ? "the same" : "NOT the same");
    }
    free(back);
    free(img);
    note("  unmount %d", (int)FSAUnmount(fsa, RAM_MOUNT, FSA_UNMOUNT_FLAG_NONE));
    if (ok)
        problem[which] = nullptr;
    return ok;
}

/* Makes it as the settings say. make: the files (again) too; scan: and what goes in them.
 * log: write it down even if all went well (some SD cards take many seconds for that) */
static void apply(bool make, bool scan, bool log)
{
    const bool want[2] = { enabled, enabled && in_wii_vc };
    bool all_good = true;

    if (Mocha_InitLibrary() != MOCHA_RESULT_SUCCESS) {
        problem[0] = problem[1] = "Mocha isn't available";
        note("%s", problem[0]);
        write_log(true);
        return;
    }
    if (make) {
        FSAClientHandle fsa;
        bool good[2];

        /* (Nothing is to point to the files while they're written) */
        for (int i = 0; i < 2; i++) {
            file_ready[i] = false;
            problem[i] = "another system version, or another plugin changed the same place";
            good[i] = switch_to(i, false, false);
            note("Nintendo's boot file %d in use: %s", i, good[i] ? "yes" : "NOT KNOWN");
        }
        FSAInit();
        fsa = FSAAddClient(nullptr);
        if (fsa <= 0 || Mocha_UnlockFSClientEx(fsa) != MOCHA_RESULT_SUCCESS) {
            problem[0] = problem[1] = "no access to the storage";
            note("%s", problem[0]);
        } else {
            if (scan)
                find_own_slots(fsa);
            for (int i = 0; i < 2; i++)
                file_ready[i] = good[i] && make_file(fsa, i);
        }
        if (fsa > 0)
            FSADelClient(fsa);
    }
    note("Nintendont: %s", leave_nintendont ? "left alone" : "too");
    for (int i = 0; i < 2; i++) {
        const bool good = switch_to(i, want[i] && file_ready[i], file_ready[i]);

        note("%s: %s, file: %s, switch: %s", i ? "Wii VC" : "Wii mode", want[i] ? "on" : "off",
             file_ready[i] ? "ready" : problem[i], good ? "done" : "FAILED");
        if (file_ready[i])
            problem[i] = good ? nullptr : "the system software wasn't changed";
        all_good = all_good && good && file_ready[i];
    }
    Mocha_DeInitLibrary();
    if (log || !all_good)
        write_log(!all_good);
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

static void wii_vc_changed(ConfigItemBoolean *, bool value)
{
    in_wii_vc = value;
    settings_changed = true;
    WUPSStorageAPI_StoreBool(nullptr, KEY_WII_VC, value);
}

static WUPSConfigAPICallbackStatus menu_opened(WUPSConfigCategoryHandle root)
{
    char line[160];
    size_t n = 0;

    WUPSConfigAPICreateCategoryOptionsV1 general_page = { .name = "General" };
    WUPSConfigCategoryHandle general;

    slots_menu_opened();
    /* (The menu shows pages first, whatever comes before them. A page is to be filled
     * before it's added: its handle is no good after that) */
    if (WUPSConfigAPI_Category_Create(general_page, &general) == WUPSCONFIG_API_RESULT_SUCCESS) {
        WUPSConfigItemBoolean_AddToCategoryEx(general, KEY_ENABLED, "Pro Controller in Wii mode", true, enabled,
                                              enabled_changed, "on", "off");
        WUPSConfigItemBoolean_AddToCategoryEx(general, KEY_WII_VC, "In Wii games on the Wii U Menu", true, in_wii_vc,
                                              wii_vc_changed, "on", "off");
        WUPSConfigItemBoolean_AddToCategoryEx(general, KEY_NINTENDONT, "In Nintendont", true, leave_nintendont,
                                              nintendont_changed, "Nintendont's own support", "ProMote");
        slots_add_default_to_menu(general);
        if (WUPSConfigAPI_Category_AddCategory(root, general) != WUPSCONFIG_API_RESULT_SUCCESS)
            WUPSConfigAPI_Category_Destroy(general);
    }
    slots_add_to_menu(root);
    for (int i = 0; i < 2; i++)
        if (problem[i]) {
            snprintf(line, sizeof(line), "%s NOT WORKING: %s", i ? "Wii U Menu games:" : "Wii mode:", problem[i]);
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
    if (slots_menu_closed())
        settings_changed = file_settings_changed = true;
    if (!settings_changed)
        return;
    WUPSStorageAPI_SaveStorage(false);
    apply(file_settings_changed, false, false);
    settings_changed = file_settings_changed = false;
}

INITIALIZE_PLUGIN()
{
    WUPSConfigAPIOptionsV1 options = { .name = "ProMote" };

    if (WUPSStorageAPI_GetBool(nullptr, KEY_ENABLED, &enabled) != WUPS_STORAGE_ERROR_SUCCESS)
        enabled = true;
    if (WUPSStorageAPI_GetBool(nullptr, KEY_NINTENDONT, &leave_nintendont) != WUPS_STORAGE_ERROR_SUCCESS)
        leave_nintendont = true;
    if (WUPSStorageAPI_GetBool(nullptr, KEY_WII_VC, &in_wii_vc) != WUPS_STORAGE_ERROR_SUCCESS)
        in_wii_vc = true;
    slots_load();
    WUPSConfigAPI_Init(options, menu_opened, menu_closed);
    apply(true, true, true);
}
