# CLAUDE.md

PS3-Headset-Output: a VSH plugin for PS3 CFW that sends all system audio
(XMB, games, videos, apps) to a USB headset, silences the TV while it is
connected and reads the headset's volume wheel. No addresses of one firmware
in the plugin: it is meant for other CFW versions too (tested: 4.84 only). Independent of PS3-Dualsense (`E:\PS3-Dualsense`, controllers only):
no shared code, no shared files on the console. The headset's lighting is set
in the HeadsetRGB app (`app/`, headset part of OpenRGB). Optional PS2
emulator patch in `ps2_netemu/`. A third project, PS3-PS2NetEMU-MCSlots
(`E:\PS3-PS2NetEMU-MCSlots`, "Assign Slots"), patches the same emulator.

## Read first

**`PITFALLS.md` before every change.** Rules, regression checklist, the map
of what each project uses in the XMB and in the emulator, past findings.

## Working style

- Reply to the user in German, short. Code, commits and docs in English.
- No guessing and no trial and error: analyse, measure, prove, then change.
  The user wants results, not long or unnecessary tests.
- Before a change: proven cause, a list of everything it affects, a full
  revert if the test fails.
- Test every change on the console before pushing. Push only to `origin`
  (`MrPrinceYL/PS3-Headset-Output`). No release until the user says so.
- Never commit the Sony SDK, `re/`, decrypted or patched Sony binaries
  (`sys_audio`, `ps2_netemu`, VSH dumps), scetool keys or `*.7z`.
- Do not run the SDK's executables yourself: the user runs the build
  (below). Signing with PSL1GHT's `make_sprx` and deploying is fine.
- Test or debug code never goes into a commit.

## Console

- CECH-2004B, 4.84 Rebug REX (CEX kernel), Cobra 8.1, webMAN MOD 1.47.35.
- LAN `192.168.178.121`. FTP and webMAN HTTP:
  `/getmem.ps3mapi?proc=16777984&addr=<hex>&len=<n>` (VSH pid 16777984),
  `/setmem.ps3mapi?proc=16777984&addr=<hex>&val=<hex>`, `/peek.lv2?<addr>`.
- Plugin: `/dev_hdd0/plugins/headset_output.sprx`, listed in
  `/dev_hdd0/boot_plugins.txt` before mcslots and ds45pad (keep ds45pad
  last; edit only our line, never rewrite the file; back it up first).
- Log: `/dev_hdd0/tmp/headset_output.log` (`all_audio=0`, `volume`,
  `keys=<VID:PID>`, `tv_off=0` on a good boot with the headset plugged in).
- Test headset: Razer Kraken V3 HyperSense, USB `1532:0533`. It must be the
  output device in Settings > Accessory Settings > Audio Device Settings.
- Deploy: back up the file on the console, upload over FTP, read it back,
  compare byte for byte. FTP and webMAN are flaky: retries and a timeout per
  command.
- Recovery: FAT32 USB stick with an empty `boot_plugins.txt`, boot, fix over FTP.

## Build and deploy

```
# user runs (from the Claude prompt with "!"):
CELL_SDK='E:\PS3-Dualsense\sdk\cell\cell' powershell -NoProfile -ExecutionPolicy Bypass -File 'E:\PS3-Headset-Output\build.ps1'
# sign (WSL, PSL1GHT):
wsl.exe -d Ubuntu -u root -- bash -lc "cd /mnt/e/PS3-Headset-Output/obj && /usr/local/ps3dev/bin/make_sprx headset_output.prx headset_output.sprx --pad"
```

```
# app (WSL): app/HeadsetRGB.pkg; install it as a PKG, never replace only EBOOT.BIN
wsl.exe -d Ubuntu -u root -- bash -lc 'export PS3DEV=/usr/local/ps3dev PSL1GHT=/usr/local/ps3dev; cd /mnt/e/PS3-Headset-Output/app && make pkg'
```

## Lighting (app/, src/rgb.c, hsne.c)

- `src/rgb_file.h`: 8 records of 512 bytes by VID/PID in
  `/dev_hdd0/tmp/headset_rgb.bin`: the app's settings and the finished HID
  reports. Only the app knows protocols (`app/source/headsets.c`); a new
  headset needs a table entry and a builder there, nothing else.
- App: X applies and saves, nothing is written before; Square: 5 presets per
  headset in the app's own `/dev_hdd0/tmp/headset_rgb_presets.bin` (loading one
  writes the settings file, so the plugin and the emulator need no change).
  Canvas 1280x720, 960x720 on a 4:3 screen: check every screen in both.
- App's look and sounds (design of mr-prince.com): sources in `app/art/`;
  `app/tools/make_*.py` make `source/font.dat`, `art.dat`, `sounds.dat` and
  `ICON0.PNG` from them. The music thread also mixes the key sounds.
- Konami code (up up down down left right left right X Circle): the two modes of
  mr-prince.com (`egg_*` in the app). Their pictures and music are not free:
  `app/egg/` (gitignored, made by `tools/make_egg.py`) goes only into
  `make pkg EGG=1` for the user's own console, never into a commit or release.
  Without the files the modes have their colours and text only.
- Plugin: USB syscalls, event numbers and their traps at the top of
  `src/rgb.c`.
- Emulator: file read once, in the first headset's probe; reports sent on
  the control pipe after the stream has started (`hs_rgb_*`).

## How it works (4.84 CEX; full notes at the top of src/headset.c)

- `sys_audio.sprx` (VSH process, text `0x770000`, TOC `0x82B660`): state
  `*(0x826684)` = `0x826F80`. Fields: `+0x33C+idx` level L (0..100, 50 =
  unity, main mix gain 0.8 L - 40 dB), `+0x344+devnum` device number ->
  index (`FE` = unmapped), `+0x36C` device mode (0 off).
  The plugin finds the state without these addresses (`aud_find`: the
  listener's unique code, its OPD's TOC, the TOC slot) and refuses another
  layout. `+0x344` has 32 entries; one < 4 = a headset is plugged in
  (`headset_connected`).
- Config listener `FUN_777194`: setting `0x1000` = mode, `0x2000` = level
  (record `+0x18` value, `+0x19` device number). An unmapped device number
  writes `state[0x33A]`: only send mapped ones, never unregister a level
  record of an unmapped device number. `0x100` = 1 (state `+6`): ports with
  the attribute OUT_SECONDARY join the main mix instead of the chat ring
  (needed with a patched libaudio, PITFALLS).
- Syscalls: 516 `sys_config_open(queue, &cfg)`, 521 `register_service(cfg,
  0x8000000000001020, id, 1, record, 0x40, &handle)`, 522 `unregister`.
  The newest registration wins; VSH does unregister, then register.
- VSH registers mode only for VID `12BA` PID `0x30..0x3F` (whitelist
  `FUN_46A264`, direct code, no OPD: not patchable without a text patch,
  which is not allowed). VSH's audio device object `*(0x749558)`:
  `+0x21A0` device number, `+0x21A8` its mode handle. The XMB video player
  makes VSH register mode 0; the plugin re-registers when `+0x36C` reads 0.
- Volume keys: LV2 media key manager (`mediacontrolkey_manager`), handle
  table `*(TOC 0x34BE60)` = `0x407648`, 8 x `{u64 key, u64 dev, u64}`, dev
  vtable `0x3574F8`, VID/PID at dev `+0xC/+0xE`. Syscall 620 (`FUN_E1158`):
  cmd 0 info, 1 open (key -> handle, starts the HID reads), 2 close, 3 read
  (`{handle, max}` -> count, u16 usages; released keys are reported once).
  Only the opening process can read. Nothing else on the system uses 620.
  Key = `00FF | u16 counter | u32 HID device number` (a running number, not
  the USB id). LV2 announces each device as service `0x13` of sys_config with
  the key as the id: the plugin listens (syscall 519, type 1 = every change;
  events on the queue, `data2` = event id for syscall 518).
- TV mute (`src/tv.c`): VSH export, library `sdk`, NID `0x5C306D39` (4.84:
  `0x5E14AC`), `(list, count)`, 5 bytes per output: `[0]` port (0x00 HDMI, 0x10
  AV multi, 0x20/0x21 optical), `[4]` 1 = muted. Sent again every 0.5 s.

## PS2 emulator part (ps2_netemu/)

- `src/hsne.c` + `hsnestart.S` + `hsne.ld` -> `hsne.bin`, linked at
  `0x2F0000` (top of the zero tail `0x2900AC..0x2FF940` of the emulator's
  text segment; PS3-Dualsense's menu code sits at its bottom from
  `0x290100`). Build in WSL: `export PS3DEV=/usr/local/ps3dev; make` in
  `ps2_netemu/src` (the check refuses TOC/.rodata/.data use: r2 is the
  emulator's TOC). Text is read only at run time.
- Hooks, all chained (`hs_netemu_patch.py` saves the previous targets in
  the blob, `--remove` puts them back byte for byte): `0x5ED58` bl
  FUN_85684 (HidUsb registers its driver; ours first), main menu vtable
  `0x949A78` +0x10/+0x30/+0x38, item text bl at `0x270CE4`. Our menu ids
  `0x60..0x6B`.
- State: one heap block (`struct hs`, first headset probe, usbd thread),
  its address at `0x31753F8` (.bss, zeroed at start; Cobra's payload_vars
  at `0x3174478` reach about +0x828, PS3-Dualsense's nex state is
  `0x3175400..0x3175478`).
- TV mute: `FUN_126008(1)` (OPD `0x723920`) sets SPU2 LS `0x35150`: the SPE
  gives the audio hardware a cleared 4 KiB buffer (EA `0x800004000`)
  instead of the game's sound. Made for Sony's headset (driver `FUN_CB984`,
  its wish: u8 `0x2456A74`). Set with every USB transfer, put back on
  detach. Every emulator function used is checked by the installer (`USED` in
  `hs_netemu_patch.py`: keep it equal to the `NE_OPD_*` list).
- Installer `make_hs_netemu.py`: patches the live emulator as it is
  (original, or with the PS3-Dualsense and/or MC Slots patches), refuses an
  old PS3-Dualsense build with its own headset driver (patch H, `0x5ED58`
  taken) or with its own "Assign Slots" (v3.1.8). Backup of the previous file:
  `/dev_hdd0/plugins/ps2_netemu_before_headset.self`.
- The three PS2 emulator patches (PS3-Dualsense, PS3-PS2NetEMU-MCSlots,
  PS3-Headset-Output) share `ps2_netemu/netemu_chain.py`, byte-identical in
  all three repos: install, update and remove in any order. Change it only
  in all three together and keep every project working with the others'
  released versions (version table and rules: PITFALLS, "Shared PS2 emulator
  chain", the same section in all three; update it in all three).
- Wheel: report id `0x52` (Kraken V3 format) only; other headsets use the
  menu entry.
- Never commit decrypted or patched emulator files. Offline tests: the
  decrypted original `E:\PS3-Dualsense\re\netemu\ps2_netemu.elf`, SELF
  `re\netemu\backup\ps2_netemu_ORIGINAL.self`; scetool with keys
  `E:/PS3-Dualsense/ps2_netemu/scetool/scetool.exe`.
