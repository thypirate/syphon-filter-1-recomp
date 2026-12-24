/* Syphon Filter 1: characters drawn with the same sub-pixel geometry correction as the world, without holes.
 *
 * Port of Syphon Filter 2's sf2_character_geometry.c (itself from SF3's sf3_character_geometry.c; same Eidetic engine).
 * Every site was found in SF1 by instruction pattern and each hook is registered on its exact instruction word.
 * The character renderers A (0x800D1BE0) and its Gouraud twin B (0x800D2424) transform each rigid body part, then
 * build triangles from the transformed vertices and cull back faces with NCLIP on the integer screen positions.
 * Under geometry correction a thin triangle that is edge-on on the PS1 grid can face the camera at its exact
 * position: the game culls it, its neighbours are drawn at their exact positions, and a ~1 px hole opens (face
 * plates that do not stick to the head). SF2 and SF3 fix that with precise culling (NCLIP on the exact positions),
 * which this package requests from the runtime at activation, plus the PGXP vertex weld, and keep characters fully
 * corrected ("corrected").
 * SF1 (owner, 2026-12-15; SUBWAY intro cutscene, Logan running toward the camera): with the world corrected, his
 * face plate (about 10 native pixels wide) drawn at exact positions moves by up to a pixel against the hair and
 * the collar. O: every face vertex's exact position is within 1 px of its integer word and the in-between pairing
 * matches, so it is not a wrong PGXP value; precise culling + weld + depth change only ~200 pixels of the frame.
 * Face box (4x capture, mean abs difference against PGXP off, frames +565/+580 of the cutscene save): corrected
 * 16.7/14.4, anchored 17.8/13.4, original 5.3/7.2 (original's rest is the world's correction). Original keeps the
 * PS1 face but steps a pixel at a time, which at 1440p reads as a wobbling face; a weld of the corners the PS1 puts
 * on one pixel changed nothing measurable (16.7). The owner compared original, anchored and corrected side by side
 * and chose corrected, the SF2/SF3 default.
 *
 * The other modes act on every vertex the character renderers store into a packet (swc2 SXY0..2), right after
 * each store (hook PC = the instruction after the swc2; words read from SF1's EXE):
 *   A: 0x800D2050/205C/2068 -> s4+0x08/0x14/0x20      0x800D2100/2108/2110 -> s4+0x08/0x10/0x18
 *      0x800D2158 (flat)    -> s4+0x08/0x0C/0x10
 *   B: 0x800D2784/278C/2794 -> s4+0x08/0x10/0x18      0x800D283C (flat)    -> s4+0x08/0x0C/0x10
 * "original" snaps each one back onto the PS1 pixel while keeping its GTE depth (exact PS1 shape, perspective-
 * correct textures); "anchored" and "smooth" are experimental variants (below).
 * The launcher's Mods > Character Geometry > "mode" option picks corrected / original / anchored / smooth; its
 * "weld" option switches the PGXP vertex weld (gpu.h). Both can change on a running game. For test runs
 * SF1_CHAR_GEOMETRY (corrected / original / anchor / smooth) and SF1_CHAR_PGXP=1 (corrected) override the mode,
 * SF1_CHAR_EXPAND the smooth growth, SF1_CHAR_DEPTH=0/1 the character depth test, PSX_PGXP_WELD the weld and
 * PSX_PGXP_CULLING the culling. Inert without geometry correction.
 *
 * The code is shared by SF1, SF2 and SF3: port-common/sf-engine/sf_character_geometry.c. This file holds SF1's
 * values: hook sites, registers, packet offsets and names. */
#include "mod_plugins.h"
#include "sf_character_geometry.h"

/* Objects carried by a character (a held gun) are not part of its model: the object renderer (SF1 0x800CF0E4, SF2 0x800188E0, SF3 0x80018D28) draws
 * them (instance in the caller's register: $s4 in SF2/SF3, $s1 in SF1 (its only caller 0x800CED24 reads the instance
 * from $s1; observed 2026-12-15 by the camera-collision port: holders seen at [s1+0x18], never at [s4+0x18]); its +0x18
 * = the character it is attached to, 0 for a free object; the object
 * loop (SF3 0x800119C8) gives such objects their own distance limit). With the depth test on, their triangles (one
 * RTPT each, SXY stored to s3+8/+0x14/+0x20, all stored by 0x800CF334 in SF1, 0x80018BA0 in SF2, 0x80018FE8 in SF3) are marked too, so the gun sorts against the
 * body holding it. Free objects (crates, doors, pickups) keep the PS1 order. SF1's and SF2's object renderers have
 * the same entry word and triangle-store word as SF3's (I: the +0x18 holder field is the same). Observed in SF3 2026-12-05 (fntrace, Kabul and
 * Mine savestates): Lian's pistol and each henchman's gun are built here after all characters, with the owner's
 * ordering table (same a2 as the owner's FUN_800199d0 call); a pistol is 10 triangles whose 30 vertices all carry
 * GTE depth and get marked. In the GPU's draw order (pgxp_tri_ring, Australia scientist, 2026-12-06) the gun's
 * triangles land interleaved with the body's, i.e. sorted per triangle like the body, not as one unit. Without the
 * marks the character-only test could not sort a gun against the body holding it. */
static const sf_character_geometry_site k_sites[] = {
    {0x800D1BE0u, 0x27BDFFB0u, SF_CG_ANCHOR, 0}, /* draw entry A */
    {0x800D2424u, 0x27BDFFB0u, SF_CG_ANCHOR, 0}, /* draw entry B */
    {0x800D2050u, 0xAE88000Cu, SF_CG_VERTEX, 0}, /* sw $t0,0xc($s4)  */
    {0x800D205Cu, 0xAE890018u, SF_CG_VERTEX, 1}, /* sw $t1,0x18($s4) */
    {0x800D2068u, 0xA68A0024u, SF_CG_VERTEX, 2}, /* sh $t2,0x24($s4) */
    {0x800D2100u, 0xAE88000Cu, SF_CG_VERTEX, 3}, /* sw $t0,0xc($s4)  */
    {0x800D2108u, 0xAE890014u, SF_CG_VERTEX, 4}, /* sw $t1,0x14($s4) */
    {0x800D2110u, 0xA68A001Cu, SF_CG_VERTEX, 5}, /* sh $t2,0x1c($s4) */
    {0x800D2158u, 0xADF40000u, SF_CG_FLAT, 0}, /* sw $s4,0($t7)    */
    {0x800D2784u, 0xAE88000Cu, SF_CG_VERTEX, 3}, /* sw $t0,0xc($s4)  */
    {0x800D278Cu, 0xAE890014u, SF_CG_VERTEX, 4}, /* sw $t1,0x14($s4) */
    {0x800D2794u, 0xA68A001Cu, SF_CG_VERTEX, 5}, /* sh $t2,0x1c($s4) */
    {0x800D283Cu, 0xAE980014u, SF_CG_FLAT, 0}, /* sw $t8,0x14($s4) */
    {0x800CF0E4u, 0x27BDFF94u, SF_CG_OBJECT_ENTRY, 0}, /* object renderer entry */
    {0x800CF334u, 0x31E10020u, SF_CG_OBJECT_TRI, 0}, /* andi $at,$t7,0x20 */
};

static const sf_character_geometry_config k_sf1_character_geometry = {
    .id = "sf1.character-geometry",
    .command = "sf1_char",
    .log_tag = "sf1",
    .package_text = "sf1.enhancement.character-geometry 1.0",
    .env_pgxp = "SF1_CHAR_PGXP",
    .env_geometry = "SF1_CHAR_GEOMETRY",
    .env_expand = "SF1_CHAR_EXPAND",
    .env_depth = "SF1_CHAR_DEPTH",
    .weld_default_on = 1,
    .packet_reg = 20,                                   /* $s4: the packet being built */
    .vertex_offsets = {0x08, 0x14, 0x20, 0x08, 0x10, 0x18}, /* A layout, then B layout (s4+...) */
    .flat_offsets = {0x08, 0x0C, 0x10},                 /* flat layout */
    .object_instance_reg = 17,                           /* $s1 in SF1 */
    .object_holder_offset = 0x18,                       /* instance +0x18: the character holding it */
    .object_packet_reg = 19,                            /* $s3 */
    .object_vertex_offsets = {0x08, 0x14, 0x20},
    .sites = k_sites,
    .site_count = sizeof k_sites / sizeof k_sites[0],
};

PSX_MOD_CONSTRUCTOR(sf1_register_character_geometry) { sf_character_geometry_register(&k_sf1_character_geometry); }
