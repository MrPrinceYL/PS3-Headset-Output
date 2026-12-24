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
| Zero tail `0x2900AC..0x2FF940` | `0x2D0000..0x2E0000` PS3-Dualsense (nex, from v3.2.0), `0x2E0000..0x2F0000` PS3-PS2NetEMU-MCSlots, `0x2F0000..0x2FF940` this project |
| Pad type struct (TOC `-0x5B80` → copy at `0x4800`) and its five fixed-offset reads `0xBC7C8`, `0xBCDF8`, `0xBCFB4`, `0xBD400` (LED +0xB4 → +0xE4), `0xBD0E4` (port order +0xD0 → +0x100) | PS3-Dualsense |
| `0x31753F0` / `0x31753F8` / `0x3175400..0x3175478` | MCSlots / this project (`struct hs`) / PS3-Dualsense nex |
| `0x5ED58` bl FUN_85684 | this project only |
| Menu vtable `0x949A78` +0x10/+0x30/+0x38, text call `0x270CE4` | chained by MCSlots and this project (`netemu_chain.py`, section below) |
| Menu ids | `0x40..0x5F` MCSlots, `0x60..0x6B` this project |

## Shared PS2 emulator chain (netemu_chain.py)

Three projects patch the same PS2 emulator: PS3-Dualsense (controllers),
PS3-PS2NetEMU-MCSlots ("Assign Slots"), PS3-Headset-Output (headset). Since
PS3-Dualsense v3.1.10, MC Slots v1.1.0 and Headset v1.1.0 they can be
installed, updated and removed in any order. This section is the same in
all three projects' PITFALLS.md: change it in all three together.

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
  `E:\PS3-Dualsense\re\netemu\ps2_netemu.elf`, never committed): all 6
  install orders, removal of each link at every position back to
  byte-identical, update in the middle equal to a fresh install on top,
  PS3-Dualsense reinstall and `--restore` keeping the links, v1.0.0 blobs in
  the chain, the old v3.1.8 patch refused; then one signed run of the three
  installers in a new order (`--in/--out`, PS3-Dualsense `--live`).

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
- Up to v1.0.0 the chain order was fixed (the patch installed last on top,
  only that one removable; PS3-Dualsense's installer wiped the others). Since
  v1.1.0: any order, see "Shared PS2 emulator chain".
