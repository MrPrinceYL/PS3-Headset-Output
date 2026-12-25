# PITFALLS

Read completely before every change or console action. Every rule here comes
from this project's history (it was built inside PS3-Dualsense until
2026-12-24) or from the projects it shares the console with. Add every new
pitfall.

## 1. Rules

- No guessing, no trial and error: analyse, measure, prove, then change.
  Before a change: proven cause, a list of everything it affects, the
  checklist (section 2), a full revert if the test fails.
- Test on the console before pushing. No release until the user says so.
- Never patch read-only text of the system (VSH, sys_audio) at run time. The
  plugin only uses services (sys_config, syscall 620, notifications).
- Music: only free tracks in the repository and the package (now "Underwater
  Ambient Pad", CC0), never the user's own WAV or game music: copyright.
- Never commit Sony binaries (decrypted or patched `ps2_netemu`, `sys_audio`,
  VSH dumps), scetool keys, the Sony SDK, `re/`, `*.7z`.
- PS2 part: emulator text is read only at run time; `r2` is the emulator's
  TOC: no `.rodata/.data/.toc` of our own (Makefile check).
- FTP/webMAN are flaky: retries, a timeout per command, back up before
  replacing, read back and compare byte for byte.

## 2. Regression checklist (console)

1. Boot: `/dev_hdd0/tmp/headset_output.log` shows `all_audio`, `volume`,
   `keys=<VID:PID>`.
2. XMB sounds, a PS3 game, YouTube, a video in the XMB video section: all in
   the headset (the headset is the output device in Audio Device Settings).
3. Wheel: one level per notch, one notification "Headset Volume: N" about
   0.7 s after the last notch; level 0 is silent; boot level 5.
4. PS2 game: sound in the headset only, wheel works, PS menu "Headset
   Volume" (Off, 1..10) above "Assign Slots".
   Unplug and plug in (XMB, PS3 game, video, PS2 game): TV sound back after
   unplugging; after plugging in the TV is silent, the wheel works, the
   colour is back. Log: `tv_off=0`, `tv_on=0`.
5. With PS3-Dualsense: DualSense in XMB and PS2 game unchanged.
6. HeadsetRGB app: names the headset, X applies and saves (on the headset
   within a second), without X nothing changes; Circle: credits and back, the app
   is closed through the XMB (PS button); Square: five
   presets, saved, loaded, deleted (Triangle twice), still there after a restart;
   webMAN still answers after 5 minutes in the app;
   Triangle: music fades out and in; still there after a restart, after unplugging and plugging in
   (XMB), in a PS3 game and in a PS2 game. Log: `rgb=<VID:PID>`, no
   `rgb_usb`, `rgb_pipe`, `rgb_result`, `rgb_timeout`.
7. Install and `--remove` of the PS2 patch offline give back the previous
   ELF byte for byte (original, DualSense-patched, with MC Slots below).

## 3. Shared state

### XMB (VSH process, 4.84 CEX)

| What | Who |
|---|---|
| sys_config service `0x8000000000001020`, id `0x1000` (device mode), `0x2000` (level, flags = device number) | VSH registers them for Sony headsets only; this plugin registers its own (newest wins) |
| `sys_audio` state (4.84: `0x826F80`): `+0x33C` levels, `+0x344` devnum -> index (`FE` unmapped), `+0x36C` mode | read only by the plugin |
| VSH's audio output mute (`sdk` `0x5C306D39`) | `src/tv.c`, while a headset is connected |
| LV2 media keys, syscall 620 | the plugin opens the headset's Consumer Control handles (process bound) |
| LV2 USB syscalls 530..549 | `src/rgb.c`: a client of its own; the default control pipe is shared with the kernel's HID driver (counted) |
| `/dev_hdd0/tmp/headset_rgb.bin` | written by the HeadsetRGB app only; read by the plugin and by `hsne.c` |
| `/dev_hdd0/tmp/headset_rgb_music.wav`, `headset_rgb_music.bin` | the user's own music for the app (instead of the package's `USRDIR/music.wav`); `u32` 1 = turned off |
| `/dev_hdd0/tmp/headset_rgb_presets.bin` | the HeadsetRGB app's own (40 records, `pad` = preset number) |
| `boot_plugins.txt` | webftp_server, rtwifi, headset_output, mcslots, ds45pad (ds45pad last) |

### PS2 emulator (4.84 CEX ps2_netemu)

| What | Who |
|---|---|
| Text `0x4820..0x7E00` | PS3-Dualsense |
| Zero tail `0x2900AC..0x2FF940` | `0x2D0000..0x2E0000` PS3-Dualsense (nex, from v3.2.0), `0x2E0000..0x2F0000` PS3-PS2NetEMU-MCSlots, `0x2F0000..0x2FF940` this project |
| Pad type struct (TOC `-0x5B80` → copy at `0x4820`) and its five fixed-offset reads `0xBC7C8`, `0xBCDF8`, `0xBCFB4`, `0xBD400` (LED +0xB4 → +0xE4), `0xBD0E4` (port order +0xD0 → +0x100) | PS3-Dualsense |
| `0x31753F0` / `0x31753F8` / `0x3175400..0x3175478` | MCSlots / this project (`struct hs`) / PS3-Dualsense nex |
| `0x5ED58` bl FUN_85684 | this project only |
| Menu vtable `0x949A78` +0x10/+0x30/+0x38, text call `0x270CE4` | chained by MCSlots and this project (`netemu_chain.py`, section below) |
| Menu ids | `0x40..0x5F` MCSlots, `0x60..0x6B` this project |
| SPU2 LS `0x35150` (TV mute, FUN_126008) | the emulator's driver for Sony's headset (12BA:003x) and this project |

## Shared PS2 emulator chain (netemu_chain.py)

Three projects patch the same PS2 emulator: PS3-Dualsense (controllers),
PS3-PS2NetEMU-MCSlots ("Assign Slots"), PS3-Headset-Output (headset). Since
PS3-Dualsense v3.1.10, MC Slots v1.1.0 and Headset v1.1.0 they can be
installed, updated and removed in any order. This section is the same in
all three projects' PITFALLS.md: change it in all three together.

- Firmwares: Sony's emulator is the same from 4.84 to 4.93 CEX. Rebug 4.84 REX
  ships it with a text segment longer by 0x70000 (the zero tail). Every other
  Cobra firmware keeps Sony's size: `Elf()` extends it the same way
  (`extend_text`), so the links and the released versions see one layout. The
  signature takes key, version and flags from the emulator on the PS3
  (scetool `--template`; keys up to 4.93). Cobra's own code differs: in
  Evilnat 4.93 it ends at `0x4807` and it also changes `0x1EEEF0..0x1EF178`
  and `0x26E300`. An emulator without Cobra is refused (.bss too small).
- `ps2_netemu/netemu_chain.py` is byte-identical in all three repos
  (`CHAIN_VERSION`). Change it only in all three at once and release all
  three. Each project is also updated on its own, so a new version must keep
  working with the others' released versions: never change header layout 1
  (magic, +0x08 text thunk, +0x10 text "b", +0x18 driver thunk, +0x20 own
  OPDs, +0x38 next OPDs), the link spaces, the hooked sites or the id ranges.
  A real change needs a new layout number that older code refuses cleanly
  (it then says "a patch this does not know").
- Owners. Zero tail of the text segment `0x2900AC..0x2FF940` (nothing refers
  to it; PS3-Dualsense uses `0x2D0000..0x2E0000` since v3.2.0):

  | Project | Space | .bss pointer | Menu ids | Other hooks |
  |---|---|---|---|---|
  | PS3-PS2NetEMU-MCSlots | `0x2E0000..0x2F0000` | `0x31753F0` | `0x40..0x5F` | none |
  | PS3-Headset-Output | `0x2F0000..0x2FF940` | `0x31753F8` | `0x60..0x6B` | `0x5ED58` (driver) |
  | PS3-Dualsense | `0x2D0000..0x2E0000` (nex, from v3.2.0; not a link) | `0x3175400..0x3175478` (nex) | none | its own sites, never the ones above |

  A new link takes a free 64 KiB in `0x2A0000..0x2D0000`, a free .bss word,
  a free id range from `0x40` up, its own magic `XXNE` and an entry in
  `NAMES`. Shared hooks: menu vtable `0x949A78` +0x10/+0x30/+0x38 and the
  item text call `0x270CE4`.
- Chain: the hooks point to the top link, each link's +0x38 OPDs and its
  text "b" to the next one, the last to the emulator. A new or updated link
  goes on top. Removing or updating a link in the middle rewrites the link
  above it (its +0x38 OPDs and text "b"): allowed, because the installers
  change the file before it is signed. Nothing is written at run time.
- Menu order does not depend on the chain: each link inserts its entry
  directly before "Controller Settings" (`ID_CTRL_SETTINGS` 6), after any
  patch entry (id from `0x40`) with a higher id. So: "Headset Volume",
  "Assign Slots", "Controller Settings". The v1.0.0 links insert right
  before "Controller Settings" (order = chain order, top first).
- PS3-Dualsense's installer builds from its backup of the original emulator
  and then takes the links over from the emulator on the PS3
  (`transplant`: their spaces and the hook words, after checking the whole
  chain); its `--restore` takes out only its own patch. A chain it cannot
  check (PS3-Dualsense v3.1.8's own "Assign Slots", OPDs at `0x290Cxx`) is
  dropped with a note. The other installers refuse that emulator.
- Versions on a PS3 that do not match:

  | Installed | Behaviour |
  |---|---|
  | PS3-Dualsense v3.1.9 | its installer builds from the original and drops MC Slots and Headset: install them again afterwards, or update it |
  | PS3-Dualsense v3.1.8 or older | has its own "Assign Slots" (patch M): the MC Slots and Headset installers refuse until it is updated |
  | MC Slots or Headset v1.0.0 | same header: the new installers keep, update and remove them at any position. Their own old installers only work while they are on top (installed last), and the menu order is the chain order until both are v1.1.0 |

- Offline test before every release that touches this (decrypted original
  `E:\PS3-Dualsense\re\netemu\ps2_netemu.elf` and Evilnat 4.93's in
  `E:\PS3-fw\evil`, never committed): all 6
  install orders, removal of each link at every position back to
  byte-identical, update in the middle equal to a fresh install on top,
  PS3-Dualsense reinstall and `--restore` keeping the links, v1.0.0 blobs in
  the chain, the old v3.1.8 patch refused; then one signed run of the three
  installers in a new order (`--in/--out`, PS3-Dualsense `--live`).

## 4. Past findings

- USB syscall 545 (transfer status) **panics the kernel** for a transfer id
  it does not know: only call it for the id a type 3 event has just named.
- Syscall 540 (USB event) has no timeout and a transfer to an unplugged
  headset never completes: lighting has its own thread, the main loop wakes
  it with syscall 549. Never do USB transfers in the 10 ms volume loop.
- The setup packet of syscall 543 takes its 16-bit fields in host order.
- The Kraken V3 HyperSense has no OUT endpoint: its reports are SET_REPORT on
  endpoint 0, 13 bytes with the id (HID descriptor), not OpenRGB's 15.
- A colour counts as sent only when every transfer succeeded: `rgb.c` sends
  again after a failure, on every write of the file (same content too) and
  when the headset was away, and never breaks off a transfer
  under way.
- The Kraken V3 accepts a colour right after it was plugged in or reset (no
  error) and then starts its own effect over it (log: `rgb=` sent, own effect
  shown). Plugin and `hsne.c` send again about 1, 2, 4 and 8 s later.
- The Kraken V3's breathing with two colours shows the first one two or three
  times at the start. Not ours: the plugin sends once per change (log), the
  bytes are OpenRGB's, and it is the same with the brightness report before
  the mode or left out (tried on the headset).
- The file's mtime has whole seconds: `rgb.c` reads it a few more times after
  a change.
- ppu_rules copies `PKGFILES` into `app/build/pkg` and never deletes there: files
  taken out stayed in the next package. `make pkg` empties it first.
- An app must flip every frame, also without a change: with one flip only,
  the screen stayed black and no controller input came (looked like a hang).
- The system draws notifications and the PS menu into the app's own display
  buffers: the app copies the background and its finished page (buffers of
  their own) into the next buffer before every flip, or they stay in the
  picture.
- A tube TV hid about 9 % at the left: 12 % margin at the sides for 480/576
  lines (`s_margin`), 10 % above and below on every screen. Nothing may be
  drawn outside.
- The app's reports are ported from OpenRGB: after a change in
  `app/source/headsets.c` compare them with OpenRGB's own controller code
  (compiled with a stand-in `hid_write`), byte for byte.
- An unmapped device number in a `0x2000` level record makes the
  sys_audio listener write `state[0x33A]`: only send mapped device numbers,
  never unregister a level record of an unmapped one.
- The XMB video player makes VSH register mode 0 and leave it: the plugin
  re-registers mode 1 when `+0x36C` reads 0 (checked every poll, 50-poll
  retry guard). Cheap: one read per 10 ms.
- App or game sound still in the headset at level 0, XMB silent: a patched
  `/dev_flash/sys/external/libaudio.sprx` ("audio_patch" of toolbox apps,
  15131 bytes; original 4.84: 15387). Its cellAudioPortOpen writes attr = 1
  (OUT_SECONDARY) into every port, so the sound takes the voice chat ring,
  which neither the level nor the mode reaches (port table `0x827028`: dev 4).
  Games do the same (Minecraft: L 0x14 left the signal at full). The plugin
  registers setting `0x100` = 1: secondary ports join the main mix.
- No sys_audio mode silences the TV (modes 0..3 checked in its code). The TV
  is muted with VSH's own export (library `sdk`, NID `0x5C306D39`, list of
  output ports), sent again every 0.5 s while connected: VSH may take its
  mute back when it sets the output up again. The call waits for the reply
  (up to 3 s): it has its own thread (`src/tv.c`).
- PS2 emulator, TV mute: do **not** use its AV mute commands (`0x1163A0`,
  `0x116E98`): one AV command at a time, a second one panics the emulator
  (`0x111A7C`), and the video code sends its own. Use the switch of Sony's
  headset driver (`FUN_126008`, one store). It is cleared by a reset of the
  game: `hsne.c` sets it with every USB transfer.
- `ps2_netemu.elf`: text file offset = address + `0x10000`. Addresses taken
  from file offsets are `0x10000` too high.
- LV2 media keys are `00FF | u16 counter | u32 number`, new after every
  replug. The number is a running one of LV2's HID layer (`0xCDD1C`), not the
  USB device id (seen: USB 4, key 7): keys worked out from USB ids never
  open, the wheel is dead. `headset.c` gets them from sys_config service
  `0x13` (listener), also the ones that come and go later.
- The app opens the USB service (530) once, not every second: open and close
  take usbd's locks, which PS3-Wifi's dongle uses all the time.
- Level 0 must be silent: the audio level alone keeps a floor; level 0 sets
  the device mode off.
- Per-notch notifications were rejected by the user: one notification after
  the wheel rests (70 polls).
- Volume control in the PS (impose) menu of the XMB was rejected as too risky
  (basic_plugins.sprx, 5 fixed item slots). Touchpad control rejected: the
  project must work with any controller.
- `vshtask_notify` has no duration parameter (display time is the XMB's);
  a shorter notification is an open point.
- PS2 wheel: only report id `0x52` (Kraken V3 format). Other headsets use the
  menu entry.
- The old PS3-Dualsense patch H (headset inside nex.c, commit 0a1cd6e, branch
  deleted) hooked `0x5ED58` itself: the installer refuses that emulator.
- Up to v1.0.0 the chain order was fixed (the patch installed last on top,
  only that one removable; PS3-Dualsense's installer wiped the others). Since
  v1.1.0: any order, see "Shared PS2 emulator chain".
