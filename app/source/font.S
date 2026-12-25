	.section .rodata
	.globl	font_bin
	.balign	4
font_bin:
	.incbin	"font.dat"
	.globl	art_bin
art_bin:
	.incbin	"art.dat"
	.balign	4
	.globl	sounds_bin
sounds_bin:
	.incbin	"sounds.dat"
