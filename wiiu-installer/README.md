# Install ProMote: the Wii U-side installer

Installs ProMote, the d2x cIOS with fakemote's Wii U Pro Controller module to a slot of
Wii mode (253), from the Wii U Menu under Aroma. One screen, one question; no
Wii Remote, no Homebrew Channel, nothing to copy besides this one `.wuhb`.

It builds the cIOS as the d2x cIOS installer would: the console's own IOS58,
patched by the map (`ciosmaps.xml`), with the d2x modules and `FAKEMOTE.app`
appended. All of those are built into the program. It writes nothing if a
patch doesn't match the console's IOS58 or a module is missing, and it writes
to that one slot only.

**Status: tested on one console.** The slot it writes loads and works.

It restarts the console when it has finished.

**Known problem:** the console can lose its paired controllers (all of them need
pairing again from the Wii U Menu). First blamed on starting Wii mode straight after
an install, but it has also happened after a full reboot and a game that worked, at
the next launch. The cause isn't known.

## Building

Needs devkitPPC, wut, mbedtls (the wiiu portlib) and
[libmocha](https://github.com/wiiu-env/libmocha).

    make D2X_DIR=<folder> MODULE_VERSION=v79 [LIBMOCHA=<libmocha's folder>] [SLOT=253]

`D2X_DIR` is a d2x cIOS installer folder set up for fakemote as the main README
describes: its `ciosmaps.xml` with the FAKEMOTE content added to base 58, and one
version folder (`d2x-v11-beta1-vWii`) holding the modules and `FAKEMOTE.app`.
The output is `procontroller_cios.wuhb`, for `sd:/wiiu/apps`.

## Whose code this is

The part that does the work is not ours. These files are from
[vWii Compat Installer](https://github.com/Xpl0itU/vwii-compat-installer)
(TheLordScruffy, DaThinkingChair, zer00p and contributors; commit `dfae4ac`),
GPLv2, its licence in `LICENSE.compat-installer`:

- unchanged: `src/installer.*`, `FSAUtils.*`, `uid_sys.*`, `content_map.*`,
  `PathRules.*`, `log.*`, `ScreenUtils.*`, `MenuUtils.*`, `InputUtils.*`,
  `StateUtils.*`, `EndianUtils.h`, `wad_tools/`, `include/title.h`;
- cut down to what one cIOS needs: `src/ios_common.cpp` and `include/ios_common.h`
  (reading the base IOS, writing the slot), `src/cios_build.cpp` (from its
  `d2x_patcher.cpp`, itself adapted from d2x-cios-installer by davebaol, xperia64,
  blackb0x / wiidev). Added there: a slot of the caller's choosing, the files
  built in, and failing without writing when a module or a patch doesn't fit.

`tinyxml2` is Lee Thomason's (zlib licence). Ours: `src/main.cpp`,
`gen_embedded.py`, the Makefile.

The d2x modules built into a release are d2x cIOS's (v11 beta 1, vWii), GPLv2.
