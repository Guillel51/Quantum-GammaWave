/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* FELUCCA memory map.
 * Code + constants execute in place from XIP (app.bin offset 0 = 0x02000120).
 * RAMTEXT (JIANT 0.6.78: at the top of the pool, was 0x01C00000): .ram_text (code that must run while the flash is
 * busy: the flash driver), .c1_text (the second core's loop), .hot_text (core 0's hottest audio code). A call reaches
 * +-4 MiB (pi32v2 imm23 x 2, no long calls in this compiler): RAM code there reaches the whole XIP image (build.py
 * checks the margin); at 0x01C00000 it reached none of it.
 * LOWBUF 0x01C00000..0x01C08000 (0.6.78; 0.6.82: 4 KiB more, the steps grew; 1.4.5: the last page, which nothing
 * used -- it was kept "for RAM-run debug" -- joins it): main-loop buffers (undo, the project scratch, the song
 * section's stage, the flash driver's staging buffer and the generator's backup), zeroed at boot. Every one of them
 * is touched from the main loop only: the audio ISR never reads across a flash write. 8 KiB of .data+.bss back.
 * RAM  : .data/.bss (96 KiB)
 * POOL : big zero-initialised buffers (FX lines, canvases), section .pool
 * STACKS with 256-byte guard bands; NOINIT survives resets and UBOOT entry.
 * 0x01C7FD50.. is reserved: boot_info, boot-state mailbox, vector table. */
MEMORY
{
    /* (FASE 8/9 2026-11-30) THE SLOT IS THE AREA. The app area is [0x04000,0x93000) = 0x8F000 = 585 728 B;
     * with the 0x120 app_area_head, cfg_tool.bin (383 B) and the cfg block (751 B of eq table) the largest
     * app.bin the area can hold is 584306 B, and the build refuses more (tools/fm1pkg_make.py checks the
     * region against the area). The vendor VM at 0x93000 does not move: this is the space the area had
     * unused, not a frontier taken from anyone. */
    XIP    (rx)  : ORIGIN = 0x02000120, LENGTH = 0x8ea72
    LOWBUF (rw)  : ORIGIN = 0x01C00000, LENGTH = 0x8000
    RAM    (rwx) : ORIGIN = 0x01C08000, LENGTH = 96K
    POOL   (rw)  : ORIGIN = 0x01C20000, LENGTH = 0x50000
    /* (FASE 1/6) up 1 KiB (0x01C71000 -> 0x01C70C00 origin), length down the same KiB so the guard band at
     * 0x01C76800 does not move: the XIP code grew 500 B with the MORPH graphs and the call window from the RAM
     * code had 8 032 B left of the required 8 192.
     * (FASE 2/6) up 2.5 KiB more, 0x01C70C00 -> 0x01C71600, length 0x5C00 -> 0x5200: turning the window cache
     * on grows the XIP code by 3 288 B and the call window from the RAM code fell to 5 856 B of the 8 192
     * required. The window keeps the RAM code (3 940 B) and the cold `.ramdata` tail (16 656 B) in 20 992 B, and
     * the guard band still starts at 0x01C76800. */
    /* (FASE 5e 2026-11-27) up 2 KiB, length down the same 2 KiB (0x4C00 -> 0x4400) so the guard band at
     * 0x01C76800 does not move: the XIP code grew with the FX page's own layout, M-WIDE's field, FX-MASTER's cards
     * and the models' emblems, and the call window from the RAM code fell to 7 036 B of the 8 192 required. The
     * window keeps the RAM code (3 940 B) and the cold .ramdata tail (9 168 B) in 17 408 B, 4 492 B to spare. */
    /* (FASE 8/9) the window cache is off (build.py: FELUCCA_WINCACHE=0), so the cold .ramdata tail it kept
     * is gone; the 2 688 B the origin moves up are what the call window needs after the XIP code shrank
     * (5 612 B of the 8 192 required), and the length drops the same so the guard band at 0x01C76800
     * stays where it is. */
    /* (FASE 1/3 2026-12-03) up 144 B in all (0x01C73EC0 -> 0x01C73F50), length down the same, the guard band at
     * 0x01C76800 unmoved: the legible floors of OP ENV and LFO CURVE added 12 B of XIP, and the DSTYLE pack moved
     * 1 218 B out of .text into the LZ4 blob, which grew the code a little and left the call window at 8 092.
     * The RAM code itself is 3 940 B of what is left here. */
    /* (v3.5.6) UP 200 B, LENGTH DOWN THE SAME, THE GUARD BAND AT 0x01C76800 UNMOVED: fl_enter and fl_exit stopped
     * being inlined into each of the five SFC entry points (hal/fm1_flash.h), which takes a repeated copy out of
     * .ram_text. The window gives that room back as reach, which is the budget the release was blocked on: the RAM
     * code's calls fell to 8 024 B of the 8 192 the loader needs. The floor build.py checks (2 048 B free) holds
     * because the move is what the removed copies pay for. */
    /* (v3.5.11) 256 B DOWN THE ORIGIN, 256 B UP THE LENGTH, THE GUARD BAND AT 0x01C76800 UNMOVED. The fault
     * handler's record writer and its vector stubs live in .ram_text.fault (v3.5.10), and the 2 048 B headroom
     * floor the build asks for came out 104 B short. Moving the start down takes those bytes from the pool, which
     * keeps 13 728 B of its 8 192 B floor, and costs the call window 256 B of reach (8 960 -> 8 704, still above
     * the 8 192 the loader needs). No floor and no guard band moved. */
    /* (v3.5.36) THE RESERVE GIVES 1 024 B TO THE REACH: start 0x01C75084 -> 0x01C75484, length 0x177C -> 0x137C, the
     * window's end and the guard band at 0x01C76800 unmoved. This is the one layout lever that was left, and it was
     * measured on the ELF of d4adbae0 before touching anything: the window held 6 012 B = 3 964 B of RAM code
     * (.ram_text 3 816 + .c1_text 148, with .hot_text and .ramdata empty) + a 2 048 B reserve that no build since
     * v3.5.6 has touched -- the biggest real step in that code was 200 B (v3.5.6, when fl_enter/fl_exit stopped being
     * inlined five times). The live constraint is the other margin: reach = _rt_start + 0x400000 - _ecode measured
     * 8 244 B against a floor of 8 192, so every release after this one needed its last 100 B shaved out of XIP code
     * to keep a *margin* above a *margin*. The trade: 1 024 B of reserve for 1 024 B of reach, which keeps a reserve
     * of 1 024 B (five times the largest step ever measured) and gives reach 9 268 B (1 076 B over the floor) before
     * the fault page's new row is written. The dead gap below (0x01C70000..0x01C75084, 20 612 B, no region) cannot
     * buy reach: moving the start down moves it away from XIP, which is what reach measures. build.py's RAMTEXT
     * headroom floor moves with this (2 048 -> 1 024) and target.yml declares the 1 024 B of margin this spends. */
    /* (v3.5.38) 16 B MORE FOR THE MINIMAL SET. The RAM block of the fault path gained two stores in Phase 1 (the flags
     * cleared before the magic, and the reset cause, both of which used to live only in the XIP tail) and .ram_text
     * went 3 964 -> 3 980 B, which left the headroom under the 1 024 B floor. The window is now sized at exactly
     * code + floor. FASE 1b added the interrupted SP to the same block, so the code is 3 984 B and the window is
     * 3 984 + 1 024 = 5 008 B = 0x1390: the start is 0x01C76800 - 0x1390 = 0x01C75470. The end and the guard band at
     * 0x01C76800 do not move, the floor stays 1 024, and `reach` is 9 172 B against 8 192. The window is sized from the
     * code the block really has, which is the only way this arithmetic can be checked from the map. */
    RAMTEXT (rwx): ORIGIN = 0x01C75490, LENGTH = 0x1370   /* (FASE 6/8 2026-12-30) up 32 B, length down the same 32:
                                                           * GLOB > LENGTH (G_GLEN) left .text 198 B larger and the
                                                           * reach at 8 020 of 8 192 on the AC791N FF of 01420172;
                                                           * after glen_sync in project.c (not inlined) and the
                                                           * redundant % NTRK cuts the target of 59951e5b measured
                                                           * reach 8 212 with RAM code 3 904 B. Moving the start
                                                           * 32 B splits the 100 B of total margin: reach 8 244
                                                           * (+52 over its floor) and RAM code headroom 1 072
                                                           * (+48 over its 1 024 floor). End and guard band stay at
                                                           * 0x01C76800. */   /* (v3.5.7) up 32 B and 32 B off the length, so the window
                                                           * ends where it ended (0x01C76800) and `reach` gains the
                                                           * 32 B: the target build of 9a224d4e measured 8 176 of
                                                           * 8 192, 16 B short, with .ram_text at 3 484 of 5 788,
                                                           * so the code is not what needs the room -- the start is. */
                                                           /* (3.3.40, final) up another 48 B, the last of the window:
                                                           * cv_pill and cv_row took the XIP code down from 471 120 to
                                                           * 470 896 B and the reach from 7 932 to 8 156 of the 8 192
                                                           * the loader needs, so 36 B were still missing and the RAM
                                                           * code's headroom could give exactly 48: 6 036 - 48 - 3 940
                                                           * leaves 2 048 B, which is the floor build.py checks. XIP
                                                           * free 5 074 B. The guard band at 0x01C76800 does not move.
                                                           * (3.3.40) up 1 152 B, length down the same: the three
                                                           * drawings of ANALOG>CHAR, LOFI>TONE and LOFI>CHAR added
                                                           * 1 840 B of XIP code (graph_lofi_tone 782,
                                                           * graph_analog_chr 534, graph_lofi_chr 524) and the
                                                           * RAM->XIP call reach fell from 8 216 to 6 392 B of the
                                                           * 8 192 the loader needs; the font grid gave the image
                                                           * back 1 808 B but those are constants, not code, so the
                                                           * window is what moves. It stops at 1 152 B because the
                                                           * RAM code needs 2 048 B of headroom (3 940 B of the
                                                           * 5 988 left here) and the rest must come from code; the
                                                           * guard band at 0x01C76800 does not move. */   /* (v3.3.29) up 512 B, length down the same: the FX
                                                           * keyboard's state shading (fx_grad, the five key bodies)
                                                           * grew the XIP code until the RAM->XIP call reached only
                                                           * 7 872 B past its end, under the 8 KiB floor; the guard
                                                           * band 0x01C76800 does not move. */  /* (FASE 6/7 bis) up 2 144 B, length down the same: gen_keep (2 176 B) left the cold tail for .bss and cv_rowh (960 B) left .bss for .pool; guard band 0x01C76800 unmoved. */  /* (FASE 5/7) up 256 B, length down the same: t_on/t_off/prio grew .text 240 B and the
                                                         * RAM code's 8 KiB call reach fell to 8 048; the window's end and the guard band do not move. */ /*  /* (FASE 6, 2.42.10) up 1 KiB, length down the same, the guard band at 0x01C76800 unmoved:
                                                           * the four FX badges (the chorus, the phaser, the flanger, the
                                                           * distortion), the ENV's lit edge and the chorus pages' own
                                                           * rate grew the XIP code ~600 B and the call window fell to
                                                           * 7 580 B of the 8 192 required; it is 8 604 B now. The
                                                           * window is 11 872 B; the glyph LUTs (hc_tab, 1 548 B) go
                                                           * back to .bss, which has the room, so the cold tail fits. */
                                                           /* (FASE ADICIONAL 3, 2.42.3) up 512 B, length down the same, the guard band at 0x01C76800 unmoved: the delay's
                                                           * guard, its sliced clear and the breadcrumbs grew the XIP code
                                                           * by 472 B and the call window fell to 7 876 B of 8 192 (8 388
                                                           * now); the window keeps the RAM code (3 940 B) in 12 896 B. */
                                                           /* (FASE ADICIONAL 2, 2.42.2) up 256 B, length down the same
                                                           * 256 so the guard band at 0x01C76800 does not move: this
                                                           * phase's visual work (the FX cards' painted glyphs, the
                                                           * chorus floor, the emblem's rescaled frames) grew the XIP
                                                           * code by 644 B and the call window from the RAM code fell
                                                           * to 8 092 B of the 8 192 required; it is 8 348 B now. The
                                                           * window keeps the RAM code (3 940 B) in 13 408 B, 9 468 B
                                                           * to spare. */   /* (2.37.0) up 512 B, length down the same 512: the card
                                                           * glyphs' three bands (icons.c, cv_icon_card) grew the
                                                           * XIP code just enough for the call window from the RAM
                                                           * code to fall to 7 940 B of the 8 192 required; it is
                                                           * 8 452 B now and the guard band at 0x01C76800 does not
                                                           * move. The window keeps the RAM code (3 940 B) in
                                                           * 13 664 B, 9 724 B to spare. */   /* (2.36.0) up 512 B, length down the same 512: HOME's
                                                           * MIXER and PERFORMANCE grew the XIP code by 252 B and
                                                           * the call window from the RAM code fell to 8 000 B of
                                                           * the 8 192 required. The guard band at 0x01C76800 does
                                                           * not move; the window is 13 664 B for 3 940 B of RAM
                                                           * code, and the build checks the rest. */   /* (FASE 5c 2026-11-27) up 512 B, length down the same 512
                                                           * so the guard band at 0x01C76800 does not move: the LZ4
                                                           * decoder grew the XIP code by 176 B and the call window
                                                           * from the RAM code fell to 8 056 B of the 8 192 required
                                                           * (the RAM code itself is 3 940 B of the window). */   /* (0.6.97, 0.7.0, 1.0-GW: up 2 KiB so calls from RAMTEXT reach
                                                           * >16 KiB past the XIP image's end; user stack is 13.75 KiB)
                                                           * (FASE 3/8 2026-11-27) up 1 KiB more, 0x01C71600 -> 0x01C71A00,
                                                           * length 0x5200 -> 0x4E00, the guard band still at 0x01C76800: the
                                                           * knee's second copy (rev_room_soft, CLOUD's own network) grew the XIP
                                                           * code by 748 B and the call window from the RAM code fell to 7 956 B
                                                           * of the 8 192 required. The window holds 19 572 B of its 19 968. */
    NOINIT (rw)  : ORIGIN = 0x01C7C000, LENGTH = 0x3D50
}
SECTIONS
{
    /* (1.0-GW) _ecode: the end of the code. All the code comes first, the constants after it (fonts, icons, tables,
     * presets, strings): only code calls or is called by the RAM code, so the call reach (build.py) is measured to
     * _ecode, not to the image's end */
    .text : { KEEP(*(.text.crt0)) *(.text*) . = ALIGN(4); _ecode = .; *(.rodata*) . = ALIGN(4); _etext = .; } > XIP
    /* (3.3.40) THE BOOT BLOCK, PACKED (tools/bootpack.py, FELUCCA_BOOT_LZ4). The two sections crt0 copies to RAM
     * (.ram_text and .data, 4 644 B together) travel here compressed, and the decoder writes them where they belong.
     * It sits after .text in XIP, so _ecode and the call reach from the RAM code do not move; it carries no code. */
    .boot_blob : { _bb_start = .; KEEP(*(.boot_blob)) . = ALIGN(4); _bb_end = .; } > XIP
    /* (FASE CRITICA 2026-12-21) `.ram_fault` IS THE FIRST THING IN THE RAM CODE WINDOW. hal/fm1_vec.S's stubs and
     * fm1_fault_c are in `.ram_text.fault*`, picked here before the wildcard, and bounded by _rf_start/_rf_end: the
     * build's "RAM code makes no calls" rule (tools/build.py) is the rule this block cannot follow, because the
     * handler has to reach the screen once the record is written. The symbols are what that rule reads to allow the
     * calls inside this block and nowhere else. It is still copied by the same boot block: no new copy step. */
    .ram_text : { _rt_start = .; _rf_start = .; KEEP(*(.ram_text.fault*)) . = ALIGN(4); _rf_end = .; KEEP(*(.ram_text*)) . = ALIGN(4); _rt_end = .; } > RAMTEXT AT > XIP
    _rt_load = LOADADDR(.ram_text);
    /* (JIANT 0.6.71) the second core's waiting loop (hal/fm1_multicore.h): in RAM, after the flash driver, inside the
     * guard's RAM code window (_rt_start .. _c1t_end); its own section, as it calls the jobs (the build's check that
     * .ram_text calls nothing still holds) */
    .c1_text : { _c1t_start = .; KEEP(*(.c1_text*)) . = ALIGN(4); _c1t_end = .; } > RAMTEXT AT > XIP
    _c1t_load = LOADADDR(.c1_text);
    /* (JIANT 0.6.78) core 0's hottest audio code (tools/build.py HOT_FNS): in RAM after the second core's loop, inside the
     * same RAM code window (_rt_start .. _hot_end) */
    .hot_text : {
        _hot_start = .;
        KEEP(*(.hot_text*))   /* (tools/build.py HOT_FNS: their sections renamed in the optimised IR) */
        . = ALIGN(4);
        _hot_end = .;
    } > RAMTEXT AT > XIP
    _hot_load = LOADADDR(.hot_text);
    /* (2.5.0) THE WINDOW'S TAIL, FOR COLD DATA. RAMTEXT is 24 KiB; the RAM code that has to keep running while the
     * flash is busy uses about 4 KiB of it, and the rest was idle while the 96 KiB RAM window was down to 4.7 KiB
     * of headroom. The buffers here are main-loop only -- none of them is read from the audio ISR -- so they cost
     * nothing in latency where they are now, and the RAM window gets their bytes back. NOLOAD: the boot copy of
     * the code above cannot write them, and the ASSERT fails the link instead of the unit. */
    .ramdata (NOLOAD) : { _rd_start = .; *(.bss.ramdata*) *(.ramdata*) . = ALIGN(4); _rd_end = .; } > RAMTEXT
    ASSERT(_rd_end <= ORIGIN(RAMTEXT) + LENGTH(RAMTEXT), "RAMTEXT is full: the RAM code and its cold data outgrew the window")
    .data : { . = ALIGN(4); _data_start = .; *(.data*) *(.sdata*) . = ALIGN(4); _data_end = .; } > RAM AT > XIP
    _data_load = LOADADDR(.data);
    /* (P0 2027-01-01) THE GLOBAL-MERGE GROUPS ARE PACKED AT 4 BYTES. Each .L_MergedGlobals section was aligned to
     * 16 and left 1..15 bytes of anonymous padding before the next one: 407 B in the 5-part ELF and 479 B in the
     * 6-part ELF, over the 315 B baseline. SUBALIGN(4) packs them without touching caps or baselines; the two
     * objects with a real alignment requirement keep it: fm1_mc_box on its 64-byte cache lines and um_ring on 16. */
    .bss (NOLOAD) : SUBALIGN(4) {
        _bss_start = .;
        . = ALIGN(64);
        *(.bss.fm1_mc_box)
        . = ALIGN(16);
        *(.bss.um_ring)
        *(.bss*) *(.sbss*) *(COMMON)
        . = ALIGN(4);
        _bss_end = .;
    } > RAM
    .pool (NOLOAD) : { _pool_start = .; *(.pool*) . = ALIGN(4); _pool_end = .; } > POOL
    /* (JIANT 0.6.71) the second core's stacks (hal/fm1_multicore.h): 6 KiB for the render, 1 KiB for an exception */
    .c1_stacks (NOLOAD) : { . = ALIGN(32); _c1_stack_lo = .; . += 7168; _c1_stack_hi = .; } > POOL
    _c1_ustack_top = _c1_stack_lo + 6144;
    _c1_sstack_top = _c1_stack_hi;
    .lowbuf (NOLOAD) : { _low_start = .; *(.lowbuf*) . = ALIGN(4); _low_end = .; } > LOWBUF
    /* (1.4.5) the window is a budget of its own: a buffer that outgrows it must fail here, not at run time */
    ASSERT(_low_end <= ORIGIN(LOWBUF) + LENGTH(LOWBUF), "LOWBUF is full: a main-loop buffer outgrew its window")
    .noinit (NOLOAD) : { _ni_start = .; *(.noinit*) . = ALIGN(4); _ni_end = .; } > NOINIT
    /* (v1.5.12) THE SAME RULE LOWBUF HAS, FOR THE WINDOW THAT WAS CLOSEST TO FULL: 15 572 of 15 696 B used,
     * 124 B to spare. A no-init buffer that grows past it linked fine and then shared memory with the guard
     * words and the stacks at run time. It fails here now, with the unit untouched. */
    ASSERT(_ni_end <= ORIGIN(NOINIT) + LENGTH(NOINIT), "NOINIT is full: a no-init buffer outgrew its window")
    _guard0 = 0x01C76800; _ustack_lo = 0x01C76900; _ustack_top = 0x01C7A000;
    /* (v3.5.99, P0 2026-12-27) THE SUPERVISOR STACK NO LONGER TOUCHES NOINIT. It ended at 0x01C7C000, which is
     * ORIGIN(NOINIT) and the first byte of `fm1_crash`: a frame that overshoots the top lands inside the record it is
     * supposed to describe. The unit's capture of 2026-12-27 shows exactly that: the interrupted supervisor SP was
     * 0x01C7C06C, 108 B above the top, so the handler's own frame covered 0x01C7C004..0x01C7C067 -- the record and
     * `felucca_dbg` (0x01C7C060). 128 B of the 7 936 B window are given back as a gap (the stack keeps 7 808 B, and
     * the boot's own measurement used ~1 KB), so the worst case damages the stack, which the guard already watches,
     * and not the evidence. The ASSERT below is the rule, not the number: NOINIT may never start closer than a
     * handler frame plus its guard band. */
    _sstack_top = 0x01C7BF80;
    _guard1 = 0x01C7A000; _sstack_lo = 0x01C7A100;
    ASSERT(ORIGIN(NOINIT) - _sstack_top >= 0x80,
           "the supervisor stack has no gap to NOINIT: a frame past its top would overwrite fm1_crash")
    /DISCARD/ : { *(.comment) *(.note*) }
}
