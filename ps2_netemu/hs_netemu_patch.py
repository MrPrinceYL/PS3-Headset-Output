"""Patch the decrypted ps2_netemu.elf of 4.84 CEX (the copy in
/dev_flash/ps2emu/) so PS2 games play their sound in a USB headset, if one is
connected (src/hsne.c, hsne.bin):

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

# the emulator's functions hsne.c calls (NE_OPD_*): OPD, code, its first two
# words. An emulator that differs in one of them is refused.
USED = (
    (0x72D058, 0x0B9848, 0xF821FF717C0802A6),   # ALLOC
    (0x7467C8, 0x27551C, 0x908300309083002C),   # CURSOR
    (0x748490, 0x27E4A8, 0xE922D3407C0802A6),   # TEXT_STR
    (0x729158, 0x0855A8, 0xE92298D87C0802A6),   # USBD_SCAN
    (0x729188, 0x085618, 0xE92298D87C0802A6),   # USBD_OPEN
    (0x729170, 0x0855E4, 0xE92298D87C0802A6),   # USBD_CLOSE
    (0x729140, 0x085538, 0xF821FF817C0802A6),   # USBD_CTRL
    (0x7290F8, 0x085428, 0xE96298D87C0802A6),   # USBD_INTR
    (0x7290E0, 0x0853DC, 0xE92298D87C0802A6),   # USBD_ISO
    (0x73F298, 0x1ECC5C, 0x7D800026F821FF31),   # UFS_OPEN
    (0x73F2C8, 0x1ED5CC, 0xF821FF517C0802A6),   # UFS_READ
    (0x73F280, 0x1ECB10, 0xF821FF717C0802A6),   # UFS_CLOSE
    (0x723920, 0x126008, 0xE9228EF8E9690000),   # TV_OFF
)


def install(elf, blob):
    """install or update; returns the names of the other patches in the chain"""
    for opd, code, words in USED:
        chain.check(elf.r64(opd) == code and elf.r64(opd + 8) == chain.TOC and elf.r64(code) == words,
                    'not the ps2_netemu of 4.84 CEX (function %#x differs)' % code)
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
