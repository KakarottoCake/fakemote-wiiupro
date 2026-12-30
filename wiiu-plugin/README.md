# ProMote as an Aroma plugin

`promote.wps` brings ProMote into every IOS that Wii mode starts, with no cIOS slot of its
own. It writes nothing to the console's storage: all of it is in memory, made anew at each
start of the console.

- `src/main.cpp`: at the console's start, reads Wii mode's boot program (`c2w.img`) from the
  console, has it changed, and puts the copy on the system's RAM disk. The settings.
- `src/c2w_patch.c`: checks that file by its SHA-1 and puts the hook into it. Another
  version is refused. The console's key is read for this at run time and never kept.
- `src/mcp_switch.h`: makes the system start Wii mode with the copy, or with its own again.
  Each word is checked first: unknown ones are left alone and the plugin stays off.
- `src/slot_scan.c`: finds the cIOS slots that have a fakemote or ProMote of their own.
- `hook/`: what goes into the boot program. Each IOS hands it on to the next one, and
  starts ProMote with the console's Bluetooth module (OH1). It stays out of the slots
  found above, and out of Nintendont unless set otherwise.

## Building

Needs devkitARM (the module and the hook), devkitPPC, wut, wups, mbedtls (the wiiu
portlib) and [libmocha](https://github.com/wiiu-env/libmocha).

    # the module, from the repository's top (see the main README)
    cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=$DEVKITPRO/cmake/devkitARM.cmake \
        -DFAKEMOTE_WIIU_ONLY=ON -DFAKEMOTE_QUIET_LOG=ON
    cmake --build build
    # the hook with the module in it, then the plugin
    sh wiiu-plugin/hook/build.sh "$PWD/build/FAKEMOTE-friiv.app"
    make -C wiiu-plugin [LIBMOCHA=<libmocha's folder>]

`test/` has checks for a PC. They need files from your own console, which are Nintendo's
and not to be passed on: none are here. `emu.py` (Python with unicorn) runs the real boot
program and IOS kernels through chains of IOS changes.

## Log

If something doesn't work, `sd:/wiiu/promote.log` says what. Make an empty file of that
name to have it written each time.
