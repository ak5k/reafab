# ReaFab

## Fabulous REAPER plug-in controller extension

A REAPER extension to emulate digital console type of workflow for setting channelstrip plugin parameters in the context of currently selected track/channel. Registers 64 custom actions which function as kind of API based virtual control surface, or 'dynamic' macro controls. Similar to Quick Controls in Cubase, except allows for e.g. switching EQ bands as 'pages'. 8 endless rotary encoders in MIDI Relative mode and 24 buttons are supported, and in practice required. Controllers with 32 encoders, such as the BCR2000, are supported too. 8 buttons are reserved for navigating the 'virtual channelstrip'. Built-in support for some [FabFilter](https://www.fabfilter.com)s, the [ReEQ](https://forum.cockos.com/showthread.php?t=213501) and some stock REAPER plugins.

- 8 encoders, 24 buttons. MIDI Relative mode for instant pickup without need for parameter feedback or soft pickup, and for wide hardware support. Last 8 buttons function as plugin selectors; "1st, 2nd, 3rd etc supported plugin".
- Hopefully sensible defaults for some common plugins. ReaFab should be able to deliver OOTB console type EQing experience with ReEQ, ReEQ 2 and FabFilter Pro-Q 3 and 4 (with band dynamics too).
- Encoder2 is a second set of 32 encoders, in 4 rows of 8. It controls the bands 1 to 8 of an EQ at once, with a column for each band. On plugins without bands, the first row repeats the encoders 1 to 8, and some have more parameters in the other rows, such as the side chain EQ of FabFilter Pro-C 3. See [32 encoders](#32-encoders).
- Operates in the context of currently selected track, automatically assigning controls (ReaFab actions/commands) to detected plugins based on plugin control map support. Detection is based on plugin and parameter names.
- Can be controlled and configured via ReaScript API.
- Plug-in support can be extended practically endlessly with ReaScripting. See `scripts` folder for example.
- Scripts can function purely as custom config files, programmatically control ReaFab itself, or both. Can be expanded to 'infinite page' controller by ReaScripting, e.g. switching between different ReaFab customized configurations.
- ReaScript API functions `reaper.Fab_{Do, Dump, Get, Map, Clear}` for giving direct control input, dumping control map into file, getting absolute target plugin index and parameter and creating new and clearing control maps.
- The first encoder turn or button press after you select another track opens the FX chain window at the controlled FX. An FX button hides the window if it already shows that FX. If you hide that window with a ReaFab FX button, it stays hidden until you show it with one.
- FX inside containers are not controlled.
- If [ReaImGui](https://codeberg.org/cfillion/reaimgui) 0.10 or later is installed, registers ReaFab Monitor action, which opens up a small monitor window showing current control map for selected plugin on selected track.

### Installation and recommendations

- Install platform specific library file into REAPER UserPlugins directory.
- Set hardware MIDI controller encoders to MIDI Relative. E.g. in X-Touch Mini, set Encoder minval to Relative1. With Akai MPK series (those with endless encoders) use INC/DEC2 mode.
- Map corresponding MIDI controls to ReaFab actions. Encoders in Relative mode.
- Use momentary buttons, which send a value when pressed and 0 when released. ReaFab ignores the 0.
- Using native REAPER actions to navigate tracks will 'increase productivity'.
- Configure REAPER to 'Only allow one FX chain window open at a time, Open track FX window on track change, Only if any FX window is open'. Otherwise screen will get cluttered.

![image](https://i.imgur.com/bAVdj05.gif)

### 32 encoders

Map the encoders of the controller to the actions ReaFab Encoder2 1-32, also in Relative mode. In scripts, they are the commands 33-64. On an EQ:

```text
Encoder2  1-8   frequency of bands 1-8
Encoder2  9-16  gain
Encoder2 17-24  Q or bandwidth
Encoder2 25-32  dynamic range, or the type in ReEQ 1
```

Pro-MB has threshold, range, high crossover and level in these rows, and ReaXcomp threshold, ratio, top frequency and gain. The ReaFab Monitor shows what each encoder controls.

- They don't change the selected band, and don't turn on a band that isn't in use. Select the band with the buttons 1 and 2, and press encoder 1 to turn it on, twice in ReEQ 1. ReaEQ needs no such press.
- The bands above 8 are only on the encoders 1 to 8, which control the selected band.
- A plugin that only has mappings of your own for the commands 1-24 ignores Encoder2, until you map the commands 33-64, too.

## Build and test

Needs CMake 4.2 or later. The build system is in [reaper-common](https://github.com/ak5k/reaper-common), a submodule. The presets are `windows` (Visual Studio), `macos` (Xcode) and `linux`:

```sh
git clone --recurse-submodules https://github.com/ak5k/reafab
cd reafab
cmake --preset linux
cmake --build --preset linux
ctest --preset linux -j
```

The build installs the plug-in to your REAPER; add `-DCMAKE_INSTALL_PREFIX=<folder>` to the `cmake --preset` command to install it elsewhere. Quit REAPER before you build again on Windows.

## System requirements

See the [system requirements](https://github.com/ak5k/reaper-common/blob/main/docs/system-requirements.md) of the released files.
