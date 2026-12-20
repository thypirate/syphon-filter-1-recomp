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
 * Each hook counts its calls (debug server: mod_counters, "sf1.widescreen.*"). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mod_plugins.h"
#include "cpu_state.h"

/* World renderer (0x800D40A4), per call: the per-vertex off-screen bound is packed as one word, X in the low half
 * and Y in the high half (`sll t1,t1,16; or t2,t2,t1`), and stored to scratchpad 0x1F8003A0 by `sw t2,0x3A0(v1)` at
 * 0x800D41F8. Its reader is `lh a3,0x3A0(v1)` at 0x800D4858, which flags a vertex when |SX| > bound. Same form as
 * SF2 (0x8001DBE8): widen the stored X half by the revealed margin, keeping the game's own 0x3FF cap. Without this,
 * polygons with every vertex in the new side area are not drawn. */
#define SF1_VERTEX_BOUND_PC   0x800D41F8u
#define SF1_VERTEX_BOUND_WORD 0xAC6A03A0u   /* sw $t2, 0x3A0($v1) */
static void sf1_widen_vertex_bound(struct CPUState* cpu, uint32_t address) {
    (void)address;
    uint32_t t2 = cpu->gpr[10];
    uint32_t x = (t2 & 0xFFFFu) + (uint32_t)psx_mod_widescreen_x_margin();
    if (x > 0x3FFu) x = 0x3FFu;
    cpu->gpr[10] = (t2 & 0xFFFF0000u) | x;
    psx_mod_counter_add("sf1.widescreen.vertex_bound", 1);
}

/* Per-cell test: the renderer skips a cell when every projected corner in depth range lies beyond |SX| > $a1 on the
 * same side. $a1 comes from `mflo $a1` at 0x800D4230, so it is widened right before the next instruction by the
 * margin. Without this, wall cells whose corners all sit in the new side area are not drawn (black wedges).
 * SF2: 0x8001DC24 (`lui $v0,0x8012`); SF1's word differs only in the immediate. */
#define SF1_CELL_BOUND_PC   0x800D4234u
#define SF1_CELL_BOUND_WORD 0x3C028013u   /* lui $v0, 0x8013 */
static void sf1_widen_a1(struct CPUState* cpu, uint32_t address) {
    cpu->gpr[5] += (uint32_t)psx_mod_widescreen_x_margin();
    psx_mod_counter_add(address == SF1_CELL_BOUND_PC ? "sf1.widescreen.cell_bound" : "sf1.widescreen.origin_test", 1);
}

/* Four copies of the object/section origin test (SF2 has three): RTPS the origin (cop2 0x180001), read SZ ($19) and
 * SXY ($14), keep it while 0 < SZ <= $a0 and |SX| < $a1, where $a1 is the caller's half-width. Hook the compare
 * (sub $t2,$t2,$a1) so every caller, including computed ones, gets the revealed margin. $a1 is an argument register,
 * so the caller does not rely on it afterwards. Without this, objects and characters whose origin sits in the new
 * side area are not drawn. */
#define SF1_ORIGIN_TEST_WORD 0x01455022u   /* sub $t2, $t2, $a1 */
static const uint32_t sf1_origin_test_pcs[] = { 0x80077BDCu, 0x800CF0C4u, 0x800D18F0u, 0x800D69B8u };

/* Size test of a big polygon (0x800D5824, called from the world renderer at 0x800D4F68): t6 = min SX - 192
 * (bgtz at 0x800D598C) or max SX + 192 (bltz at 0x800D5994) takes a polygon entirely beyond the 4:3 edge as off
 * screen and leaves it whole. In the revealed margin that polygon is on screen, and left whole a near wall piece
 * there shows as a black wedge. Move both bounds out by the margin, so it is subdivided as on the 4:3 screen. */
#define SF1_SIZE_RIGHT_PC   0x800D598Cu
#define SF1_SIZE_RIGHT_WORD 0x1DC00009u   /* bgtz $t6, +9 */
#define SF1_SIZE_LEFT_PC    0x800D5994u
#define SF1_SIZE_LEFT_WORD  0x05C00007u   /* bltz $t6, +7 */
static void sf1_widen_size_right(struct CPUState* cpu, uint32_t address) {
    (void)address;
    cpu->gpr[14] -= (uint32_t)psx_mod_widescreen_x_margin();
    psx_mod_counter_add("sf1.widescreen.size_right", 1);
}
static void sf1_widen_size_left(struct CPUState* cpu, uint32_t address) {
    (void)address;
    cpu->gpr[14] += (uint32_t)psx_mod_widescreen_x_margin();
    psx_mod_counter_add("sf1.widescreen.size_left", 1);
}

/* The bars beside 4:3 screens (movies, menus, briefings) in the wide view: black as on the PS1, or a dimmed
 * mirror / edge stretch / repeat of the picture. Only the bars change. SF1_SIDE_FILL ("black", "mirror", "stretch",
 * "repeat") overrides the option for a test run. */
static void sf1_side_fill_activate(void) {
    static const struct { const char* name; int mode; } modes[] = {
        { "black", PSX_MOD_SIDE_FILL_BLACK }, { "mirror", PSX_MOD_SIDE_FILL_MIRROR },
        { "stretch", PSX_MOD_SIDE_FILL_STRETCH }, { "repeat", PSX_MOD_SIDE_FILL_REPEAT },
    };
    char choice[16];
    const char* fill = getenv("SF1_SIDE_FILL");
    if (!fill || !*fill) {
        if (!psx_mod_current_option_value("side_fill", choice, sizeof choice)) return;
        fill = choice;
    }
    for (size_t i = 0; i < sizeof modes / sizeof modes[0]; i++)
        if (strcmp(fill, modes[i].name) == 0) { (void)psx_mod_set_side_fill(modes[i].mode); return; }
}

/* The story movies are 2:1 pictures (160 of 240 lines), so the 4:3 screen they sit in leaves black bars on all four
 * sides of a wide view. "full" enlarges them to the view's width, uncropped; the 4:3 movies (logos) and the title
 * keep their size. Same option as SF3. SF1_MOVIE_FIT (full / original) overrides it for a test run. */
static void sf1_movie_fit_activate(void) {
    char choice[16];
    const char* fit = getenv("SF1_MOVIE_FIT");
    if (!fit || !*fit) {
        if (!psx_mod_current_option_value("movie_fit", choice, sizeof choice)) return;
        fit = choice;
    }
    if (strcmp(fit, "full") == 0) (void)psx_mod_set_movie_fit(PSX_MOD_MOVIE_FIT_FILL);
}

static void sf1_widescreen_activate(void) {
    const char* aspect = getenv("SF1_WIDESCREEN");
    unsigned num = 0, den = 0;
    int adaptive = 0;
    if (aspect && strcmp(aspect, "fit") == 0) {
        adaptive = 1;
        num = 16u;
        den = 9u;
    } else if (aspect && *aspect) {
        if (sscanf(aspect, "%u:%u", &num, &den) != 2) return;
    } else {
        char choice[16];
        if (!psx_mod_current_option_value("aspect", choice, sizeof choice)) return;
        adaptive = strcmp(choice, "fit") == 0;
        if (adaptive) {
            num = 16u;
            den = 9u;
        } else if (sscanf(choice, "%u_%u", &num, &den) != 2) {
            return;
        }
    }
    if (!num || !den) return;
    if ((uint64_t)num * 3u == (uint64_t)den * 4u) return;   /* 4:3 is the original view */
    /* Capped at 21:9, as in SF2 and SF3: the bounds below follow the live margin; wider was not checked. */
    if ((uint64_t)num * 9u > (uint64_t)den * 21u) { num = 21u; den = 9u; }
    if (!psx_mod_set_fixed_display_aspect(num, den)) return;
    /* Fit to window: starts at 16:9, follows the window from 4:3 up to 21:9. */
    if (adaptive) (void)psx_mod_set_adaptive_display_aspect(21u, 9u);
    /* In-engine cutscenes draw their letterbox as opaque black quads spanning the 4:3 width; widen them over the
     * revealed margins. */
    psx_mod_set_widescreen_band_extension(1);
    sf1_side_fill_activate();
    sf1_movie_fit_activate();
}

PSX_MOD_CONSTRUCTOR(sf1_register_widescreen) {
    (void)psx_mod_register_activation_plugin("sf1.widescreen", sf1_widescreen_activate);
    (void)psx_mod_register_instruction_plugin("sf1.widescreen", SF1_VERTEX_BOUND_PC, SF1_VERTEX_BOUND_WORD,
                                              sf1_widen_vertex_bound);
    (void)psx_mod_register_instruction_plugin("sf1.widescreen", SF1_CELL_BOUND_PC, SF1_CELL_BOUND_WORD,
                                              sf1_widen_a1);
    (void)psx_mod_register_instruction_plugin("sf1.widescreen", SF1_SIZE_RIGHT_PC, SF1_SIZE_RIGHT_WORD,
                                              sf1_widen_size_right);
    (void)psx_mod_register_instruction_plugin("sf1.widescreen", SF1_SIZE_LEFT_PC, SF1_SIZE_LEFT_WORD,
                                              sf1_widen_size_left);
    for (unsigned i = 0; i < sizeof sf1_origin_test_pcs / sizeof sf1_origin_test_pcs[0]; i++)
        (void)psx_mod_register_instruction_plugin("sf1.widescreen", sf1_origin_test_pcs[i], SF1_ORIGIN_TEST_WORD,
                                                  sf1_widen_a1);
}
