/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (v3.5.8) TWO STUBS, NOT 128: 768 B OF XIP FOR A NUMBER NOBODY READ. Every one of the 128 entries had its own six
 * bytes so the common code could recover which vector fired from rets. The only vector this record is about is 1 (the
 * CPU exception), and every other one that can fire was attached by fm1_irq_attach, which overwrites its entry. So
 * vector 1 gets the stub that names it and the other 127 share one that reports without an index (`vec` = 0x7F,
 * printed as unknown). The window had 3 496 B free, 600 under the 4 096 ideal: this is the 756 B that takes it back.
 * The call leaves rets = stub + 6, so common code recovers the vector. */
	.section .ram_text.fault_vec,"ax",@progbits
	.globl fm1_fatal_stubs
	.globl fm1_fatal_other
	.balign 2
fm1_fatal_stubs:
	[--sp] = {rets}
	call fm1_fatal_common
fm1_fatal_other:
	[--sp] = {rets}
	call fm1_fatal_common

	.section .ram_text.fault_common,"ax",@progbits
	.globl fm1_fatal_common
fm1_fatal_common:
	trigger
	[--sp] = {sp, ssp, usp, icfg, psr, rets, retx, rete, reti}
	[--sp] = {r15-r0}
	r0 = sp				/* frame: r0..r15, reti, rete, retx, rets(stub+6), psr, icfg, usp, ssp, sp, rets(orig) */
	call fm1_fault_c
	/* (JIANT 0.6.71) back only after a fault of the second core (held now: fm1_irq.h): core 0 resumes, as an ISR
	 * wrapper returns. reti, the interrupted rets and psr go to the frame's last three words (f[23..25]), where the
	 * pop of {psr, rets, reti} finds them (Melodee's layout); sp ends where the exception found it */
	r0 = [sp+64]			/* f[16] reti */
	r1 = [sp+100]			/* f[25] the interrupted rets */
	r2 = [sp+80]			/* f[20] psr */
	[sp+92] = r0
	[sp+96] = r1
	[sp+100] = r2
	{r15-r0} = [sp++]
	sp += 28			/* past f[16..22] */
	{psr, rets, reti} = [sp++]
	csync
	rti
