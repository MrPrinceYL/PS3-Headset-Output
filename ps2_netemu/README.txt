PS3 Headset Output in PS2 games - installer for the PS2 emulator (ps2_netemu)
=============================================================================

PS2 games run in the PS3's own PS2 emulator, where the headset_output plugin
does not run. This installer patches the emulator on your PS3 so a USB
headset also plays the game's sound (the TV keeps its sound):

- the headset's volume wheel changes the level, one step per notch
- the PS menu of the game gets "Headset Volume" (Off, 1..10, 5 at start)
  while a headset is connected

Supported: USB headsets with a standard USB audio speaker (UAC1, 48 kHz,
16 bit, as nearly all USB headsets). The wheel is read in the report format
of the tested Razer Kraken V3 HyperSense; on other headsets use the PS menu
entry.

The installer takes the emulator from your PS3, patches it, signs it again,
checks the result, keeps the previous file on the PS3
(/dev_hdd0/plugins/ps2_netemu_before_headset.self) and puts the new one
back. Nothing else on the PS3 is changed. Supported: 4.84 Rebug REX (CEX)
with Cobra. On any other firmware it stops without changing anything.


REQUIREMENTS
------------
- webMAN MOD on the PS3 (its FTP server is on by default).
- A Windows PC in the same network as the PS3, with internet access.
- Python 3 (free): https://www.python.org/downloads/
  When installing, tick "Add python.exe to PATH".

Not included, downloaded automatically on the first run: scetool and the
PS3 keys, needed to sign the emulator but not redistributable. They come
from aldostools' public repositories (webMAN-MOD: scetool.exe, zlib1.dll;
Mamba: the key files), each checked against a fixed hash. Sony's emulator
itself is never downloaded or shipped: the one on your PS3 is patched.


INSTALL
-------
1. PS3 on, in the XMB.
2. Double-click install_hs_netemu.bat. If Windows shows "Windows protected
   your PC", click More info > Run anyway.
3. Enter the PS3's IP address and press Enter.
4. Wait for "done: emulator patched and verified on the PS3".
5. Plug the headset in, start a PS2 game.


TOGETHER WITH OTHER PS2 EMULATOR PATCHES
----------------------------------------
The three PS2 emulator patches (PS3-Dualsense: DualSense,
PS3-PS2NetEMU-MCSlots: "Assign Slots", PS3-Headset-Output: headset) work in
any combination and in any order. Each installer keeps the other patches,
and each patch can be updated or removed on its own. The PS menu always
shows "Headset Volume", "Assign Slots", "Controller Settings".

This needs PS3-Dualsense v3.1.10 or newer (v3.2.0 recommended),
PS3-PS2NetEMU-MCSlots v1.1.0 and PS3-Headset-Output v1.1.0 or newer. With
older versions:
  PS3-Dualsense v3.1.10         works together with the others; update to
                                v3.2.0, which fixes the player number of a
                                controller connected during a PS2 game.
  PS3-Dualsense v3.1.9          its installer removes the other two patches:
                                update it, or run their installers again
                                after it.
  PS3-Dualsense v3.1.8 or older contains its own "Assign Slots": the other
                                installers refuse, update PS3-Dualsense first.
  MC Slots / Headset v1.0.0     keeps working; just update it.


REMOVE
------
Double-click remove_hs_netemu.bat: takes exactly this patch out again, the
rest of the emulator (also other patches) stays as it is.


COMMAND LINE
------------
  python make_hs_netemu.py --ps3 <IP>            install / update
  python make_hs_netemu.py --ps3 <IP> --remove   remove
  python make_hs_netemu.py --in ps2_netemu.self --out ps2_netemu_hs.self
                                                 offline, from a copy
  --scetool <path>   your own scetool (keys in data/ next to it)
