/* SPDX-License-Identifier: GPL-3.0-only
 * (FASE 11/12 2026-12-29) WHAT ONE MORE PART COSTS IN STATIC RAM, measured on the host from the real sources.
 * Built twice, -DNPART=5 and -DNPART=6; the ubuntu runner builds it with gcc and the suite's clang. It does not
 * change the shipped firmware: NPART is a build flag; since v3.7.8 core.h defaults to 6 and the five-part
 * profile is -DNPART=5 (tests/six_parts_shipped_test.py).
 *   clang -w -DNPART=5 -Ibuild/gen -Ifirmware/src -Itests -o sz5 tests/six_parts_size.c -lm
 *   clang -w -DNPART=6 -Ibuild/gen -Ifirmware/src -Itests -o sz6 tests/six_parts_size.c -lm
 * Only the objects of tests/hostsim.c are here (core, engines, params, mod, voice, slicer, fx, seq); the engine
 * arenas come through cores' state (eng_arena) and each engine's own per-part arrays are measured by the target
 * build (tools/part_cost.py), not here. Output: one "name bytes" line each, the same order in both builds. */
#define main hostsim_main
#include "hostsim.c"
#undef main

#define S(n, x) printf("%-22s %8d\n", n, (int)sizeof(x))

int main(void)
{
    printf("%-22s %8d\n", "NPART", (int)NPART);
    printf("%-22s %8d\n", "VPOOLN", (int)VPOOLN);
    S("trk[]", trk);
    S("eng_arena[]", eng_arena);
    S("vpool[]", vpool);
    S("slot_arena[]", slot_arena);
    S("mp_lvl[]", mp_lvl);
    S("mp_pan[]", mp_pan);
    S("mp_seen[]", mp_seen);
    S("ap_ph[]", ap_ph);
    S("ap_free[]", ap_free);
    S("ap_sh[]", ap_sh);
    S("mc_tk[]", mc_tk);
    S("motion_base[][]", motion_base);
    S("motion_active[][]", motion_active);
    S("motion_locked[][]", motion_locked);
    S("mo_out[][]", mo_out);
    S("chord_last[][]", chord_last);
    S("chord_nlast[]", chord_nlast);
    S("cin_note[][]", cin_note);
    S("cin_vel[][]", cin_vel);
    S("cin_n[]", cin_n);
    S("cin_up[]", cin_up);
    S("fl_cnt[][]", fl_cnt);
    S("fl_pass[]", fl_pass);
    S("xp_more[][]", xp_more);
    S("xp_morev[][]", xp_morev);
    S("ms_more[][]", ms_more);
    S("tf_ic1[]", tf_ic1);
    S("tf_ic2[]", tf_ic2);
    S("tf_side[][]", tf_side);
    S("tf_on[]", tf_on);
    S("tf_ft[]", tf_ft);
    S("tf_cmb[]", tf_cmb);
    S("tf_xb[]", tf_xb);
    S("tf_fo[]", tf_fo);
    S("comb_of_part[]", comb_of_part);
    S("comb_p16[]", comb_p16);
    S("vown[]", vown);
    S("snd_ref[]", snd_ref);
    S("dist_w[]", dist_w);
    S("ad_t[]", ad_t);
    S("drw_t[]", drw_t);
    S("dx_pcur[][]", dx_pcur);
    S("fm6_patch[][]", fm6_patch);
    S("fm6_own[][]", fm6_own);
    S("fm6_lfo[]", fm6_lfo);
    S("fm6_lfo_v[]", fm6_lfo_v);
    S("fm6_lfo_d[]", fm6_lfo_d);
    S("fm6_trim[]", fm6_trim);
    S("fm6_tgen[]", fm6_tgen);
    S("fm6_pgen[]", fm6_pgen);
    S("fm6_slot[]", fm6_slot);
    return 0;
}
