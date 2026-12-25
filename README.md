<div align="center">

# PS3 Headset Output w/ HeadsetRGB

<img src="app/ICON0.PNG" alt="HeadsetRGB icon" width="320">

**Every sound of the PS3 in your USB headset, and its lighting set on the PS3.**

[![Release](https://img.shields.io/github/v/release/MrPrinceYL/PS3-Headset-Output?color=2FAF36)](https://github.com/MrPrinceYL/PS3-Headset-Output/releases/latest)
[![Downloads](https://img.shields.io/github/downloads/MrPrinceYL/PS3-Headset-Output/total?color=2FAF36)](https://github.com/MrPrinceYL/PS3-Headset-Output/releases)
[![Platform](https://img.shields.io/badge/Platform-PS3_CFW_(Cobra)-orange.svg)](#installation)
[![License: GPL v2](https://img.shields.io/badge/License-GPL_v2-blue.svg)](LICENSE)

[Features](#features) · [HeadsetRGB](#headsetrgb) · [Installation](#installation) · [Supported headsets](#supported-headsets) · [Help](#help)

</div>

---

The PS3 gives a third-party headset voice chat only: "all audio to the headset"
is reserved for Sony's own ones. This project lifts that limit. It has three
parts, and only the first one is required:

| Part | What it does |
|---|---|
| **Plugin** (`headset_output.sprx`) | All sound of the XMB, PS3 games, videos and apps in the headset, TV silent, volume wheel |
| **HeadsetRGB** (app) | Sets the headset's lighting on the PS3 |
| **PS2 patch** (`ps2_netemu`) | The same for PS2 games |

> [!CAUTION]
> Tested on **one** setup: CECH-2004B, 4.84 Rebug REX (CEX), Cobra 8.1,
> webMAN MOD, Razer Kraken V3 HyperSense (USB). The plugin contains no
> addresses of one firmware, so it is made for other CFW versions too, but
> nobody has tested them yet. A part that does not find what it needs switches
> itself off and says so in the log. Use it at your own risk and keep a
> [recovery USB stick](#the-ps3-no-longer-starts) ready.

## Features

- **All sound in the headset:** XMB, PS3 games, XMB video player, YouTube, apps.
- **The TV is silent** (HDMI, AV, optical) while the headset is connected.
  Unplug it and the sound is back on the TV.
- **The headset's volume wheel works:** levels 0 to 10, one per notch, 5 at
  boot, 0 is silent. One notification ("Headset Volume: 7") when you stop.
- **Plug it in and out at any time:** sound, wheel and lighting come back by
  themselves.
- **Lighting:** mode, colors and brightness, kept after restarts and used
  in the XMB, games, videos and PS2 games.
- **PS2 games** with the optional patch, with "Headset Volume" in the PS menu.
- **No system file is changed** by the plugin and the app. The PS2 patch
  changes the emulator and can be removed again.

---

## HeadsetRGB

The headset part of [OpenRGB](https://github.com/CalcProgrammer1/OpenRGB) as a
PS3 app: no PC needed to change the headset's color.

<p align="center"><img src="docs/images/headsetrgb_main.png" alt="HeadsetRGB: a static color for the Razer Kraken V3 HyperSense" width="800"></p>

| Breathing with two colors | Five presets for each headset |
|---|---|
| <img src="docs/images/headsetrgb_breathing.png" alt="HeadsetRGB: breathing with two colors"> | <img src="docs/images/headsetrgb_presets.png" alt="HeadsetRGB: the list of presets"> |

- Ready-made colors, or your own with red, green and blue.
- Shows only the modes the connected headset has.
- Made for 16:9 and 4:3 screens.
- Background music: Triangle turns it off and on, the app remembers it.

| Button | Main screen | Presets |
|---|---|---|
| Up / Down (or left stick) | Select a line | Select a preset |
| Left / Right (or left stick) | Change it | |
| L1 / R1 | Change it in big steps | |
| **X** | **Apply and save** | Load and apply |
| Square | Open the presets | Save the settings here (press twice to replace a used one) |
| Triangle | Music off / on | Delete (press twice) |
| Circle | Credits | Back |

Nothing changes until you press X; the headset follows within a second. Close
the app like any other with the PS button. The mode "Headset default" leaves the
headset alone again: its own effect comes back when it is plugged in again.
The table does not tell everything: old-school players may remember a certain
order of buttons.

<details>
<summary>Use your own background music</summary>

Export a track as **WAV, 16 bit** (for example with
[Audacity](https://www.audacityteam.org)), name it `headset_rgb_music.wav` and
copy it to `dev_hdd0/tmp/` on the PS3 (100 MB at most).

</details>

---

## Installation

You need a PS3 with a CFW with **Cobra** and **webMAN MOD**, a PC in the same
network, a USB headset, and the ZIP file of the
[latest release](https://github.com/MrPrinceYL/PS3-Headset-Output/releases/latest),
unpacked.

### 1. Connect to the PS3

1. On the PS3, open **Settings > Network Settings > Settings and Connection
   Status List** and note the **IP Address**. Go back to the XMB and leave the PS3 on.
2. On the PC, type `ftp://` and that address into the address bar of File
   Explorer (for example `ftp://192.168.1.50`) and press Enter. FileZilla or
   another FTP program works too; no user name or password.

### 2. Plugin

1. Copy `ps3_ready/plugins/headset_output.sprx` into `dev_hdd0/plugins/` on
   the PS3. If there is no `plugins` folder, create it.
2. Copy `dev_hdd0/boot_plugins.txt` from the PS3 to the PC and keep a second
   copy as a backup. Open it with Notepad, add this line (the other lines
   stay) and copy it back:
   ```text
   /dev_hdd0/plugins/headset_output.sprx
   ```
   If the PS3 has no `boot_plugins.txt`, create one with just that line.
3. Plug the headset in and restart the PS3.
4. Once: **Settings > Accessory Settings > Audio Device Settings**, select the
   headset as **output device**.
5. Turn the wheel: after a moment the level is shown.

### 3. HeadsetRGB (optional)

1. Copy `ps3_ready/packages/HeadsetRGB.pkg` into `dev_hdd0/packages/` on the
   PS3, or onto a USB stick.
2. Install it on the PS3 with **Package Manager > Install Package Files**.
3. Start **HeadsetRGB** in the Game column with the headset plugged in.

The app only saves the settings; the plugin sends them to the headset. In PS2
games the patch below does it.

### 4. PS2 games (optional)

PS2 games run in the PS3's built-in PS2 emulator, where the plugin is not
active. A small installer adds the headset to the emulator on your PS3: the
game's sound plays in the headset instead of the TV, the wheel changes the
level, and the PS menu of the game gets **Headset Volume** (Off, 1..10).
Unplug the headset and the sound is back on the TV.

The installer needs the PS2 emulator of 4.84 CEX. It checks the file on your
PS3 first and changes nothing if it is a different one.

1. Install [Python 3](https://www.python.org/downloads/) on the PC (free).
   In the first installer window, tick **"Add python.exe to PATH"**.
2. PS3 on, in the XMB.
3. In the download, open `ps2_netemu` and double-click
   `install_hs_netemu.bat`. If Windows shows "Windows protected your PC",
   click **More info > Run anyway**.
4. Enter the PS3's IP address and wait for `done: emulator patched and
   verified on the PS3`.
5. Plug the headset in and start a PS2 game.

**Together with the other PS2 emulator patches:** the three PS2 emulator
patches, [PS3-Dualsense](https://github.com/MrPrinceYL/PS3-Dualsense)
(DualSense), [PS3-PS2NetEMU-MCSlots](https://github.com/MrPrinceYL/PS3-PS2NetEMU-MCSlots)
("Assign Slots") and [PS3-Headset-Output](https://github.com/MrPrinceYL/PS3-Headset-Output)
(headset), work in any combination and in any order. Each installer keeps
the other patches, and each patch can be updated or removed on its own. The
PS menu always shows "Headset Volume", "Assign Slots", "Controller Settings".
Use the latest release of each patch: they are kept compatible with each
other. If an installer refuses, or another patch is gone after installing,
one of them is an old release from before the patches could be combined:
update it to its latest release and run its installer again.

`remove_hs_netemu.bat` takes exactly this patch out again. Details:
[`ps2_netemu/README.txt`](ps2_netemu/README.txt).

> [!NOTE]
> scetool and the PS3 keys may not be redistributed, so they are not in the
> download. The installer fetches them once from aldostools' public
> repositories ([webMAN-MOD](https://github.com/aldostools/webMAN-MOD):
> `scetool.exe`, `zlib1.dll`; [Mamba](https://github.com/aldostools/Mamba):
> key files) and checks each file against a fixed hash. Sony's emulator itself
> is never downloaded or shipped: the one on your PS3 is patched.

### Updating

Replace `dev_hdd0/plugins/headset_output.sprx` and restart the PS3, install the
new `HeadsetRGB.pkg` over the old one and, for PS2 games, run
`install_hs_netemu.bat` again. Settings and presets are kept.

---

## Supported headsets

**Sound:** any USB headset the PS3 accepts as an audio device. Bluetooth
headsets get the sound too, but their buttons are not read.

**Volume wheel or buttons:** most USB headsets (standard HID Consumer Control).
A standard mute button switches level 0 on and off (not tested: the test
headset has none). The media keys of a USB keyboard change the volume too. In
PS2 games the wheel works with the Kraken V3's format; other headsets use
"Headset Volume" in the PS menu.

**Lighting:**

| Headset | Modes |
|---|---|
| Razer Kraken V3 HyperSense (**tested**) | Off, Static, Breathing (1-2 colors), Spectrum; brightness |
| Razer Kraken V3, V3 X, Kitty V2 Pro, Kitty Black Edition V2 | Off, Static, Spectrum; brightness |
| Razer Kraken V4, Kitty V3 Pro (wired, wireless) | Off, Static, Spectrum |
| Razer Kraken 7.1, 7.1 Chroma, 7.1 V2, Ultimate | Off, Static, Breathing, Spectrum |
| Razer Kraken Kitty Edition, Tiamat 7.1 V2 | Off, Static, Breathing, Spectrum; brightness |
| Logitech G933, Roccat Elo 7.1, SteelSeries Siberia 350, SteelSeries Arctis 5 | Off, Static |
| SteelSeries Arctis Nova 3 | Off, Static, Breathing, Spectrum, color shifts; speed |

Only the Kraken V3 HyperSense was tested on a PS3. For the others the app
produces the same USB reports as OpenRGB's code (compared byte for byte).

Not supported, because their lighting needs answers from the headset or a
constant stream: Corsair Void, Fractal Scape, Logitech G633/G635/G733/G935,
Creative XG6. Headsets OpenRGB does not know (such as the Kraken V4 X) are
not supported either.

---

## Help

| Problem | What to do |
|---|---|
| No sound in the headset | Select it as output device (Installation, 2.4) and check the line in `boot_plugins.txt` |
| The lighting does not change | Press X in the app, and check that the plugin is installed: the app alone has no effect |
| The headset shows its own effect for some seconds after it was plugged in or the PS3 was started | Normal: it starts its own effect first; the saved one is sent again several times |
| Breathing shows the first color more than once at the start | The headset does that on its own |
| No headset sound in PS2 games | Install the PS2 patch (Installation, 4) |

The plugin writes what it did to `/dev_hdd0/tmp/headset_output.log`: please add
it when you [report a problem](https://github.com/MrPrinceYL/PS3-Headset-Output/issues).

### The PS3 no longer starts

1. Format a USB stick as FAT32 and put an empty text file named
   `boot_plugins.txt` on it.
2. Plug it into the USB port closest to the right edge of the PS3 and switch
   the PS3 on: it starts without plugins.
3. Connect over FTP and remove the line from `dev_hdd0/boot_plugins.txt`.

---

## How it works

<details>
<summary>Technical details</summary>

### Sound and volume

The PS3's audio service (`sys_audio.sprx`, inside the XMB process) can mix
the main output into every USB or Bluetooth audio device, besides the TV. It
takes that mode from setting `0x1000` of the audio configuration service
`0x8000000000001020`. The system registers that setting only for Sony
headsets (VID `12BA`, PID `0x30`-`0x3F`). The plugin registers it itself,
through the kernel's `sys_config` service, with the same record the system
builds. The XMB video player switches the mode off on its own; the plugin
switches it back on.

Some patched system files (`libaudio.sprx`) send the sound of every game and
app to the voice chat channel, where the headset's volume has no effect. The
plugin therefore registers setting `0x100` = 1: that channel joins the main
sound. Voice chat then follows the headset's volume too.

The audio service has no setting that silences the TV. The plugin
([`src/tv.c`](src/tv.c)) uses the XMB's own mute function for the HDMI, AV and
optical outputs while the headset is connected, and takes the mute back when
it is unplugged. The headset's sound does not go through these outputs.

The volume is the audio service's per-device level (setting `0x2000`). The
kernel attaches the headset's HID Consumer Control interface (the wheel) to
its media key manager; the plugin opens it with syscall 620 and reads the
volume keys. No code of the system is changed.

Details and addresses: the comment at the top of
[`src/headset.c`](src/headset.c).

### PS2 games

In PS2 games the emulator runs alone, without the XMB's audio service. The
patch registers two small USB drivers in the emulator ahead of its own HID
driver: one takes the headset's speaker (USB audio class 1, 48 kHz), the
other its HID interface (the wheel). The emulator's sound processor leaves
every finished block of game sound in its local memory; the driver copies
it into a ring buffer and streams it to the headset, following the sound
processor's clock. The TV is silenced with the switch the emulator has for
Sony's own headset: its sound processor then hands the audio outputs a block
of silence instead of the game's sound. The PS menu entry hooks the menu page of the emulator
and passes everything else on to what was there before. Code:
[`ps2_netemu/src/hsne.c`](ps2_netemu/src/hsne.c).

### Lighting

The app ([`app/`](app/)) turns the settings into the headset's
finished HID reports and stores both in `/dev_hdd0/tmp/headset_rgb.bin`
([`src/rgb_file.h`](src/rgb_file.h)). The plugin ([`src/rgb.c`](src/rgb.c))
sends them through the kernel's USB syscalls when the PS3 starts, when the
headset is plugged in and when the file changes; the emulator patch reads the
same file and sends them after it has started the headset's sound.

</details>

---

## Building

Sony Cell SDK (not included, proprietary) for the PRX, PSL1GHT's `make_sprx`
to sign it:

```
$env:CELL_SDK = 'C:\path\to\cell'
powershell -ExecutionPolicy Bypass -File build.ps1 -MakeSprx wsl
```

Output: `obj/headset_output.sprx`.

PS2 part: PSL1GHT `ppu-gcc`, `make` in `ps2_netemu/src/` builds
`ps2_netemu/hsne.bin` (the build refuses code that uses the TOC);
`ps2_netemu/hs_netemu_patch.py` patches it into a decrypted emulator.

App: PSL1GHT, `make pkg` in `app/` builds `app/HeadsetRGB.pkg`.

---

## Credits

- [OpenRGB](https://github.com/CalcProgrammer1/OpenRGB) by Adam Honse
  (CalcProgrammer1) and contributors (GPL-2.0-or-later): the headsets'
  lighting protocols, by Adam Honse, Greg Sandstrom (superstrom), Edbgon,
  TheRogueZeta, Flora Aubry, E Karlsson (pilophae), Morgan Guimard and
  Tomasz Gorczyca (eldiablo123).
- [PSL1GHT](https://github.com/ps3dev/PSL1GHT): the app's SDK.
- [bucanero](https://github.com/bucanero): Apollo Save Tool, a model for the app's
  controls.
- ["Underwater Ambient Pad"](https://opengameart.org/content/underwater-ambient-pad) by isaiah658
  (CC0): the app's background music.
- [minimp3](https://github.com/lieff/minimp3) by lieff (CC0): the app's MP3 decoder.
- [mr-prince.com](https://mr-prince.com): the app's design, logo and
  background.
- [W95FA](https://fontsarena.com) by Alina Sava, FontsArena (SIL Open Font License): the app's font.
- [aldostools](https://github.com/aldostools): webMAN MOD; Cobra and PS3 homebrew documentation.
- [prynce vv](https://projectvv.de/): 🌏 + ↑ + ↓.

## License

GPL-2.0, see [LICENSE](LICENSE).
