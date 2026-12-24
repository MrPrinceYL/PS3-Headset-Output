# PS3 Headset Output: every sound of the PS3 in a USB headset

[![License: GPL v2](https://img.shields.io/badge/License-GPL_v2-blue.svg)](https://www.gnu.org/licenses/old-licenses/gpl-2.0.en.html)
[![Platform](https://img.shields.io/badge/Platform-PS3_CFW_(Cobra)-orange.svg)]()
[![Firmware](https://img.shields.io/badge/Firmware-4.84_CEX-informational.svg)]()
[![Status](https://img.shields.io/badge/Status-Working_on_hardware-brightgreen.svg)]()
[![Release](https://img.shields.io/github/v/release/MrPrinceYL/PS3-Headset-Output)](https://github.com/MrPrinceYL/PS3-Headset-Output/releases/latest)

A PS3 plugin that sends **all audio** to a USB headset: the XMB, PS3 games,
videos, YouTube and every other app. The headset's own **volume wheel**
controls the volume. Works with any controller.

Without it, the PS3 gives a third-party headset chat audio only: the system
turns on "all audio to the headset" just for Sony's own headsets.

> [!CAUTION]
> Written for and tested on **one** setup: CECH-2004B, **4.84 Rebug REX (CEX),
> Cobra 8.1**, webMAN MOD, Razer Kraken V3 HyperSense (USB). On other firmware
> the audio output works, but the volume control switches itself off (its
> addresses are checked before use). Use at your own risk and keep a recovery
> USB stick ready (below).

---

## What works

| Feature | Status |
|---|---|
| All system audio in the headset: XMB, PS3 games, XMB video player, YouTube, apps | Yes |
| Volume levels 0 to 10 (3 dB a step), level 5 at boot | Yes |
| Level 0 | Silent |
| Volume wheel / buttons on the headset | Yes, one level per notch |
| Feedback | One notification ("Headset Volume: 7") when you stop turning |
| Mute button on the headset (standard Consumer Control mute) | Toggles level 0 (not tested: the test headset has none) |
| Media keys of a USB keyboard | Change the volume too |
| Controller needed | No |
| Changes to `dev_flash` | None (the optional PS2 patch changes the emulator, reversibly) |
| PS2 games (`ps2_netemu`): game sound in the headset | Yes, after a one-click patch of the emulator (step 6): volume wheel (Kraken format) and "Headset Volume" in the PS menu |
| Together with PS3-Dualsense and PS3-PS2NetEMU-MCSlots (PS2 emulator) | Yes, in any order of installation; each one can be updated or removed on its own |

Supported headsets: any USB headset the PS3 accepts as an audio device. The
volume wheel works when the headset reports it as a standard HID Consumer
Control device (Volume Increment / Decrement), as most headsets do. Bluetooth
headsets get the audio, but their buttons are not read.

---

## Installation

You need:

- A PS3 with **4.84 Rebug REX** (CEX), **Cobra** and **webMAN MOD**
  installed. webMAN MOD runs an FTP server, which is used to copy the files.
- A PC in the same network as the PS3.
- The download: `headset_output_v<version>.zip` from the
  [Releases](https://github.com/MrPrinceYL/PS3-Headset-Output/releases) page,
  unpacked.
- A USB headset.

### Step 1: find the PS3's IP address

On the PS3: **Settings > Network Settings > Settings and Connection Status
List**. Note the **IP Address**, for example `192.168.178.121`.

### Step 2: connect to the PS3 from the PC

Leave the PS3 on, in the XMB. On the PC, open File Explorer, click into the
address bar, type `ftp://` followed by the IP address (for example
`ftp://192.168.178.121`) and press Enter. (Any FTP program such as FileZilla
works too; no user name or password.)

### Step 3: copy the plugin

Copy `ps3_ready/plugins/headset_output.sprx` from the download into
`dev_hdd0/plugins/` on the PS3. If there is no `plugins` folder, create it.

### Step 4: load the plugin at boot

The PS3 loads the plugins listed in `/dev_hdd0/boot_plugins.txt`.

1. Copy `dev_hdd0/boot_plugins.txt` from the PS3 to your desktop. Keep a
   second copy as a backup.
2. Open it with Notepad and add this line (other plugins stay in the file):
   ```text
   /dev_hdd0/plugins/headset_output.sprx
   ```
3. Save it and copy it back to `dev_hdd0`, replacing the old one.

If the PS3 has no `boot_plugins.txt` at all, create one with just that line.

### Step 5: restart and set the output device

1. Plug the headset in and restart the PS3.
2. Once: **Settings > Accessory Settings > Audio Device Settings**, select the
   headset as **output device**.
3. Turn the wheel: after a moment the level is shown.

### Step 6 (optional): PS2 games

PS2 games run in the PS3's built-in PS2 emulator, where the plugin is not
active. A small installer adds the headset to the emulator on your PS3: the
game's sound plays in the headset as well as on the TV, the wheel changes
the level, and the PS menu of the game gets **Headset Volume** (Off, 1..10).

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
This needs PS3-Dualsense v3.1.10 or newer (v3.2.0 recommended),
PS3-PS2NetEMU-MCSlots v1.1.0 and PS3-Headset-Output v1.1.0 or newer. With
older versions:

| Installed | What to do |
|---|---|
| PS3-Dualsense v3.1.10 | works together with the others; update to v3.2.0, which fixes the player number of a controller connected during a PS2 game |
| PS3-Dualsense v3.1.9 | its installer removes the other two patches: update it, or run their installers again after it |
| PS3-Dualsense v3.1.8 or older | contains its own "Assign Slots": the other installers refuse, update PS3-Dualsense first |
| PS3-PS2NetEMU-MCSlots or PS3-Headset-Output v1.0.0 | keeps working; just update it |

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

Replace `dev_hdd0/plugins/headset_output.sprx` and restart the PS3; for PS2
games run `install_hs_netemu.bat` again.

### If the PS3 no longer starts (recovery)

1. Format a USB stick as FAT32 and put an empty text file named
   `boot_plugins.txt` on it.
2. Plug it into the USB port closest to the right edge of the PS3 and switch
   the PS3 on: it starts without plugins.
3. Connect over FTP (step 2) and remove the line from `boot_plugins.txt`.

The plugin writes what it did to `/dev_hdd0/tmp/headset_output.log`.

---

## How it works

The PS3's audio service (`sys_audio.sprx`, inside the XMB process) can mix
the main output into every USB or Bluetooth audio device, besides the TV. It
takes that mode from setting `0x1000` of the audio configuration service
`0x8000000000001020`. The system registers that setting only for Sony
headsets (VID `12BA`, PID `0x30`-`0x3F`). The plugin registers it itself,
through the kernel's `sys_config` service, with the same record the system
builds. The XMB video player switches the mode off on its own; the plugin
switches it back on.

The volume is the audio service's per-device level (setting `0x2000`). The
kernel attaches the headset's HID Consumer Control interface (the wheel) to
its media key manager; the plugin opens it with syscall 620 and reads the
volume keys. No code of the system is changed.

Details and addresses: the comment at the top of
[`src/headset.c`](src/headset.c).

In PS2 games the emulator runs alone, without the XMB's audio service. The
patch registers two small USB drivers in the emulator ahead of its own HID
driver: one takes the headset's speaker (USB audio class 1, 48 kHz), the
other its HID interface (the wheel). The emulator's sound processor leaves
every finished block of game sound in its local memory; the driver copies
it into a ring buffer and streams it to the headset, following the sound
processor's clock. The PS menu entry hooks the menu page of the emulator
and passes everything else on to what was there before. Code:
[`ps2_netemu/src/hsne.c`](ps2_netemu/src/hsne.c).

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

---

## Credits

- [aldostools](https://github.com/aldostools): webMAN MOD; Cobra and PS3 homebrew documentation.

## License

GPL-2.0, see [LICENSE](LICENSE).
