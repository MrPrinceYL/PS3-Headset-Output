/* Entry table, read and completed by ../hs_netemu_patch.py. Text is read
 * only at run time: what the patcher writes is a constant from then on. */

	.section .text.start,"ax"
	.globl _start
_start:
	.quad	0x48534E4500000001	/* 0x00 "HSNE", layout 1 */
	.quad	text_thunk, text_next, hreg_thunk	/* 0x08 */
	.quad	opd_enter, opd_cross, opd_circle	/* 0x20 our OPDs for the menu vtable */
	.globl	hs_next_opd
hs_next_opd:	/* 0x38: patcher: the OPDs those vtable slots held before (the
		 * emulator's, or another patch's): enter, confirm, back */
	.quad	0, 0, 0
opd_enter:
	.quad	enter_stub, 0x751280, 0
opd_cross:
	.quad	cross_stub, 0x751280, 0
opd_circle:
	.quad	circle_stub, 0x751280, 0

enter_stub:	/* PS menu page 1 entered (vtable 0x949A78+0x10) */
	b	hm_enter
cross_stub:	/* confirm (+0x30) */
	b	hm_cross
circle_stub:	/* back (+0x38) */
	b	hm_circle
text_thunk:	/* FUN_270C24 at 0x270CE4, for "bl <item text>(r3 text, r4 id)":
		 * r0 = item id << 2 (lwzx index, still live). Ours: 0x60..0x6B,
		 * the rest goes on with r0 and r3 untouched. Uses cr7 (dead). */
	cmplwi	7,0,0x60 << 2		/* ID_HSLVL */
	blt	7,text_next
	cmplwi	7,0,0x6B << 2		/* ID_HSVOL */
	bgt	7,text_next
	srwi	4,0,2
	b	hm_text
text_next:	/* patcher: "b" to what the bl at 0x270CE4 called before
		 * (FUN_27E538, or another patch's thunk) */
	.long	0

/* FUN_5ED48 (HidUsb registers its per-interface driver) at 0x5ED58, for
 * "bl FUN_85684": ours first (offered each device before HidUsb; they take
 * only the headset's interfaces), then the emulator's. FUN_5ED48 saved LR;
 * HidUsb's result is returned. */
hreg_thunk:
	mflr	0
	std	0,16(1)
	stdu	1,-128(1)
	std	3,112(1)		/* HidUsb's ops */
	lis	3,hs_ops@ha		/* the headset's speaker */
	addi	3,3,hs_ops@l
	bl	NE_85684
	lis	3,hs_hops@ha		/* its HID interface (volume keys) */
	addi	3,3,hs_hops@l
	bl	NE_85684
	ld	3,112(1)
	bl	NE_85684
	addi	1,1,128
	ld	0,16(1)
	mtlr	0
	blr
hprobe_stub:
	b	hs_probe
hattach_stub:
	b	hs_attach
hdetach_stub:
	b	hs_detach
hctl_stub:	/* control transfer done (result, count, arg) */
	b	hs_ctl_cb
hiso_stub:	/* isochronous request done (status, request, arg) */
	b	hs_iso_cb
hhid_stub:	/* interrupt IN done (result, count, arg) */
	b	hs_hid_cb
hhprobe_stub:
	b	hs_hid_probe
hhattach_stub:
	b	hs_hid_attach
	.balign	8
hs_ops:		/* usbd LDD: name, probe, attach, detach (OPDs) */
	.quad	hs_name, hs_opd_probe, hs_opd_attach, hs_opd_detach
hs_hops:	/* second LDD: the headset's HID interface (detach as the first) */
	.quad	hs_hname, hs_opd_hprobe, hs_opd_hattach, hs_opd_detach
hs_opd_hprobe:
	.quad	hhprobe_stub, 0x751280, 0
hs_opd_hattach:
	.quad	hhattach_stub, 0x751280, 0
hs_opd_probe:
	.quad	hprobe_stub, 0x751280, 0
hs_opd_attach:
	.quad	hattach_stub, 0x751280, 0
hs_opd_detach:
	.quad	hdetach_stub, 0x751280, 0
	.globl	hs_opd_ctl, hs_opd_iso, hs_opd_hid
hs_opd_hid:
	.quad	hhid_stub, 0x751280, 0
hs_opd_ctl:
	.quad	hctl_stub, 0x751280, 0
hs_opd_iso:
	.quad	hiso_stub, 0x751280, 0
	.globl	hs_name
hs_name:
	.asciz	"hsout"
hs_hname:
	.asciz	"hsvol"
	.globl	hs_rgb_path
hs_rgb_path:		/* RGB_FILE (rgb_file.h), without /dev_hdd0 */
	.asciz	"/tmp/headset_rgb.bin"
	.balign	4
