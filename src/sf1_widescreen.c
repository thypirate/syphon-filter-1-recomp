/* Syphon Filter 1: widescreen view.
 *
 * Port of Syphon Filter 2's sf2_widescreen.c (same Eidetic engine, older renderer form). Every site below was found
 * in SF1 by instruction pattern (syphon-filter-engine find_sites.py, then checked by disassembly), not by SF2
 * address, and each hook is registered on its exact instruction word, so a different disc fails loudly instead of
 * patching the wrong code.
 *
 * Widescreen is mod-owned in PSXRecomp: the package's "aspect" option (launcher: Mods > Widescreen > Aspect ratio,
 * "4_3", "16_9" or "fit") selects the display aspect at activation. Fit to window starts at 16:9 and follows the
 * window from 4:3 up to 21:9. SF1_WIDESCREEN ("16:9", "21:9", "4:3", or "fit") overrides the option for a test run;
 * any aspect is capped at 21:9. 4:3 keeps the original view, and every hook adds a margin of 0 there.
 * The rest is configuration in game.toml: [widescreen] gte_game_mode classifies 3D gameplay frames (menus,
 * briefings and FMV stay 4:3) and [widescreen.cull] slti_sites widens the character renderers' small-triangle keep
 * tests (slti at,t6,0xc3 at 0x800D1FD0 and 0x800D272C).
 * Each hook counts its calls (debug server: mod_counters, "sf1.widescreen.*").
 *
 * The code is shared by SF1, SF2 and SF3: port-common/sf-engine/sf_widescreen.c. This file holds SF1's sites.
 *
 * World renderer (0x800D40A4), per call: the per-vertex off-screen bound is packed as one word, X in the low half
 * and Y in the high half (`sll t1,t1,16; or t2,t2,t1`), and stored to scratchpad 0x1F8003A0 by `sw t2,0x3A0(v1)` at
 * 0x800D41F8. Its reader is `lh a3,0x3A0(v1)` at 0x800D4858, which flags a vertex when |SX| > bound. Same form as
 * SF2 (0x8001DBE8): widen the stored X half by the revealed margin, keeping the game's own 0x3FF cap.
 * Per-cell test: $a1 comes from `mflo $a1` at 0x800D4230, so it is widened right before the next instruction.
 * SF2: 0x8001DC24 (`lui $v0,0x8012`); SF1's word differs only in the immediate.
 * Four copies of the object/section origin test (SF2 has three): RTPS the origin (cop2 0x180001), read SZ ($19) and
 * SXY ($14), keep it while 0 < SZ <= $a0 and |SX| < $a1, where $a1 is the caller's half-width; the hook is on the
 * compare (sub $t2,$t2,$a1).
 * Size test of a big polygon (0x800D5824, called from the world renderer at 0x800D4F68): t6 = min SX - 192
 * (bgtz at 0x800D598C) or max SX + 192 (bltz at 0x800D5994). */
#include "mod_plugins.h"
#include "sf_widescreen.h"

static const uint32_t k_origin_test_pcs[] = { 0x80077BDCu, 0x800CF0C4u, 0x800D18F0u, 0x800D69B8u };

static const sf_widescreen_config k_sf1_widescreen = {
    .id = "sf1.widescreen",
    .counter_prefix = "sf1.widescreen",
    .env_aspect = "SF1_WIDESCREEN",
    .env_side_fill = "SF1_SIDE_FILL",
    .env_movie_fit = "SF1_MOVIE_FIT",
    .vertex_bound = {0x800D41F8u, 0xAC6A03A0u},   /* sw $t2, 0x3A0($v1) */
    .vertex_bound_reg = 10,                       /* $t2 */
    .vertex_bound_cap = 0x3FFu,
    .cell_bound = {0x800D4234u, 0x3C028013u},     /* lui $v0, 0x8013 */
    .half_width_reg = 5,                          /* $a1 */
    .size_right = {0x800D598Cu, 0x1DC00009u},     /* bgtz $t6, +9 */
    .size_left = {0x800D5994u, 0x05C00007u},      /* bltz $t6, +7 */
    .size_reg = 14,                               /* $t6 */
    .origin_test_pcs = k_origin_test_pcs,
    .origin_test_count = sizeof k_origin_test_pcs / sizeof k_origin_test_pcs[0],
    .origin_test_word = 0x01455022u,              /* sub $t2, $t2, $a1 */
};

PSX_MOD_CONSTRUCTOR(sf1_register_widescreen) { sf_widescreen_register(&k_sf1_widescreen); }
