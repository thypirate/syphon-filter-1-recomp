/* Syphon Filter 1: camera wall collision (port of Syphon Filter 2's sf2_camera_collision.c, itself SF3's final
 * behaviour: exact crossings, renderer faces near the camera, objects but not carried ones, easing that follows the
 * game's walk bob, pacing in even steps, prediction expiry, no in-out reversals, Steady option).
 *
 * The game's follow camera passes through walls. This keeps the eye the renderer uses in front of the walls between
 * the camera's target and the eye. Only that eye is moved, after the game has finished its camera update for the
 * frame; SF1_CAMERA_COLLISION=0 makes every hook return before touching anything.
 *
 * SF1 sites (found by instruction pattern and by write traces in SUBWAY, 2026-12-15; SF2 equivalent in brackets):
 *   0x8001FCA0 jal 0x80022120 (0C008848)  in the camera update 0x8001FB0C, s0 = camera controller, s1 = [[s0]] = the
 *                                          camera transform. 0x800DC8AC has placed the eye (s0+0x1BC), 0x800DD0DC
 *                                          has aimed the rotation at the target (s0+0x444, int32, game y up
 *                                          positive), and the shake pass 0x8001F1B8 has just written the final
 *                                          render-space eye at transform +0x14 (y negated) when [+0x20] is 0. The
 *                                          frame's render node 0x8012D698 copies the transform [[[gp+0x11C]]] at
 *                                          0x800C9F08 and builds the world-screen matrix from it, so moving the eye
 *                                          along target->eye here keeps the aim. The game places the eye afresh
 *                                          every frame, so nothing feeds back. [SF2 0x80034CA4, gp+0x96C]
 *                                          (Not 0x80076C58: that camera update runs once a frame for other views,
 *                                          cycling through other eyes, and is never drawn; a forced pull-in there
 *                                          left the drawn eye unchanged.)
 *   0x800D39D8 addiu sp,-0x24 (27BDFFDC)   world chunk matrix load: 0x80130CD8 then holds the drawn world-screen
 *                                          matrix (rows scaled by the projection); its inverse turns the renderers'
 *                                          view-space vertices back into world space.
 *   0x800D4BAC bltz t3 (0560005A)          every world polygon, the same 12-byte records at v1 from 8-byte sources at
 *                                          s2 as SF2 (t0/t1/t2, t9 for a quad when t8 < 0) [0x8001E60C]. SF1's world
 *                                          is drawn in chunks with their own rotation and origin (0x800D39D8 loads
 *                                          M * chunk rotation and M * origin + T), so the vertices are chunk-local:
 *                                          world = M^-1 (GTE matrix * local + GTE translation - T).
 *   0x800CF0E4 addiu sp,-0x6C (27BDFF94)   object renderer entry; the caller's s1 = instance (0x800CED08 reads
 *                                          [s1+0xA]), its +0x18 = the character carrying it (observed: s1 has holders,
 *                                          s4 never, SUBWAY 2026-12-15).
 *   0x800CF334 andi at,t7,0x20 (31E10020) object triangle (local V0..V2 still in GTE data 0-5) [0x80018BA0].
 * SF1 has no actor collision list call or follow object like SF2's: the faces all come from the renderers. The
 * camera only runs while the HUD is on screen (HUD position word 0x8011BC98 is 0x04000400 through briefings and
 * in-engine cutscenes), so cutscene cameras keep their framing.
 * Comments below that name places (Kabul, Tokyo, the men's room, the sewer, slot numbers) are SF3's and SF2's
 * evidence for each rule; the tuning constants (distances, margins, rates) are theirs, unchanged; the addresses are
 * SF1's.
 * Debug server: mod_cmd sf1_camera "" (state), "0"/"1"/"2" (off/on/measure only), "l" (last updates), "v" (pivot,
 * eye, drawn eye), "m", "s"+"f<n>" (face snapshot), "t0"/"t1" (Steady), "p<units>" (pacing),
 * "k<units>" (nearest distance). */
#include "cpu_state.h"
#include "mod_plugins.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define VIEW_GP 0x11Cu          /* gp offset of the pointer to the camera controller, whose [0] points at the camera transform */
#define VIEW_MATRIX 0x80130CD8u /* world-screen matrix: rotation int16 3x3 (rows scaled), translation int32 at +0x14 */
#define HUD_POS 0x8011BC98u     /* 0x04000400 while the HUD is hidden (briefings, in-engine cutscenes) */
#define HUD_HIDDEN 0x04000400u
#define ID "sf1.camera-collision"

static int enabled;
static uint32_t runs, hits;
static double fraction = 1.0, shown = -1;
static int settle;

/* Near-plane clearance the camera keeps from real faces (edges included, so a
 * building corner is only as wide as it is). A wall the player stands closer
 * to than that is tolerated at 90% of the player's own distance: pulling the
 * camera onto the player's head for a wall beside them was the sewer
 * regression. Floors and ceilings only count for a real crossing. Earlier
 * versions extended walls past their listed faces, which made the camera snap
 * in at building corners; the renderer faces now cover the camera segment. */
#define MARGIN 40.0
#define EASE_OUT 24.0     /* units per update back out */
#define SETTLE_UPDATES 4  /* updates (0.2 s) before easing back out */
#define LOOKAHEAD2 4.0    /* updates (0.2 s): anticipate, so a wall arrives as an ease, not a snap */
#define EASE_IN2 40.0
#define OUT_RATE 6.0      /* units per update: the game camera is pulling out (its walk bob is +-5) */
#define STEADY_OUT 8.0    /* steady camera: at most this many units per update back out (160/s) */
#define STEADY_IN 15.0    /* and in, unless a wall makes it (300/s) */
#define STEADY_HOLD 20    /* updates (1 s) after a wall pull before easing back out */
#define STEADY_AHEAD 8.0  /* updates (0.4 s) of look-ahead for a coming wall */
#define STEADY_EASE 20.0  /* units per update towards it */
/* Pacing. The hard clamp below ("never behind a wall") jumps whenever a wall arrives faster than the easing
 * expected it: walking into a stall of the Washington men's room, the stall front beside the door swept into the
 * ray and the view jumped 84 units in one update; Smooth Motion's in-betweens drew that jump across the near
 * partition and a urinal flashed through it for two frames. So the wall limit is also predicted 1..PACE_STEPS
 * updates ahead (pivot and eye extrapolated, as for the look-ahead). Each prediction is remembered for
 * PACE_MEMORY updates past its due update unless a newer prediction for that update replaces it (one update's
 * prediction often misses while those before and after hit), and the view moves in early enough to reach every
 * remembered wall in even steps: within pace_rate per remaining update of it, or at the even rate it needs when
 * that is further. Only ever pulls in; the hard clamp is unchanged (the stall: max step 84 -> 44). Also with
 * Steady: its look-ahead eases in at most STEADY_EASE per update, so a wall swinging in fast still clamped it
 * 119-124 units in one update (Tokyo slot 8, men's room slot 1, turning right). */
#define PACE_STEPS 6
#define PACE_MEMORY 2
#define PACE_PLANS 32
/* Plans are predictions from the motion of the moment, and the game's camera often stops swinging right after:
 * Tokyo slot 8 turning left, two updates predicted walls of 54-94 three to six updates ahead, every later update
 * predicted none, and the remembered plans still pulled the view 328 -> 94 and held it there for six updates (the
 * real wall came at 134 five updates later). A single update that predicts no wall nearer than the view is common
 * in a real approach (the men's-room stall: the predictions return the next update and the wall comes), two in a
 * row are not: then every plan is forgotten. */
#define PACE_MISSES 2
static double pace_rate = 40.0; /* units per update; debug 'p<units>' (p0 = off), env SF1_CAMERA_PACE */
static struct {
    double wall;
    uint32_t due;
} plans[PACE_PLANS];
static unsigned plan_count, plan_misses;
/* Steady camera (launcher option, off by default): turning in a corridor, the game's own camera pulls in
 * whenever it swings towards a wall and springs back out right after, ~200 units every ~2 s, which reads as
 * the walls and floor shaking. Steady follows the game's distance at a limited rate (in STEADY_IN, out
 * STEADY_OUT per update, after holding STEADY_HOLD updates once a wall pulled it in), so it can stay further out
 * than the game's camera where the extended ray is clear; a wall still clamps it at once. See apply_camera. */
static int steady;
#define SF_CAMERA_STEADY_ENV "SF1_STEADY_CAMERA"
#include "sf_camera_collision.h"
/* From SF2 (SF3 has no such floor): the camera never comes nearer the follow pivot (the player's head) than this,
 * unless the game's own camera already is. With SF3's rules alone, backing into a wall or standing against a tree
 * pulled the view to 0-24 units from the pivot: inside the player's head, the player not drawn at all (SF2
 * measure-only sweep, 2026-12-11: AIRBASE, AIRBASEX tree, CHINBOSS, DISCO, GULAG, GULAG2, HWAY, LABS1, SLUMS2, TRAIN,
 * TRAIN2). At ~40 units the back of the head fills the middle of the screen; nearer, the near plane cuts it away. There
 * the wall is nearer the player than any camera position outside the head, so the view eases to this floor instead of
 * snapping to the wall (it stays behind such a wall, as the original camera was; see `unclearable` in apply_camera).
 * Debug 'k<units>' (k0 = SF3 behaviour), env SF1_CAMERA_MIN. */
static double min_dist = 48.0;
/* World-screen matrix of the frame (snapshot after 0x800CD35C builds it): view = M * world / 4096 + T. Its inverse
 * turns any renderer's view-space vertex back into the camera's world space, whatever chunk or object matrix the
 * GTE held (SF1's world chunks carry their own rotation, so the GTE matrix is not the camera's as in SF2). */
static double cam_m[9], cam_inv[9], cam_t[3];
static int cam_valid;
static uint32_t object_faces, world_faces, bad_records;
/* 0x800D39D8: the world renderer loads the camera's world-screen matrix (rows scaled by the projection) for a
 * chunk: the matrix the frame is drawn with. Its inverse serves every face of the frame. */
static Vec drawn_eye;
static void world_matrix(struct CPUState* cpu, uint32_t pc) {
    (void)cpu;
    (void)pc;
    if (!enabled)
        return;
    uint32_t w[8];
    for (int i = 0; i < 8; i++)
        w[i] = psx_mod_read_word(VIEW_MATRIX + 4u * (uint32_t)i);
    const double m[9] = {lo16(w[0]), hi16(w[0]), lo16(w[1]), hi16(w[1]), lo16(w[2]), hi16(w[2]),
                         lo16(w[3]), hi16(w[3]), lo16(w[4])};
    const double det = m[0] * (m[4] * m[8] - m[5] * m[7]) - m[1] * (m[3] * m[8] - m[5] * m[6]) +
                       m[2] * (m[3] * m[7] - m[4] * m[6]);
    if (fabs(det) < 1e3)
        return;
    const double k = 4096.0 / det, t[3] = {(int32_t)w[5], (int32_t)w[6], (int32_t)w[7]};
    const double inv[9] = {(m[4] * m[8] - m[5] * m[7]) * k, (m[2] * m[7] - m[1] * m[8]) * k, (m[1] * m[5] - m[2] * m[4]) * k,
                           (m[5] * m[6] - m[3] * m[8]) * k, (m[0] * m[8] - m[2] * m[6]) * k, (m[2] * m[3] - m[0] * m[5]) * k,
                           (m[3] * m[7] - m[4] * m[6]) * k, (m[1] * m[6] - m[0] * m[7]) * k, (m[0] * m[4] - m[1] * m[3]) * k};
    drawn_eye = (Vec){-(inv[0] * t[0] + inv[1] * t[1] + inv[2] * t[2]), -(inv[3] * t[0] + inv[4] * t[1] + inv[5] * t[2]),
                      -(inv[6] * t[0] + inv[7] * t[1] + inv[8] * t[2])};
    memcpy(cam_m, m, sizeof m);
    memcpy(cam_inv, inv, sizeof inv);
    memcpy(cam_t, t, sizeof t);
    cam_valid = 1;
}
/* A vertex as the GTE transforms it (matrix c0-c4, translation c5-c7) back into world space. */
static Vec gte_to_world(const uint32_t* c, double x, double y, double z) {
    const double r[9] = {lo16(c[0]), hi16(c[0]), lo16(c[1]), hi16(c[1]), lo16(c[2]), hi16(c[2]),
                         lo16(c[3]), hi16(c[3]), lo16(c[4])};
    const double v[3] = {(r[0] * x + r[1] * y + r[2] * z) / 4096 + (int32_t)c[5] - cam_t[0],
                         (r[3] * x + r[4] * y + r[5] * z) / 4096 + (int32_t)c[6] - cam_t[1],
                         (r[6] * x + r[7] * y + r[8] * z) / 4096 + (int32_t)c[7] - cam_t[2]};
    return (Vec){cam_inv[0] * v[0] + cam_inv[1] * v[1] + cam_inv[2] * v[2],
                 cam_inv[3] * v[0] + cam_inv[4] * v[1] + cam_inv[5] * v[2],
                 cam_inv[6] * v[0] + cam_inv[7] * v[1] + cam_inv[8] * v[2]};
}
static uint32_t face_key(Vec v) {
    return (uint32_t)((int32_t)lround(v.x) >> 2) * 73856093u ^ (uint32_t)((int32_t)lround(v.y) >> 2) * 19349663u ^
           (uint32_t)((int32_t)lround(v.z) >> 2) * 83492791u;
}
/* Every world polygon passes 0x800D4BAC after its vertices are transformed and before any culling, polygons off
 * screen included. The faces are cached (see sf_camera_collision.h), keyed by their world position.
 *
 * 0x800D4BAC: t0/t1/t2 (and t9 for a quad, t8 = [v1+0x3B0] < 0) point at 12-byte records from v1; their sources
 * are 8 bytes each from s2 (as in sf1_near_clip.c). The source vertex is chunk-local; the GTE holds the chunk's
 * matrix and translation (see the header). Keys are the world position, so a chunk drawn again keeps its slots. */
static void render_face(struct CPUState* cpu, uint32_t pc) {
    (void)pc;
    if (!enabled || !box_valid || !cam_valid)
        return;
    const uint32_t v1 = cpu->gpr[3], s2 = cpu->gpr[18];
    const uint32_t ptr[4] = {cpu->gpr[8], cpu->gpr[9], cpu->gpr[10], cpu->gpr[25]};
    WallFace f;
    f.count = (int32_t)cpu->gpr[24] < 0 ? 4 : 3;
    for (unsigned j = 0; j < f.count; j++) {
        if (ptr[j] < v1 || (ptr[j] - v1) % 12u) {
            bad_records++;
            return; /* not a record of this chunk */
        }
        const Vec l = read_vertex(s2 + (ptr[j] - v1) / 12u * 8u);
        f.vertices[j] = gte_to_world(cpu->gte_ctrl, l.x, l.y, l.z);
    }
    world_faces++;
    cache_add(&f, face_key(f.vertices[0]), face_key(f.vertices[1]), face_key(f.vertices[2]), 0);
}

/* Object renderer (scenery objects: crates, doors, props, and the guns characters carry). Its triangle store at
 * 0x800CF334 still has the triangle's local vertices in GTE data 0-5 and the object's matrix in the GTE control
 * registers. Carried objects (the instance's +0x18 = the character holding it, see sf1_character_geometry.c) are
 * not scenery: a rifle cached beside the pivot pulled SF2's camera into the body for a second. */
static int attached_object; /* the object being drawn is carried by a character */
static void object_begin(struct CPUState* cpu, uint32_t pc) {
    (void)pc;
    const uint32_t instance = cpu->gpr[17];
    attached_object = ram(instance, 0x1c) && psx_mod_read_word(instance + 0x18) != 0;
}
static void object_face(struct CPUState* cpu, uint32_t pc) {
    (void)pc;
    if (!enabled || !box_valid || !cam_valid || attached_object)
        return;
    const uint32_t* d = cpu->gte_data;
    WallFace f;
    f.count = 3;
    for (unsigned j = 0; j < 3; j++)
        f.vertices[j] = gte_to_world(cpu->gte_ctrl, lo16(d[2 * j]), hi16(d[2 * j]), lo16(d[2 * j + 1]));
    /* Skip the followed character's own polygons (they surround the pivot). */
    for (unsigned j = 0; j < 3; j++) {
        Vec dv = sub(f.vertices[j], follow_pivot);
        if (dot(dv, dv) < 160.0 * 160.0)
            return;
    }
    object_faces++;
    cache_add(&f, face_key(f.vertices[0]), face_key(f.vertices[1]), face_key(f.vertices[2]), 1);
}

/* The cached renderer faces near the pivot, for this update (SF1 has no actor list: ACTOR_FACES only sizes the array
 * as in SF2). */
static void gather_faces(void) {
    face_count = 0;
    for (unsigned i = 0; i < CACHE_SLOTS && face_count < ACTOR_FACES + SCENE_FACES; i++) {
        if (!cache_live(&cache[i]))
            continue;
        const WallFace* f = &cache[i].face;
        Vec lo = f->vertices[0], hi = lo;
        for (unsigned j = 1; j < f->count; j++) {
            Vec v = f->vertices[j];
            lo = (Vec){fmin(lo.x, v.x), fmin(lo.y, v.y), fmin(lo.z, v.z)};
            hi = (Vec){fmax(hi.x, v.x), fmax(hi.y, v.y), fmax(hi.z, v.z)};
        }
        /* Near the pivot: within one camera distance plus a margin. */
        const double r = 1000;
        if (hi.x < follow_pivot.x - r || lo.x > follow_pivot.x + r || hi.y < follow_pivot.y - r ||
            lo.y > follow_pivot.y + r || hi.z < follow_pivot.z - r || lo.z > follow_pivot.z + r)
            continue;
        faces[face_count++] = *f;
    }
}

/* Last camera updates for the debug command: ray length, hard wall limit and
 * the distance shown, in game units (tuning the smoothing needs the sequence). */
typedef struct {
    uint32_t run;
    int len, limit, shown, ahead, pred[PACE_STEPS], pace, pivot[3], eye[3];
    int drawn[3]; /* the eye the previous frame was drawn from */
} Trace;
static Trace trace[16];
/* Debug snapshot of one update's faces, pivot and eye ('s' requests, 'f' reads). */
static WallFace snap_faces[ACTOR_FACES + SCENE_FACES];
static unsigned snap_count;
static Vec snap_pivot, snap_eye;
static volatile int snap_request;
static void apply_camera(struct CPUState* cpu, uint32_t pc) {
    (void)pc;
    /* 0x8001FCA0, in the camera update 0x8001FB0C (s0 = camera controller, s1 = [[s0]] = the camera transform): the
     * shake pass 0x8001F1B8 has written the final render-space eye at camera +0x14, and the render node copies it
     * from [[[gp+0x11C]]] when the frame is drawn (0x800C9F08). */
    if (!enabled)
        return;
    const uint32_t ctl = cpu->gpr[16], camera = cpu->gpr[17];
    (void)ctl;
    uint32_t view = psx_mod_read_word(cpu->gpr[28] + VIEW_GP);
    if (ram(view, 4))
        view = psx_mod_read_word(view);
    if (!ram(ctl, 0x130) || !ram(camera, 0x24) || !ram(view, 4) || psx_mod_read_word(view) != camera ||
        psx_mod_read_word(camera + 0x20) || psx_mod_read_word(HUD_POS) == HUD_HIDDEN) {
        fraction = 1;
        shown = -1;
        box_valid = 0;
        return;
    }
    /* The followed point: Gabe's head, int32 x,y,z at s0+0x9C (game y up positive; a copy at s0+0x128). Not the
     * target the camera aims at (s0+0x444): that is a look-ahead point about as far beyond Gabe as the eye is behind
     * him (SUBWAY: eye 5128,2362,2852, Gabe 4780,2310,2825, target 4431,2256,2833), and pulling the eye towards it
     * passes him. Faces and the render eye use y negated. */
    follow_pivot = read_pos(ctl + 0x9C);
    follow_pivot.y = -follow_pivot.y;
    gather_faces();
    Vec eye = read_pos(camera + 0x14);
    Vec ray = sub(eye, follow_pivot);
    double len2 = dot(ray, ray);
    if (len2 < 32 * 32 || len2 > 1800 * 1800) {
        fraction = 1;
        shown = -1;
        box_valid = 0;
        return;
    }
    /* Region the renderer gathers faces from for the next update. A jump of the
     * pivot (savestate, level change, cutscene cut) drops the cached faces. */
    static Vec last_pivot;
    if (clear_request ||
        (box_valid && dot(sub(follow_pivot, last_pivot), sub(follow_pivot, last_pivot)) > 1500.0 * 1500.0)) {
        cache_clear();
        clear_request = 0;
    }
    last_pivot = follow_pivot;
    updates++;
    const double reach = REACH;
    box_lo = (Vec){fmin(follow_pivot.x, eye.x) - reach, fmin(follow_pivot.y, eye.y) - reach,
                   fmin(follow_pivot.z, eye.z) - reach};
    box_hi = (Vec){fmax(follow_pivot.x, eye.x) + reach, fmax(follow_pivot.y, eye.y) + reach,
                   fmax(follow_pivot.z, eye.z) + reach};
    box_valid = 1;
    const double len = sqrt(len2);
    const double limit = clear_limit_at(follow_pivot, ray, MARGIN);
    /* Where the view will be in LOOKAHEAD2 updates if it keeps moving: start
     * easing in now when a wall is coming, instead of jumping at it later. */
    static Vec prev_pivot, prev_eye;
    static int have_prev;
    double ahead = len, ahead_hit = 9999; /* ahead_hit: only when the predicted ray really meets a wall */
    double pred[PACE_STEPS + 1]; /* pacing: the wall limit predicted k updates ahead (9999: none) */
    for (int k = 0; k <= PACE_STEPS; k++)
        pred[k] = 9999;
    Vec p2 = follow_pivot, r2 = ray;
    int have_ahead = 0;
    /* shown < 0: the view was reset (load, cut, no camera for a while): the previous pivot and eye are stale,
     * so no prediction this update. */
    if (have_prev && shown >= 0 && dot(sub(follow_pivot, prev_pivot), sub(follow_pivot, prev_pivot)) < 200.0 * 200.0) {
        const double steps = LOOKAHEAD2;
        p2 = add(follow_pivot, scale(sub(follow_pivot, prev_pivot), steps));
        const Vec e2 = add(eye, scale(sub(eye, prev_eye), steps));
        r2 = sub(e2, p2);
        have_ahead = 1;
        const double f = clear_limit_at(p2, r2, MARGIN);
        ahead = f * sqrt(dot(r2, r2));
        if (f > 0.1 && f < 1 && ahead >= min_dist) /* near 0: the predicted pivot is inside scenery, not a wall behind it */
            ahead_hit = ahead;
        if (pace_rate > 0)
            for (int k = 1; k <= PACE_STEPS; k++) {
                if (k == (int)LOOKAHEAD2) {
                    pred[k] = ahead_hit;
                    continue;
                }
                const Vec pk = add(follow_pivot, scale(sub(follow_pivot, prev_pivot), k));
                const Vec rk = sub(add(eye, scale(sub(eye, prev_eye), k)), pk);
                const double fk = clear_limit_at(pk, rk, MARGIN);
                if (fk > 0.1 && fk < 1 && fk * sqrt(dot(rk, rk)) >= min_dist) /* as ahead_hit; and see unclearable below */
                    pred[k] = fk * sqrt(dot(rk, rk));
            }
    } else {
        plan_count = plan_misses = 0; /* the view jumped (or this is the first update): old predictions mean nothing */
    }
    prev_pivot = follow_pivot, prev_eye = eye, have_prev = 1;
    if (snap_request) {
        memcpy(snap_faces, faces, sizeof faces);
        snap_count = face_count;
        snap_pivot = follow_pivot;
        snap_eye = eye;
        snap_request = 0;
    }
    runs++;
    if (limit < 1)
        hits++;
    /* Distances in world units: the ray length changes as the game's own
     * camera moves, so a fraction would make the shown distance jump. */
    static double prev_len = -1;
    const double grow = prev_len < 0 ? 0 : len - prev_len; /* the game camera's own move this update */
    /* Last update showed the game's own distance (nothing pulled it in). */
    const int following = prev_len < 0 || shown < 0 || shown >= prev_len - 0.5;
    prev_len = len;
    /* SF2: a wall nearer the pivot than min_dist cannot be cleared: the camera would have to be inside the player's
     * head to be in front of it, and at min_dist it is still behind it. AIRBASEX, walking past a tree: the trunk
     * crossed the ray 0-14 units from the pivot, the view snapped 318 -> 48 in one update and the trunk still filled
     * the screen (sweep e3, 2026-12-12). Backing into a wall is the same. Such a wall only sets the min_dist floor
     * as the target and the view eases there (no hard clamp; it is behind that wall either way). Ignoring it instead
     * (keeping the game's camera) made in-out-in flicker where the game's camera swings out from a wall behind the
     * player: the wall became clearable at ~49 and pulled the view back in from 73 (AIRBASE, TRAIN, GULAG2, e4). The
     * predictions above skip such walls. */
    const int unclearable = min_dist > 0 && limit * len < min_dist;
    const double wall = unclearable ? fmin(len, min_dist) : limit * len;
    double target;
    const double before = shown;
    {
        /* The game's own camera pumps in and out by itself (turning in a
         * corridor swings it between ~350 and ~140 units every ~2 s); moving
         * against that, or standing still while it moves, is what reads as the
         * walls wobbling. So: anticipate a wall only when the predicted view
         * really meets one (the predicted ray length alone jitters with the
         * walk bob) and the game camera is not pulling back out, never hold
         * while it does, and when going back out move at least as fast as it
         * does, plus a catch-up. */
        target = wall;
        /* The look-ahead wall is also pacing's plan 4 updates ahead (pred[LOOKAHEAD2]), which moves in by even
         * steps that reach it when it is due. Easing towards it here at EASE_IN2 per update reached it about four
         * updates early and then sat there, nearer than any wall: Tokyo slot 8 turning left, 337 -> 119 while the
         * wall was still 238 out and came at 97-100 four updates later; Kabul/Tokyo turns showed the same slow
         * early pull-in with no wall near. So with pacing on, a predicted wall is pacing's job alone; without
         * pacing (p0) the look-ahead still eases in as before. */
        if (pace_rate <= 0 && ahead_hit < wall && grow < OUT_RATE)
            target = fmin(wall, fmax(ahead_hit, 0.5 * wall));
        if (shown < 0)
            shown = len;
        if (target < shown) {
            shown = fmax(target, shown - EASE_IN2);
            settle = 0;
        } else if (following) {
            /* Nothing was in the way: keep showing the game's camera as it is.
             * Holding here turned its walk bob (a few units out per update)
             * into a zoom stutter in step with the walk, most visible on the
             * floor. The hold below is only for coming back out from a wall. */
            shown = target;
        } else {
            if (grow > OUT_RATE)
                settle = SETTLE_UPDATES;
            if (++settle > SETTLE_UPDATES)
                shown = fmin(target, shown + fmax(EASE_OUT, grow + EASE_OUT / 2));
            if (target < shown + 1)
                settle = 0;
        }
    }
    if (!unclearable)
        shown = fmin(shown, wall); /* never behind a wall */
    if (steady && before >= 0 && fabs(len - before) < 400) {
        /* Steady: follow the game's distance at a limited rate both ways, so its pumping (in towards a corridor
         * wall as it swings, back out right after) becomes a slow drift. The view may then stay further out
         * than the game's camera, but only as far as the extended ray is clear, and a wall that our faces
         * show still pulls it in at once. */
        /* After a wall pulls the view in, hold that distance for STEADY_HOLD updates, then ramp the way back out
         * up to STEADY_OUT: turning in a corridor pulls in about every 1-2 s, so the view sits at a near steady
         * distance instead of pumping. Only a wall counts as a pull, not the game moving its own camera. */
        static uint32_t since_pull = 9999;
        const double out = since_pull < STEADY_HOLD ? 0 : fmin(STEADY_OUT, 0.5 * (since_pull - STEADY_HOLD + 1));
        double want = len < before ? fmax(len, before - STEADY_IN) : fmin(len, before + out);
        if (want > len) { /* the extended ray; an unclearable wall (see wall above) eases to min_dist */
            const double clear = want * clear_limit_at(follow_pivot, scale(ray, want / len), MARGIN);
            want = min_dist > 0 && clear < min_dist ? fmax(min_dist, fmin(len, before) - EASE_IN2) : clear;
        } else
            want = unclearable ? fmin(want, fmax(wall, before - EASE_IN2)) : fmin(want, wall);
        if (have_ahead) {
            /* A wall the view will meet within STEADY_AHEAD updates (twice the smoothing's look-ahead): start
             * moving in now at STEADY_EASE per update, so turning into a corridor wall is a gentle dolly, not a
             * lurch. A wall that comes faster still clamps at once above. Only the boom's swing is predicted,
             * from where the player is now: walking, the player's own predicted path ran into scenery and
             * dipped the view 60 units for nothing. */
            const Vec r8 = add(ray, scale(sub(r2, ray), STEADY_AHEAD / LOOKAHEAD2));
            const double l8 = sqrt(dot(r8, r8));
            if (l8 > 32) {
                const double f =
                    clear_limit_at(follow_pivot, scale(r8, fmax(want, before) / l8), MARGIN);
                if (f > 0.1 && f < 1 && f * fmax(want, before) >= min_dist)
                    want = fmin(want, fmax(fmax(f * fmax(want, before), 0.5 * want), before - STEADY_EASE));
            }
        }
        shown = want;
        since_pull = len - wall > 8 ? 0 : since_pull + 1; /* a wall limits the view (not the game moving it) */
    }
    double pace = 9999; /* debug: the bound pacing put on the view this update */
    if (pace_rate > 0 && before >= 0) {
        unsigned n = 0;
        /* Forget a plan PACE_MEMORY updates past its due update, or when this update predicts a wall for the
         * same update (a miss keeps it): stale walls held the view in while a corridor wall receded (Tokyo). */
        for (unsigned i = 0; i < plan_count; i++) {
            const uint32_t k = plans[i].due - updates;
            if (updates < plans[i].due + PACE_MEMORY && !(plans[i].due > updates && k <= PACE_STEPS && pred[k] < 9999))
                plans[n++] = plans[i];
        }
        plan_count = n;
        int nearer = 0; /* this update predicts a wall nearer than the view */
        for (int k = 1; k <= PACE_STEPS; k++)
            nearer |= pred[k] < before;
        plan_misses = nearer ? 0 : plan_misses + 1;
        if (plan_misses >= PACE_MISSES)
            plan_count = 0;
        for (int k = 1; k <= PACE_STEPS && plan_count < PACE_PLANS; k++)
            if (pred[k] < 9999)
                plans[plan_count].wall = pred[k], plans[plan_count++].due = updates + (uint32_t)k;
        double bound = 1e9, step = 0;
        for (unsigned i = 0; i < plan_count; i++) {
            if (plans[i].wall >= before)
                continue;
            const double m = plans[i].due > updates ? plans[i].due - updates : 1; /* updates left to reach it */
            bound = fmin(bound, plans[i].wall + m * pace_rate);
            step = fmax(step, (before - plans[i].wall) / (m + 1)); /* even steps: now and the m to come */
        }
        pace = fmax(bound, before - step);
        /* A predicted wall that never comes must not park the view at the player's head: pacing pulls in at most
         * to half the wall limit of this update (the anticipation's own floor). Tokyo hotel corridor, turning at
         * the painting wall: predictions of 49-83 pulled the view 343 -> 130 while the wall stayed 330+ out. */
        pace = fmax(pace, 0.5 * wall);
        /* And not against the game's own camera: while it moves out (more than its walk bob), pacing holds the
         * view instead of pulling it in for a predicted wall. Moving out and then in on the next update is the
         * pull-away flicker with Smooth Motion (men's room turning right: 236 -> 251 out with the game, then 218,
         * 178 in while the game's eye kept going out to 267). A wall that really limits the ray still clamps at
         * once above, so this never puts the view behind a wall. */
        if (grow > OUT_RATE && pace < before)
            pace = before;
        shown = fmin(shown, pace);
    } else
        plan_count = plan_misses = 0;
    /* Never back out while the game's own camera is moving in. Pacing pulls the view in for a predicted wall; when
     * the predictions lapse the view eases out (EASE_OUT per update), and the next prediction pulls it in again:
     * turning at the Tokyo hotel corridor's painting wall the view went 343 -> 130 (paced), 154, 178 (easing out
     * while the game's eye came in 312 -> 257), then 138, 115, 69 as the wall really arrived. With Smooth Motion
     * that in-out-in over three game frames reads as the wall flickering towards and away from the camera (user
     * recording, 2026-12-07). Holding is always safe: the view stays nearer than a position that was within every
     * limit above, and it follows the game's eye in once that comes nearer. The walk bob (+-5) does not count. */
    if (before >= 0 && shown > before && grow < -OUT_RATE)
        shown = before;
    if (min_dist > 0)
        shown = fmax(shown, fmin(len, min_dist));
    fraction = steady ? shown / len : fmin(1, shown / len);
    trace[(runs - 1) & 15] = (Trace){runs - 1, (int)len, (int)wall, (int)shown, (int)fmin(ahead_hit, 9999),
                                     {(int)pred[1], (int)pred[2], (int)pred[3], (int)pred[4], (int)pred[5], (int)pred[6]},
                                     (int)fmin(pace, 9999),
                                     {(int)follow_pivot.x, (int)follow_pivot.y, (int)follow_pivot.z}, {(int)eye.x, (int)eye.y, (int)eye.z},
                                     {(int)drawn_eye.x, (int)drawn_eye.y, (int)drawn_eye.z}};
    if (fabs(fraction - 1) < 1e-4 || enabled == 2) /* 2 = measure only (debug command) */
        return;
    Vec corrected = add(follow_pivot, scale(ray, fraction));
    psx_mod_write_word(camera + 0x14, (uint32_t)(int32_t)lround(corrected.x));
    psx_mod_write_word(camera + 0x18, (uint32_t)(int32_t)lround(corrected.y));
    psx_mod_write_word(camera + 0x1c, (uint32_t)(int32_t)lround(corrected.z));
}
static int command(const char* args, char* reply, int cap) {
    if (args && args[0] == 'k' && args[1] >= '0' && args[1] <= '9') { /* nearest camera distance to the pivot, 0 = off */
        min_dist = atof(args + 1);
        return snprintf(reply, (size_t)cap, "{\"min\":%g}", min_dist);
    }
    if (args && args[0] == 't' && (args[1] == '0' || args[1] == '1')) { /* steady camera off / on */
        steady = args[1] == '1';
        return snprintf(reply, (size_t)cap, "{\"steady\":%d}", steady);
    }
    if (args && args[0] == 'p' && args[1] >= '0' && args[1] <= '9') { /* pacing step threshold, units (0 = off) */
        pace_rate = atof(args + 1);
        return snprintf(reply, (size_t)cap, "{\"pace\":%g}", pace_rate);
    }
    if (args && args[0] == 'v') { /* last updates: [run, pivot xyz, eye xyz, eye the previous frame was drawn from] */
        int n = snprintf(reply, (size_t)cap, "[");
        for (uint32_t r = runs > 12 ? runs - 12 : 0; r < runs && n < cap; r++) {
            const Trace* t = &trace[r & 15];
            n += snprintf(reply + n, (size_t)(cap - n), "%s[%u,%d,%d,%d,%d,%d,%d,%d,%d,%d]", n > 1 ? "," : "", t->run, t->pivot[0],
                          t->pivot[1], t->pivot[2], t->eye[0], t->eye[1], t->eye[2], t->drawn[0], t->drawn[1], t->drawn[2]);
        }
        if (n < cap)
            n += snprintf(reply + n, (size_t)(cap - n), "]");
        return n;
    }
    if (args && args[0] == 'l') { /* last updates: [run, len, limit, shown, ahead, pace bound, predicted 1..6] */
        int n = snprintf(reply, (size_t)cap, "[");
        for (uint32_t r = runs > 12 ? runs - 12 : 0; r < runs && n < cap; r++) {
            const Trace* t = &trace[r & 15];
            n += snprintf(reply + n, (size_t)(cap - n), "%s[%u,%d,%d,%d,%d,%d", n > 1 ? "," : "", t->run, t->len,
                          t->limit, t->shown, t->ahead, t->pace);
            for (int k = 0; k < PACE_STEPS && n < cap; k++)
                n += snprintf(reply + n, (size_t)(cap - n), ",%d", t->pred[k]);
            if (n < cap)
                n += snprintf(reply + n, (size_t)(cap - n), "]");
        }
        if (n < cap)
            n += snprintf(reply + n, (size_t)(cap - n), "]");
        return n;
    }
    if (args && args[0] >= '0' && args[0] <= '2') {
        enabled = args[0] - '0';
        clear_request = 1; /* the cache belongs to the emulation thread */
        fraction = 1;
        shown = -1;
    }
    if (args && args[0] == 'm') { /* camera matrix row lengths and orthogonality (4096 = unit) */
        double n[3], o;
        for (int i = 0; i < 3; i++)
            n[i] = sqrt(cam_m[3 * i] * cam_m[3 * i] + cam_m[3 * i + 1] * cam_m[3 * i + 1] + cam_m[3 * i + 2] * cam_m[3 * i + 2]);
        o = (cam_m[0] * cam_m[3] + cam_m[1] * cam_m[4] + cam_m[2] * cam_m[5]) / 4096;
        return snprintf(reply, (size_t)cap, "[%.1f,%.1f,%.1f,%.1f]", n[0], n[1], n[2], o);
    }
    if (args && args[0] == 's') {
        snap_request = 1;
        return snprintf(reply, (size_t)cap, "ok");
    }
    if (args && args[0] == 'f') { /* faces of the last update: index ARG.. as x,y,z lists */
        unsigned i = (unsigned)atoi(args + 1);
        int n = snprintf(reply, (size_t)cap, "{\"count\":%u,\"pivot\":[%d,%d,%d],\"eye\":[%d,%d,%d],\"f\":[",
                         snap_count, (int)snap_pivot.x, (int)snap_pivot.y, (int)snap_pivot.z,
                         (int)snap_eye.x, (int)snap_eye.y, (int)snap_eye.z);
        for (unsigned k = 0; k < 6 && i + k < snap_count && n < cap; k++) {
            const WallFace* w = &snap_faces[i + k];
            n += snprintf(reply + n, (size_t)(cap - n), "%s[", k ? "," : "");
            for (unsigned j = 0; j < w->count && n < cap; j++)
                n += snprintf(reply + n, (size_t)(cap - n), "%s%d,%d,%d", j ? "," : "", (int)w->vertices[j].x,
                              (int)w->vertices[j].y, (int)w->vertices[j].z);
            if (n < cap)
                n += snprintf(reply + n, (size_t)(cap - n), "]");
        }
        if (n < cap)
            n += snprintf(reply + n, (size_t)(cap - n), "]}");
        return n;
    }
    return snprintf(reply, (size_t)cap, "{\"enabled\":%d,\"steady\":%d,\"frac\":%d,\"runs\":%u,\"hits\":%u,\"faces\":%u,\"objects\":%u,"
                    "\"world\":%u,\"bad\":%u}",
                    enabled, steady, (int)lround(4096 * fraction), runs, hits, face_count, object_faces, world_faces,
                    bad_records);
}
static void activate(void) {
    const char* e = getenv("SF1_CAMERA_COLLISION");
    enabled = !e || e[0] != '0'; /* on by default; SF1_CAMERA_COLLISION=0 = original camera */
    e = getenv("SF1_CAMERA_MIN"); /* nearest camera distance to the pivot in units, 0 = none (SF3 behaviour) */
    if (e && *e)
        min_dist = atof(e);
    e = getenv("SF1_CAMERA_PACE"); /* step threshold in units, 0 = no pacing (A/B) */
    if (e && *e)
        pace_rate = atof(e);
    read_steady();
    cache_clear();
    fraction = 1;
    shown = -1;
    cam_valid = 0;
}
PSX_MOD_CONSTRUCTOR(sf1_register_camera_collision) {
    (void)psx_mod_register_activation_plugin(ID, activate);
    (void)psx_mod_register_option_changed_plugin(ID, option_changed);
    (void)psx_mod_register_instruction_plugin(ID, 0x8001FCA0u, 0x0C008848u, apply_camera);    /* SF2 0x80034CA4 */
    (void)psx_mod_register_instruction_plugin(ID, 0x800D39D8u, 0x27BDFFDCu, world_matrix);
    (void)psx_mod_register_instruction_plugin(ID, 0x800D4BACu, 0x0560005Au, render_face);     /* SF2 0x8001E60C */
    (void)psx_mod_register_instruction_plugin(ID, 0x800CF0E4u, 0x27BDFF94u, object_begin);    /* SF2 0x800188E0 */
    (void)psx_mod_register_instruction_plugin(ID, 0x800CF334u, 0x31E10020u, object_face);     /* SF2 0x80018BA0 */
    (void)psx_mod_register_command("sf1_camera", command);
}
