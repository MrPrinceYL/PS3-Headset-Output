OUTPUT_FORMAT("elf64-powerpc")
OUTPUT_ARCH(powerpc:common64)
ENTRY(_start)
/* emulator code the thunks branch to (hsnestart.S) */
NE_85684 = 0x85684;	/* FUN_85684: usbd, register a per-interface LDD */
SECTIONS
{
	/* HSNE_BASE: top of the zero tail of the text segment (0x2900AC..0x2FF940,
	 * nothing refers to it; PS3-Dualsense's PS menu code sits at its bottom,
	 * 0x290100 up to about 0x292800), up to HSNE_END in hs_netemu_patch.py */
	. = 0x2F0000;
	.text : { *(.text.start) *(.text .text.*) }
	.opd  : { *(.opd) }
	.rodata : { *(.rodata .rodata.*) }
	.toc  : { *(.toc .got) }
	.data : { *(.data .data.*) }
	.bss  : { *(.bss .bss.*) *(COMMON) }
	/DISCARD/ : { *(.comment) *(.note*) *(.eh_frame) }
}
