/* Syphon Filter 1: draw world walls and floors that pass behind the camera.
 *
 * Port of Syphon Filter 2's sf2_near_clip.c (itself a port of SF3's sf3_near_clip.c; same Eidetic engine). SF1's world
 * renderer has SF2's form: unpacked SXY records, a flag-sum drop, a facing branch with no spare instruction before it.
 * Every site was found in SF1 by instruction pattern (syphon-filter-engine find_sites.py) and by aligning SF1's code
 * with SF2's instruction by instruction, and is registered on its exact instruction word, so another disc fails closed
 * instead of patching the wrong code.
 *
 * What it fixes. The PS1 has no near clipping. A world vertex behind the camera (or nearer than H/2, where the GTE
 * divide overflows) gets a clamped SX/SY, so:
 *   - the world renderer drops a polygon whose vertices are all flagged off screen (|SX| > the per-call bound, either
 *     side): a floor or wall running past the camera, with corners behind it, vanishes and leaves a hole;
 *   - polygons that are kept reach the GPU with clamped corners: stretched wedges and strips beside the camera;
 *   - the facing test (NCLIP on the clamped corners) can throw a front face away, and big near polygons are cut into
 *     pieces from clamped screen midpoints that do not meet.
 * This mod keeps such polygons, decides their facing from the true 3D corners, keeps them whole, and makes sure every
 * corner's packet word carries its homogeneous projection, so the runtime near clip (psx_mod_set_near_clip) clips them
 * against the camera plane on the OpenGL renderer. Render-only: it changes only registers and packet data on the
 * world drawing path; with SF1_NEAR_CLIP=0 every hook returns before touching anything.
 *
 * World renderer (boot EXE). It transforms each cell's vertices once (RTPT at 0x800D4828, sources 8 bytes each at
 * t0 = s2, 0x800D47E4) into 12-byte records at t2 = v1 (0x800D47EC): +0 SXY (swc2, unpacked, GTE saturation
 * -1024..1023), +4 SZ | 0x10000 when |SX| > [0x1F8003A0].lo (0x800D4858..), +8 colour. Polygons index records by byte
 * offset: t0/t1/t2 (and t9 for a quad, t8 < 0) at 0x800D4B74..4B80, so the source of record ptr is
 * s2 + (ptr - v1) / 12 * 8.
 *   0x800D4BAC bltz t3 (0560005A)   flag sum (sll 13): every vertex flagged -> polygon dropped, on either side.
 *                                   polygon(): project the corners, clear t3 when one is nearer than H/2.
 *   0x800D4C4C bltz t7 (05E0023C)   facing on NCLIP's MAC0 (mfc2 at 0x800D4C44); back faces go to 0x800D5540. Its delay
 *                                   slot is `ori t6`, so the branch itself is hooked. SF1's text is not self-patched
 *                                   (phase 1: 0 diverged pages); the hook still counts polygons drawn while the word is
 *                                   anything else ("bgez", as in SF2).
 *   0x800D4D04 / 0x800D4E34 / 0x800D4E64 sw s3,0(t0) (AD130000)   triangle / quad links. SXY at s3+8/+0x14/+0x20
 *                                   (+0x2C, the quad's 4th). link() counts records that reached the words ("native")
 *                                   and attaches its own projection to words without one.
 *   No quad-half test: SF2's second NCLIP after the quad link (0x8001EA68..EB18, 47 instructions) does not exist in SF1,
 *                                   so a quad keeps its four corners in order (poly_order stays identity).
 *   0x800D4F68 jal 0x800D5824 (0C035609)  size test; a polygon that passes is queued and subdivided later (packet
 *                                   s3-0x34, or s3-0x28 for a triangle; 0x800D4FA4).
 *   0x800D4F70 beq v0,zero (10400003), 0x800D4F98 beq v0,zero (1040FF60)  v0 != 0 queues the polygon for subdivision
 *                                   from clamped midpoints: keep a near polygon whole (v0 = 0).
 * Subdividers (boot EXE): quad 0x800D5B50 links 0x800D663C/0x800D66E4/0x800D678C/0x800D683C, triangle 0x800D7110
 * links 0x800D74AC/0x800D7554 (sw s3,0(a1), ACB30000): source packet a0 (emptied by sb zero,3(a0) at 0x800D5BC4), new
 * sub-quad s3, SF2's layout. Place each new corner by its texture coordinates on the source and attach the weighted mix
 * of the source's records.
 * Object renderer 0x800CF0E4: 0x800CF334 andi at,t7,0x20 (31E10020), after the three SXY swc2 to s3+8/+0x14/+0x20;
 * V0..V2 still in GTE data 0-5 (RTPT at 0x800CF248).
 *
 * A corner counts as clamped when its SXY is saturated, when it is nearer than H/2, or when its view x/y lies outside
 * IR1/IR2's 16-bit range: RTPT clamps IR before the divide, so such a corner stops at |SX| = H * 0x7FFF / SZ. Only
 * clamped polygons get their facing changed; the others keep the game's own NCLIP.
 *
 * SF1 builds without the PGXP hook flavour, so the GTE's own records do not reach the packet words through the
 * swc2/lwc2/swc2 reloads; link() and size_test() attach every corner's projection instead. psx_mod_set_near_clip arms
 * PGXP projection tracking on its own; geometry and texture correction stay off.
 * Switches: SF1_NEAR_CLIP=0 off; SF1_SUBDIV_PLACE=0, SF1_SUBDIV_PARTIAL=0, SF1_SUBDIV_PLACE_MAX=<px> as in SF2/SF3;
 * SF1_SUBDIV_WHOLE=0 (mod_cmd "w0") splits polygons with no corner near the camera, as the game does;
 * SF1_SUBDIV_WHOLE_CLAMPED=0 (mod_cmd "c0") splits those with a corner clamped past the screen edge.
 * Debug server: mod_cmd sf1_near "" (state and counters), "0"/"1" (off/on), "z" (zero counters), "p0/p1", "r0/r1",
 * "m<px>", "b<N>" (test runs: pause the host at vblank N); A/B switches "k0", "f0", "n0", "q0" (below). */
/* The engine code is shared with the other Syphon Filter ports (port-common/sf-engine/sf_near_clip.c, MIT); this file
 * holds SF1's sites, registers and layouts, with the notes that name SF1 addresses.
 *   polygon    The polygon being drawn is set at 0x800D4BAC: t3 = (sum of the corners' +4 words, a triangle adding
 *              0x10000) << 13; negative when every corner is flagged off screen.
 *   facing     0x800D4C4C bltz t7: t7 = NCLIP's MAC0 on the clamped corners.
 *   halves     none: SF1 has no quad-half test, so the corner in each packet slot stays the identity.
 *   size_test  0x800D4F68 jal 0x800D5824: source a0 = s3-0x34, or s3-0x28 for a triangle. mfhi t7 at 0x800D4F64: s3
 *              after a triangle (mthi s3, 0x800D4D0C), 0 after a quad (mthi zero, 0x800D4EF8).
 *   no_split   0x800D4F70 / 0x800D4F98 (beq v0,zero). One only far past the screen edge is still split (SF3: whole,
 *              the long Tokyo corridor painting flashed dark). Kept whole when geometry correction is on: SF1 SUBWAY,
 *              the wall by the first door; SF2 GULAG tiles; SF3 Tokyo corridor. The cutters (quad 0x800D5B50, triangle
 *              0x800D7110) run no GTE command: they only halve SXY, UV and colour, so a whole polygon loses nothing. A
 *              polygon with a clamped corner is kept whole too (whole_clamped): in SF3 that once made the Tokyo
 *              corridor painting flash dark, which SF1 has not shown. Split, a clamped polygon's pieces do not meet:
 *              slabs of the window wall beside the camera in the SUBWAY start alley (user recording 2026-12-16, two
 *              game frames each); kept whole, the user's playtest showed none.
 *   object     Object renderer (0x800CF0E4): RTPT at 0x800CF248, SXY0-2 stored to s3+8/+0x14/+0x20, V0-V2 still in
 *              GTE data 0-5 at 0x800CF334.
 *   subs       Subdivision (quad 0x800D5B50 and triangle 0x800D7110, recursive): source packet a0, emptied by
 *              sb zero,3(a0) at 0x800D5BC4.
 *   scene      a Smooth Motion scene hook at the same sub-quad store can ask sf1_subdiv_corner_placed (sf1_scene.c
 *              does). */
#include "cpu_state.h"
#include "mod_plugins.h"
#include "sf_near_clip.h"
#include <stdint.h>

void sf1_scene_sub_source(uint32_t packet, unsigned n, const uint8_t order[4]); /* sf1_scene.c */

static const sf_near_clip_config k_sf1_near_clip = {
    .id = "sf1.near-clip",
    .tag = "sf1",
    .package = "sf1.enhancement.near-clip 1.0",
    .command = "sf1_near",
    .env_near_clip = "SF1_NEAR_CLIP",
    .env_whole = "SF1_SUBDIV_WHOLE",
    .env_whole_clamped = "SF1_SUBDIV_WHOLE_CLAMPED",
    .env_place = "SF1_SUBDIV_PLACE",
    .env_partial = "SF1_SUBDIV_PARTIAL",
    .env_place_max = "SF1_SUBDIV_PLACE_MAX",
    .env_debug = "SF1_NEAR_DEBUG",
    .polygon = {0x800D4BACu, 0x0560005Au},   /* bltz t3 (flag-sum drop) */
    .facing = {0x800D4C4Cu, 0x05E0023Cu},    /* bltz t7 (NCLIP facing) */
    .links = {{0x800D4D04u, 0xAD130000u}, {0x800D4E34u, 0xAD130000u}, {0x800D4E64u, 0xAD130000u}}, /* sw s3,0(t0) */
    .halves = {0, 0},                        /* no quad-half test in SF1 */
    .size_test = {0x800D4F68u, 0x0C035609u}, /* jal 0x800D5824 */
    .no_split = {{0x800D4F70u, 0x10400003u}, {0x800D4F98u, 0x1040FF60u}}, /* beq v0,zero */
    .object_tri = {0x800CF334u, 0x31E10020u}, /* andi at,t7,0x20 */
    .subs = {{0x800D663Cu, 0xACB30000u}, {0x800D66E4u, 0xACB30000u}, {0x800D678Cu, 0xACB30000u},
             {0x800D683Cu, 0xACB30000u}, {0x800D74ACu, 0xACB30000u}, {0x800D7554u, 0xACB30000u}}, /* sw s3,0(a1) */
    .tri_subdivider = 0x800D7110u,
    .reg_records = 3,                /* v1 (t2 = v1 at 0x800D47EC) */
    .reg_sources = 18,               /* s2 (t0 = s2 at 0x800D47E4) */
    .reg_corner = {8, 9, 10, 25},    /* t0 t1 t2 t9 (0x800D4B74..4B80) */
    .reg_quad = 24,                  /* t8 */
    .reg_flags = 11,                 /* t3 */
    .reg_mac0 = 15,                  /* t7 */
    .reg_packet = 19,                /* s3 */
    .reg_half = {7, 8},              /* unused: no quad-half test */
    .reg_tri_after = 15,             /* t7 (mfhi) */
    .reg_split = 2,                  /* v0 */
    .reg_sub_src = 4,                /* a0 */
    .record_size = 12,               /* +0 SXY, +4 SZ | 0x10000 when |SX| > [0x1F8003A0].lo, +8 colour */
    .record_sz = 4,
    .source_size = 8,                /* VXY, VZ (lwc2 pairs at 0x800D4804..4818) */
    .source_xyz = {0, 2, 4},
    .packet_xy = {0x08, 0x14, 0x20, 0x2C},
    .packet_uv = {0x0C, 0x18, 0x24, 0x30},
    .packet_code = 4,
    .source_back = {0x28, 0x34},
    .sub_source = sf1_scene_sub_source,
};

/* For a Smooth Motion scene module, at the same sub-quad link (pc): was corner i of sub-quad s3 placed at its
 * projection? It is drawn there then, so the in-betweens take the corner's homogeneous mix too. */
int sf1_subdiv_corner_placed(struct CPUState* cpu, uint32_t pc, int i) {
    return sf_near_clip_corner_placed(cpu, pc, i);
}

PSX_MOD_CONSTRUCTOR(sf1_register_near_clip) {
    sf_near_clip_register(&k_sf1_near_clip);
}
