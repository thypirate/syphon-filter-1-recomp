/* Syphon Filter 1: optional mouse aim (port of Syphon Filter 2's sf2_mouse_aim.c, itself from SF3's sf3_mouse_aim.c).
 *
 * The mouse's relative motion (framework local mouse input, recorded in input schedules and replays) is added to
 * the game's own aim step where the game computes it, once per game update, with the leftover fraction carried.
 * Off by default (Mods > Mouse Aim); SF1_MOUSE_AIM=1 / 0 overrides the launcher switch for a test run.
 *
 * SF1's aim code differs from SF2/SF3 (SF2's aim-vector loads match twice in SF1's EXE, neither in an aim update).
 * Found at run time (SUBWAY level save, L1 held, D-pad turns; RAM diff, then write traces):
 *   The aim angles live in the camera controller ([gp+0x11C] = 0x80115D84; 0x8011844C in SUBWAY), 4096ths of a turn:
 *   pitch / yaw at +0xD1C / +0xD20 hold the frame's step, then the running angles; the step is added at 0x800195EC /
 *   0x80019600 and copied on to +0x984 / +0x988 (0x80019694), the smoothing targets (+0x9A4, 0x80019AF4) and the
 *   smoothed view angles +0x954 / +0x958 (0x8001A638 / 0x8001A6D0).
 *   0x80037C10 sw v1,0xD1C(v0) (AC430D1C)  the aim input (runs only while aiming): $v1 = this update's pitch step,
 *                                          $a0 = the yaw step (D-pad steps grow 2, 4, ... while held), v0 = controller.
 * The hook adds the mouse's units to $v1 / $a0 before the two stores, so the game's own add, wrap, smoothing and
 * clamps handle them. A higher pitch looks down (mouse down by default). The same code also runs when not aiming: [s2+0x15C] read 0 on every update with L1
 * held and 1 without (SUBWAY, observed), so the hook only adds motion when it is 0. Mode 3 makes 0x80037BD0 set
 * the yaw step to 0x800 (not seen in tests). Motion made as L1 switches into aim mode waits for the first aiming
 * update, as in SF2. D-pad Right raised the yaw and Up the pitch.
 * Motion that is not used within MOTION_TIMEOUT_FRAMES vblanks (not aiming) is dropped, so turning the mouse outside
 * aim mode does nothing. Debug server: mod_cmd sf1_mouse_aim ("" state). */
#include "cpu_state.h"
#include "mod_plugins.h"
#include "mod_snapshot.h"
#include "pst_wire.h"

#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ID "sf1.mouse-aim"
#define PACKAGE "sf1.enhancement.mouse-aim"
#define GAME_STATE 0x80115C78u
#define HUD_POS 0x8011BC98u
#define HUD_HIDDEN 0x04000400u
#define CONTROLLER_PTR 0x80115D84u /* gp+0x11C */
#define AIM_PC 0x80037C10u
#define AIM_WORD 0xAC430D1Cu
#define AIM_MODE 0x15Cu            /* s2 + 0x15C: 0 while aiming (L1), 1 when not */
#define MODE_AIMING 0u
#define PAD_START 0x0008u
#define TURN 4096
#define SCALE 1024
#define MOTION_TIMEOUT_FRAMES 8u
#define STATE_BYTES 28u

static struct {
    int64_t yaw, pitch;
    uint32_t yaw_fraction, pitch_fraction;
} motion;
static uint32_t motion_age_frames;
static int enabled, invert_y, gain;
static unsigned registration_errors;
static struct {
    int64_t received_dx, received_dy, injected_yaw, injected_pitch;
    uint32_t aim_updates, dropped, modes[8];
} debug;

static int playable(void) {
    return !psx_mod_read_word(GAME_STATE) && psx_mod_read_word(HUD_POS) != HUD_HIDDEN;
}

static void clear_motion(void) {
    memset(&motion, 0, sizeof motion);
    motion.yaw_fraction = motion.pitch_fraction = SCALE / 2;
    motion_age_frames = 0;
}

static void discard_pending_motion(void) {
    if (motion.yaw || motion.pitch) debug.dropped++;
    motion.yaw = motion.pitch = 0;
    motion_age_frames = 0;
}

static void count_vblank(void) {
    if (motion.yaw || motion.pitch) {
        if (motion_age_frames < UINT32_MAX) ++motion_age_frames;
        if (motion_age_frames > MOTION_TIMEOUT_FRAMES) discard_pending_motion();
    }
}

static int mouse_eligible(uint32_t buttons) {
    return enabled && (buttons & PAD_START) && playable();
}

static void receive_motion(int32_t dx, int32_t dy, uint16_t buttons) {
    debug.received_dx += dx;
    debug.received_dy += dy;
    if (!enabled || !(buttons & PAD_START) || !playable()) {
        clear_motion();
        return;
    }
    if (!dx && !dy) return;
    /* Gain is specified over 512; this numerator uses the common 1024 denominator without rounding. */
    const int scale = gain * 2;
    if (!motion.yaw && !motion.pitch) motion_age_frames = 0;
    motion.yaw += (int64_t)dx * scale;
    /* Mouse down (dy > 0) looks down: a lower pitch looked up (SUBWAY picture), so down raises it. */
    motion.pitch += (int64_t)dy * (invert_y ? -scale : scale);
}

/* Floor-based carry rounds the cumulative motion once, even when direction
 * reverses or the same motion arrives in a different sequence of samples. */
static int64_t take_units(int64_t* pending, uint32_t* fraction) {
    const int64_t scaled = *pending + *fraction;
    int64_t units = scaled / SCALE;
    int64_t remainder = scaled % SCALE;
    if (remainder < 0) {
        remainder += SCALE;
        --units;
    }
    *pending = 0;
    *fraction = (uint32_t)remainder;
    return units;
}

static void aim_hook(struct CPUState* cpu, uint32_t pc) {
    (void)pc;
    if (!enabled) return;
    const uint32_t mode = psx_mod_read_word(cpu->gpr[18] + AIM_MODE);
    debug.modes[mode < 7 ? mode : 7]++;
    /* Not aiming: keep the motion for the first aiming update (L1 just pressed); the vblank timeout drops it. */
    if ((!motion.yaw && !motion.pitch) || mode != MODE_AIMING) return;
    if (cpu->gpr[2] != psx_mod_read_word(CONTROLLER_PTR) || !playable()) {
        discard_pending_motion();
        return;
    }
    debug.aim_updates++;
    const int32_t yaw = (int32_t)(take_units(&motion.yaw, &motion.yaw_fraction) % TURN);
    const int64_t vertical = take_units(&motion.pitch, &motion.pitch_fraction);
    const int32_t pitch = vertical > TURN ? TURN : vertical < -TURN ? -TURN : (int32_t)vertical;
    motion_age_frames = 0;
    cpu->gpr[4] += (uint32_t)yaw;   /* $a0: yaw step, stored at 0x80037C14 */
    cpu->gpr[3] += (uint32_t)pitch; /* $v1: pitch step, stored at 0x80037C10 */
    debug.injected_yaw += yaw;
    debug.injected_pitch += pitch;
}

static uint32_t snapshot_bytes(void) {
    return motion.yaw || motion.pitch || motion.yaw_fraction != SCALE / 2 || motion.pitch_fraction != SCALE / 2 ||
           motion_age_frames
        ? STATE_BYTES : 0;
}

static int snapshot_write(uint8_t* out, uint32_t len) {
    PstW writer;
    pst_w_init(&writer, out, len);
    return pst_w_u64(&writer, (uint64_t)motion.yaw) && pst_w_u64(&writer, (uint64_t)motion.pitch) &&
           pst_w_u32(&writer, motion.yaw_fraction) && pst_w_u32(&writer, motion.pitch_fraction) &&
           pst_w_u32(&writer, motion_age_frames);
}

static int snapshot_read_words(const uint8_t* data, uint32_t len, uint32_t* words) {
    if (len != STATE_BYTES) return 0;
    PstR reader;
    pst_r_init(&reader, data, len);
    for (uint32_t i = 0; i < 7; ++i)
        if (!pst_r_u32(&reader, &words[i])) return 0;
    return 1;
}

static int snapshot_validate(const uint8_t* data, uint32_t len) {
    uint32_t words[7];
    return snapshot_read_words(data, len, words) && words[4] < SCALE && words[5] < SCALE &&
           words[6] <= MOTION_TIMEOUT_FRAMES && (int32_t)words[1] >= -(1 << 20) && (int32_t)words[1] <= (1 << 20) &&
           (int32_t)words[3] >= -(1 << 20) && (int32_t)words[3] <= (1 << 20);
}

static void snapshot_read(const uint8_t* data, uint32_t len) {
    clear_motion();
    uint32_t words[7];
    if (!snapshot_read_words(data, len, words)) return;
    motion.yaw = (int64_t)(int32_t)words[1] * INT64_C(4294967296) + words[0];
    motion.pitch = (int64_t)(int32_t)words[3] * INT64_C(4294967296) + words[2];
    motion.yaw_fraction = words[4];
    motion.pitch_fraction = words[5];
    motion_age_frames = words[6];
}

static int choice_is(const char* id, const char* expected) {
    char value[24];
    return psx_mod_current_option_value(id, value, sizeof value) && !strcmp(value, expected);
}

static void ignore_event(const PSXModMouseEvent* event) { (void)event; }
static void ignore_stick(uint64_t now, PSXModMouseOutput* out) { (void)now; (void)out; }

static void activate(void) {
    static const PSXModMousePolicy policy = {
        sizeof(PSXModMousePolicy), PSX_MOD_MOUSE_HOLD_NONE, mouse_eligible, ignore_event, ignore_stick,
    };
    clear_motion();
    gain = choice_is("sensitivity", "slow") ? 3 : choice_is("sensitivity", "fast") ? 9 : 6;
    invert_y = choice_is("invert_y", "true");
    const char* setting = getenv("SF1_MOUSE_AIM");
    const int on = setting && !strcmp(setting, "1") ? 1 : setting && !strcmp(setting, "0") ? 0 : choice_is("aim", "on");
    if (on && !registration_errors && psx_mod_set_local_mouse_policy(&policy) &&
        psx_mod_set_local_mouse_relative_input(receive_motion) && psx_mod_set_local_mouse_persistent_capture(1) &&
        psx_mod_set_local_mouse_capture_across_transitions(1))
        enabled = 1;
}

static void reset_session(void) {
    enabled = 0;
    clear_motion();
    memset(&debug, 0, sizeof debug);
}

static int status(const char* args, char* reply, int cap) {
    (void)args;
    return snprintf(reply, (size_t)cap,
                    "enabled=%d errors=0x%x aim_updates=%u dropped=%u injected_yaw=%" PRId64 " injected_pitch=%" PRId64
                    " received_dx=%" PRId64 " received_dy=%" PRId64 " pending_yaw=%" PRId64 " pending_pitch=%" PRId64
                    " modes=%u,%u,%u,%u,%u,%u,%u,%u",
                    enabled, registration_errors, debug.aim_updates, debug.dropped, debug.injected_yaw,
                    debug.injected_pitch, debug.received_dx, debug.received_dy, motion.yaw, motion.pitch, debug.modes[0],
                    debug.modes[1], debug.modes[2], debug.modes[3], debug.modes[4], debug.modes[5], debug.modes[6],
                    debug.modes[7]);
}

PSX_MOD_CONSTRUCTOR(sf1_register_mouse_aim) {
    static const PSXModSnapshotProvider provider = {
        1, snapshot_bytes, snapshot_write, snapshot_validate, snapshot_read, NULL,
    };
    if (!psx_mod_register_instruction_plugin(ID, AIM_PC, AIM_WORD, aim_hook)) registration_errors |= 1;
    if (!psx_mod_register_optional_snapshot_provider(PACKAGE, &provider)) registration_errors |= 4;
    (void)psx_mod_register_session_reset_plugin(ID, reset_session);
    (void)psx_mod_register_activation_plugin(ID, activate);
    (void)psx_mod_register_vblank_plugin(ID, count_vblank);
    (void)psx_mod_register_command("sf1_mouse_aim", status);
}
