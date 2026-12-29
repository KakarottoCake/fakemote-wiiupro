/* Installs fakemote's Wii U Pro Controller cIOS to a slot of Wii mode, from the
 * Wii U Menu (Aroma): one question, one install, from the files built in.
 *
 * The cIOS is built on the console's own IOS58 with the d2x modules and
 * FAKEMOTE.app, as the d2x cIOS installer would from the same map. The code
 * that reads the base IOS, patches it and writes the slot is vWii Compat
 * Installer's (see README.md); this file is the program around it. */
#include <coreinit/filesystem_fsa.h>
#include <coreinit/launch.h>
#include <coreinit/screen.h>
#include <malloc.h>
#include <mocha/mocha.h>
#include <padscore/kpad.h>
#include <sndcore2/core.h>
#include <string>
#include <sysapp/launch.h>
#include <vector>

#include "FSAUtils.h"
#include "InputUtils.h"
#include "MenuUtils.h"
#include "ScreenUtils.h"
#include "StateUtils.h"
#include "cios_build.h"
#include "installer.h"
#include "log.h"

#ifndef CIOS_SLOT
#define CIOS_SLOT 253
#endif
#define CIOS_BASE 58
#ifndef MODULE_VERSION
#define MODULE_VERSION "?"
#endif

/* (The Compat Installer's files expect these) */
uint8_t *screen_buffer;
uint32_t screen_size;
FSAClientHandle fsaClient;

static bool mounted, fsa_up, mocha_up;

static bool mount_wii_storage(void)
{
    FSAInit();
    fsaClient = FSAAddClient(nullptr);
    fsa_up = true;
    if (Mocha_UnlockFSClientEx(fsaClient) != MOCHA_RESULT_SUCCESS)
        return false;
    FSAMount(fsaClient, "/dev/slccmpt01", "/vol/slccmpt01", FSA_MOUNT_FLAG_LOCAL_MOUNT, nullptr, 0);
    return true;
}

static void wait_any(const char *what)
{
    Input input;

    WUPI_putstr(what);
    while (State::AppRunning()) {
        input.read();
        if (input.get(TRIGGER, PAD_BUTTON_ANY))
            return;
    }
}

/* True if Wii mode's storage was opened: the console is then restarted at the
 * end, not left running (see main()) */
static bool run(void)
{
    const std::string slot = std::to_string(CIOS_SLOT);
    std::vector<std::string> header = {
        "ProMote: play Wii games with a Wii U Pro Controller",
        "",
        "Installs ProMote (d2x v11 beta 1 + fakemote " MODULE_VERSION ") to slot " + slot + " of Wii mode.",
        "Whatever is in slot " + slot + " is replaced.",
        "No other slot and nothing else in Wii mode is changed.",
        "The console restarts when it's done.",
        "",
        "Install?",
    };

    if (ShowMenu(header, { "Yes, install", "No, exit" }, 1, true) != 0)
        return false;
    WUPI_resetScreen();
    if (!(mounted = mount_wii_storage())) {
        WUPI_putstr("Error: could not open Wii mode's storage (/vol/slccmpt01).");
        wait_any("Press ANY button to exit.");
        return false;
    }
    if (InstallD2XCustomSlot("embedded:/d2x", CIOS_SLOT, CIOS_BASE)) {
        WUPI_resetScreen();
        WUPI_Log("ProMote is installed to slot %d.\n", CIOS_SLOT);
        WUPI_Log("In USB Loader GX set a game's IOS to %d (not the loader's).\n", CIOS_SLOT);
        WUPI_Log("Start the game, then press a button on the Pro Controller.\n");
        WUPI_Log(" \n");
        WUPI_Log("Defaults to Classic Controller mode.\n");
        WUPI_Log("R3 + Right: Classic Controller\n");
        WUPI_Log("R3 + Up:    Wii Remote and Nunchuk (Center Snap)\n");
        WUPI_Log("R3 + Down:  Wii Remote and Nunchuk (Free Pointer)\n");
        WUPI_Log("R3 + Left:  Sideways Wii Remote\n");
        WUPI_Log("R3 alone:   Hide or show the pointer\n");
        WUPI_Log(" \n");
        WUPI_Log("If the controller isn't connecting in Wii mode, try re-pairing it in Wii U.\n");
        WUPI_Log(" \n");
    } else {
        WUPI_Log("ProMote was NOT installed. If nothing above says it was writing,\n");
        WUPI_Log("slot %d is as it was; otherwise run this again.\n", CIOS_SLOT);
    }
    WUPI_Log("The console will now restart.\n");
    wait_any("Press ANY button to restart the console.");
    return true;
}

int main()
{
    int32_t tv_size, drc_size;

    State::init();
    AXInit();
    AXQuit();
    WPADInit();
    KPADInit();
    WPADEnableURCC(1);

    OSScreenInit();
    tv_size = OSScreenGetBufferSizeEx(SCREEN_TV);
    drc_size = OSScreenGetBufferSizeEx(SCREEN_DRC);
    screen_size = tv_size + drc_size;
    screen_buffer = (uint8_t *)memalign(0x100, screen_size);
    OSScreenSetBufferEx(SCREEN_TV, screen_buffer);
    OSScreenSetBufferEx(SCREEN_DRC, screen_buffer + tv_size);
    ScreenUtils_Enable();
    ScreenUtils_ClearBuffer(0);

    bool restart = false;

    mocha_up = Mocha_InitLibrary() == MOCHA_RESULT_SUCCESS;
    if (!mocha_up) {
        WUPI_resetScreen();
        WUPI_putstr("Error: Mocha not found, this needs to run from Aroma.");
        wait_any("Press ANY button to exit.");
    } else {
        restart = run();
    }

    /* Wii mode started after an install has come up with no paired controllers,
     * and the console had lost them too from then on (seen several times,
     * 2026-12-28; cause not known, and a restart first doesn't always avoid
     * it). To be on the safe side the console is restarted here whenever Wii
     * mode's storage was opened. Otherwise back
     * to the Wii U Menu, asked for unless HOME already did. Either is waited
     * for: returning from main() without it leaves the console hung on this
     * program's last screen. */
    if (!State::isExiting()) {
        /* (A whole-system reboot, as after turning the console off and on.
         * The lighter OSForceFullRelaunch() + SYSLaunchMenu() was tried on a
         * console: fine once, and the controllers lost another time.) */
        if (restart)
            OSLaunchTitlel(OS_TITLE_ID_REBOOT, 0);
        else
            SYSLaunchMenu();
        while (State::AppRunning()) {
        }
    }

    if (fsa_up) {
#ifdef UNMOUNT_AT_EXIT
        /* Left out: the one build tried without the problem described above
         * didn't unmount (and the console was restarted after it). Not known
         * to matter. */
        if (mounted)
            FSAUnmount(fsaClient, "/vol/slccmpt01", FSA_UNMOUNT_FLAG_NONE);
#endif
        FSADelClient(fsaClient);
        FSAShutdown();
    }
    if (mocha_up)
        Mocha_DeInitLibrary();
    KPADShutdown();
    WPADShutdown();
    State::shutdown();
    free(screen_buffer);
    return 0;
}
