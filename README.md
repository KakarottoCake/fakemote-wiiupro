# ProMote: fakemote for the Wii U Pro Controller
_For the Wii U's Wii mode (vWii): a Wii U Pro Controller plays Wii games
as a Classic Controller, a Wii Remote + Nunchuk, or a sideways Wii Remote._

A fork of [fakemote](https://github.com/xerpi/fakemote) by xerpi, by way of
[itskobold's](https://github.com/itskobold/fakemote). The DualShock 3 and 4 support of
those is still in the source but left out of this build to make room: use theirs for
those controllers.

## Controls
A Wii U Pro Controller the console is paired with connects when one of its buttons is
pressed. **It defaults to Classic Controller mode.** Hold the right stick click (R3) and press
the D-pad to change layout; the LEDs show which, with a short buzz.

| R3 + | Layout | LEDs |
|:--|:--|:--|
| Right | Classic Controller | right two |
| Up | Wii Remote + Nunchuk, pointer snaps back to the center | inner two |
| Down | Wii Remote + Nunchuk, pointer stays where it's left | outer two |
| Left | Sideways Wii Remote | left two |

| Pro Controller | Remote + Nunchuk | Sideways Remote | Classic Controller |
|:--|:--|:--|:--|
| Left stick | Nunchuk stick | D-pad | Left stick |
| Right stick | Pointer | Pointer | Right stick |
| D-pad | D-pad | D-pad, turned | D-pad |
| A / B | A / B | 2 / 1 | A / B |
| Y / X | 1 / 2 | 1 / 2 | Y / X |
| L / ZL | C / Z | A / B | L / ZL |
| ZR | B | B | ZR |
| R | Shake the Remote | Shake the Remote | R |
| Left stick click | Shake the Nunchuk | | |
| Right stick click | Hide / show pointer | Hide / show pointer | Hide / show pointer |
| + / - / HOME | + / - / HOME | + / - / HOME | + / - / HOME |

- A tap of the right stick click hides the pointer (as a Wii Remote pointed away from
  the screen) or brings it back. The Classic Controller layout starts with it hidden.
- **Asked to press 1 + 2?** Press **HOME** on the Pro Controller instead (*Reconnect* in the
  HOME Menu's Wii Remote Settings).
- Holding R and moving the right stick tilts the Wii Remote instead of pointing with it.
- R3 with L (or ZL) raises the pointer's resting point and range, R3 with R (or ZR) lowers
  them (tap or hold), until the game is closed: games differ in where the middle is (nothing needed in
  Super Mario Galaxy, about 5 taps down in Metroid Prime Trilogy).
- It has no motion sensor: a shake swings the accelerometer for as long as the button
  is held (a third of a second at least).
- \- and + together save the diagnostic log.
- A controller paired on the Wii U side only is taken on trial when it asks to connect,
  and kept if it says it's a Wii U Pro Controller.

## Installation
Download a release and follow its README. In short: copy `promote.wps` to
`wiiu/environments/aroma/plugins` on the SD card and restart the console. It's an Aroma
plugin (`wiiu-plugin/`) that brings ProMote into all of Wii mode, and into the Wii games on the
Wii U Menu (eShop games and Wii VC injects); nothing is installed there. If such a game asks,
choose the Wii Remote, not the GamePad: in GamePad mode the controller doesn't connect.

**Not on Aroma? Use [v0.3](https://github.com/yossariano/fakemote-wiiupro/releases).** Up to
then ProMote was a cIOS for one slot, with an installer for it. The plugin stays out of such a
slot.

## Compilation

##### 1) Install `devkitARM`
- Download and install [devkitARM](https://devkitpro.org/wiki/Getting_Started)
   - Make sure to install the `devkitarm-cmake` package when using `pacman`

##### 2) Install `stripios`
1) Download `stripios`'s source code from [Leseratte's d2xl cIOS](https://github.com/Leseratte10/d2xl-cios/tree/master/stripios)
2) Compile it:
   ```bash
   g++ main.cpp -o stripios
   ```
3) Install it:
   ```bash
   cp stripios $DEVKITPRO/tools/bin
   ```

##### 3) Build `FAKEMOTE.app`
The configure step applies the fixes in `patches/` to the `embedded-game-controller` submodule (once).

1. `mkdir build && cd build`
2. Configure it with CMake. Two options:\
  &ensp;a. `arm-none-eabi-cmake ..`\
  &ensp;b. `cmake -DCMAKE_TOOLCHAIN_FILE:FILEPATH=$DEVKITPRO/cmake/devkitARM.cmake ..`
3. `make` (or `ninja` if configured with `-G Ninja`)
4. `FAKEMOTE.app` will be generated

I recommend passing `-DCMAKE_COLOR_DIAGNOSTICS:BOOL=TRUE`, especially when using Ninja.

##### The Wii U Pro Controller build
The module has a fixed amount of room, and the Pro Controller's layouts don't fit next to
the USB controllers. The build given out for the Wii U is configured with:

- `-DFAKEMOTE_WIIU_ONLY=ON`: no USB controller drivers (DualShock 3 and 4 by cable).
  Without it the link fails for lack of room.
- `-DFAKEMOTE_QUIET_LOG=ON`: the diagnostic log is written only when asked for (- and +),
  not at every start.

The Bluetooth DS4's speaker is left out too, unless configured with
`-DFAKEMOTE_DS4_SPEAKER=ON` (which then doesn't link until room is made).

## Credits
- [Dolphin emulator](https://dolphin-emu.org/) developers
- [Wiibrew](https://wiibrew.org/) contributors
- [d2x cIOS](https://github.com/davebaol/d2x-cios) developers
- [Aurelio Mannara](https://twitter.com/AurelioMannara/)
- _neimod_, for their [Custom IOS Module Toolkit](http://wiibrew.org/wiki/Custom_IOS_Module_Toolkit)
- Everybody else who helped me!
- ...and everybody who made Wii's scene a reality! 👍

## Disclaimer
````
THIS APPLICATION COMES WITH NO WARRANTY AT ALL, NEITHER EXPRESSED NOR IMPLIED.
NO ONE BUT YOURSELF IS RESPONSIBLE FOR ANY DAMAGE TO YOUR WII CONSOLE BECAUSE OF A IMPROPER USAGE OF THIS SOFTWARE.
````
