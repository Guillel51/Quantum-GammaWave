/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* 128 fatal-vector stubs, 6 bytes each: VEC[n] = fm1_fatal_stubs + 6*n.
 * The call leaves rets = stub + 6, so common code recovers n.
 *
 * (v3.5.8) THE STUBS AND THE COMMON PATH RUN FROM RAM. They were .text: an exception taken inside an SFC window
 * (fl_enter has SFC_CON at zero: a bus error, a stack that runs out, a fault of core 1 while it renders through an
 * autosave) jumped to code nobody was serving, the fetch faulted on the same vector and the unit reset by watchdog
 * with no record at all. From .ram_text the stub and the common code always run; hal/fm1_irq.h fm1_fault_c() is in
 * the same section for the same reason, and it writes the record before its first call out to the image. */
	.section .ram_text.fm1vec,"ax",@progbits
	.globl fm1_fatal_stubs
	.balign 2
fm1_fatal_stubs:
	.rept 128
	[--sp] = {rets}
	call fm1_fatal_common
	.endr

	.section .ram_text.fm1vec_common,"ax",@progbits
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
