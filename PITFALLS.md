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
4. PS2 game: sound in the headset and on the TV, wheel works, PS menu
   "Headset Volume" (Off, 1..10) above "Assign Slots".
5. With PS3-Dualsense: DualSense in XMB and PS2 game unchanged.
6. Install and `--remove` of the PS2 patch offline give back the previous
   ELF byte for byte (original, DualSense-patched, with MC Slots below).

## 3. Shared state

### XMB (VSH process, 4.84 CEX)

| What | Who |
|---|---|
| sys_config service `0x8000000000001020`, id `0x1000` (device mode), `0x2000` (level, flags = device number) | VSH registers them for Sony headsets only; this plugin registers its own (newest wins) |
| `sys_audio` state `0x826F80`: `+0x33C` levels, `+0x344` devnum -> index (`FE` unmapped), `+0x36C` mode | read only by the plugin |
| LV2 media key table `*(TOC 0x34BE60)` = `0x407648`, syscall 620 | the plugin opens the headset's Consumer Control handles (process bound) |
| `boot_plugins.txt` | webftp_server, rtwifi, headset_output, mcslots, ds45pad (ds45pad last) |

### PS2 emulator (4.84 CEX ps2_netemu)

| What | Who |
|---|---|
| Text `0x4800..0x7E00` | PS3-Dualsense |
| Zero tail `0x2900AC..0x2FF940` | `0x2E0000..0x2F0000` PS3-PS2NetEMU-MCSlots, `0x2F0000..0x2FF940` this project |
| `0x31753F0` / `0x31753F8` / `0x3175400..0x3175478` | MCSlots / this project (`struct hs`) / PS3-Dualsense nex |
| `0x5ED58` bl FUN_85684 | this project only |
| Menu vtable `0x949A78` +0x10/+0x30/+0x38, text call `0x270CE4` | chained by MCSlots and this project |
| Menu ids | `0x40..0x5F` MCSlots, `0x60..0x6B` this project |

## 4. Past findings

- An unmapped device number in a `0x2000` level record makes the
  sys_audio listener write `state[0x33A]`: only send mapped device numbers,
  never unregister a level record of an unmapped one.
- The XMB video player makes VSH register mode 0 and leave it: the plugin
  re-registers mode 1 when `+0x36C` reads 0 (checked every poll, 50-poll
  retry guard). Cheap: one read per 10 ms.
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
- Chain order: the patch installed last is on top; removing one that is not
  on top is refused. PS3-Dualsense's installer starts from the original
  emulator and wipes the others: order DualSense, MC Slots, Headset.
