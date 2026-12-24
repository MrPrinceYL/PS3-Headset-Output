"""Patch the decrypted ps2_netemu.elf of 4.84 CEX (the copy in
/dev_flash/ps2emu/) so PS2 games also play their sound in a USB headset
(src/hsne.c, hsne.bin):

  - hsne.bin goes to HSNE_BASE, the top of the zero tail of the text segment
    (the emulator's code ends at 0x2900A8; nothing refers to the tail)
  - FUN_5ED48 (HidUsb registers its USB driver), bl FUN_85684 at 0x5ED58:
    our two drivers (speaker, volume wheel) are registered first
  - PS menu main page vtable 0x949A78 (+0x10 enter, +0x30 confirm, +0x38
    back) and the item text call at 0x270CE4: "Headset Volume"

The menu hooks are a chain shared with the other PS2 emulator patches
(PS3-Dualsense, PS3-PS2NetEMU-MCSlots), see netemu_chain.py: the patches can
be installed, updated and removed in any order, the others keep working.

  python hs_netemu_patch.py in.elf out.elf            # install (or update)
  python hs_netemu_patch.py --remove in.elf out.elf   # remove
"""
import os
import sys

import netemu_chain as chain
from netemu_chain import Elf, ChainError as PatchError  # noqa: F401 (make_hs_netemu.py)

HSNE_BASE = 0x2F0000                  # src/hsne.ld (..0x2FF940, end of the zero tail)
MAGIC = 0x48534E4500000001            # src/hsnestart.S _start: "HSNE", layout 1
HERE = os.path.dirname(os.path.abspath(__file__))
HSNE = os.path.join(HERE, 'hsne.bin')


def install(elf, blob):
    """install or update; returns the names of the other patches in the chain"""
    return chain.install(elf, blob, HSNE_BASE)


def remove(elf):
    chain.remove(elf, MAGIC, 'the headset patch')


def main():
    args = sys.argv[1:]
    rm = args[:1] == ['--remove']
    if rm:
        args = args[1:]
    if len(args) != 2:
        sys.exit(__doc__)
    try:
        elf = Elf(open(args[0], 'rb').read())
        if rm:
            remove(elf)
            print('headset patch removed')
        else:
            others = install(elf, open(HSNE, 'rb').read())
            print('headset patch at %#x (%s)' % (HSNE_BASE, 'with ' + ', '.join(others) if others
                                                  else 'no other menu patch'))
    except PatchError as e:
        sys.exit('ERROR: %s, nothing changed' % e)
    open(args[1], 'wb').write(elf.b)


if __name__ == '__main__':
    main()
