/* Syphon Filter 1: optional right-stick orbit camera (port of Syphon Filter 2's sf2_right_stick_camera.c, itself
 * from SF3's sf3_right_stick_camera.c; same Eidetic engine).
 *
 * The right stick swings the follow camera round Gabe; releasing it eases back to the stock view. Unlike SF2 and
 * SF3, SF1's analog control never reads the right stick (RX/RY held at 0x00/0xFF for 90 vblanks moved nothing; the
 * picture equalled no input), so no pad decoder hook is needed: the raw packet is read and left as it is.
 *
 * SF1's camera code differs from SF2/SF3 (the right_stick_a/_b signatures miss). Its camera update 0x8001FB0C
 * (s0 = camera controller, s1 = [[s0]] = camera transform) computes everything right before one call:
 *   0x8001FC10 jal 0x800DC8AC(s1, 0, sp+0x30)  the eye: camera +0x14 (render space, y down)
 *   0x8001FC54..0x8001FC8C                      view direction at sp+0x50 = target (s0+0x444) - eye (s0+0x1BC),
 *                                              game space (y up)
 *   0x8001FC90 jal 0x800DD0DC(s1, 0, sp+0x50, 0) builds the rotation from that direction   <- hook (0C037437);
 *                                              its delay slot stores the direction's z (sw v1,0x58(sp))
 *   0x8001FC98 jal 0x8001F1B8                   shake pass: the final render eye at camera +0x14
 *   0x8001FCA0 jal 0x80022120                   camera wall collision's hook (sf1_camera_collision.c)
 * The hook rotates the eye at camera +0x14 about Gabe's head (s0+0x9C, game space, the camera collision pivot) and
 * the direction at sp+0x50 by the same angles, so the stock rotation, shake pass and wall test all follow the
 * orbited view. The eye is rebuilt from the controller every update, so nothing feeds back into the game's camera.
 *
 * Gating (hand back to the stock camera): game state 0x80115C78 not 0 (pause, menus), the HUD hidden (0x8011BC98 =
 * 0x04000400 in briefings and in-engine cutscenes), the camera not the drawn view or its +0x20 set (as camera
 * collision), no analog pad (type 0x73) in port 1 (raw packet 0x80122658: status, type, buttons, RX, RY, LX, LY),
 * L1 / R1 (aiming) or Start held. Each handoff from an orbited view bumps a counter that sf1_scene.c reads as a camera
 * cut for Smooth Motion.
 *
 * Launcher: Mods > Right Stick Camera (off by default, as in SF2). SF1_RIGHT_STICK_CAMERA=1 / 0 overrides it for a
 * test run. Debug server: mod_cmd sf1_right_stick_camera ("" state; "probe" last eye/direction/pivot). */
#include "cpu_state.h"
#include "mod_plugins.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ID "sf1.right-stick-camera"
#define GAME_STATE 0x80115C78u
#define HUD_POS 0x8011BC98u
#define HUD_HIDDEN 0x04000400u
#define VIEW_GP 0x11Cu            /* gp offset of the pointer to the drawn camera controller (camera collision) */
#define PLAYER_ONE_PAD 0x80122658u
#define HOOK_PC 0x8001FC90u
#define HOOK_WORD 0x0C037437u    /* jal 0x800DD0DC */
#define PIVOT 0x9Cu               /* Gabe's head in the controller, int32 x,y,z game space */
#define PAD_AIM_BUTTONS 0x0C00u  /* L1, R1 */
#define PAD_START 0x0008u
#define MAX_YAW 2.85
#define MAX_PITCH 0.49
#define VERTICAL_ELEVATION 1.5707963267948966

static int configured, override = -1, inverted, deadzone = 24;
static double sensitivity = 1.0;
static unsigned registration_failed;
static uint32_t reserved_ctl, stock_handoffs, orbits;
static double yaw, pitch;
static int32_t probe[12]; /* debug: eye (render), direction (game), pivot (game), new eye */

static int ram(uint32_t p, uint32_t size) { return !(p & 3) && p >= 0x80000000u && p <= 0x80200000u - size; }

static int orbit_enabled(void) {
    return !registration_failed && (override >= 0 ? override : configured) &&
           psx_mod_read_word(HOOK_PC) == HOOK_WORD;
}

/* Value beyond the deadzone, rescaled to [-1, 1] on either side. */
static double stick_axis(uint8_t raw) {
    int value = (int)raw - 128;
    if (value > deadzone) return (double)(value - deadzone) / (127 - deadzone);
    if (value < -deadzone) return (double)(value + deadzone) / (128 - deadzone);
    return 0;
}

static int can_orbit(uint32_t pad) {
    return !(pad & 0xFFu) && ((pad >> 8) & 0xFFu) == 0x73 && !((~(pad >> 16)) & (PAD_AIM_BUTTONS | PAD_START));
}

static void reset_orbit(void) { reserved_ctl = 0; yaw = pitch = 0; }

static void release_to_stock(void) {
    if (yaw != 0 || pitch != 0) ++stock_handoffs;
    reset_orbit();
}

uint32_t sf1_right_stick_camera_handoff(void) { return stock_handoffs; }

static double approach(double current, double target, double step) {
    double delta = target - current;
    if (fabs(delta) <= 0.005) return target;
    return current + fmax(-step, fmin(step, delta * 0.4)); /* ease into the target */
}

static void orbit(struct CPUState* cpu, uint32_t pc) {
    (void)pc;
    const uint32_t ctl = cpu->gpr[16], camera = cpu->gpr[17], sp = cpu->gpr[29], dir = cpu->gpr[6];
    uint32_t view = psx_mod_read_word(cpu->gpr[28] + VIEW_GP);
    if (ram(view, 4)) view = psx_mod_read_word(view);
    const uint32_t pad = psx_mod_read_word(PLAYER_ONE_PAD);
    if (!orbit_enabled() || psx_mod_read_word(GAME_STATE) || psx_mod_read_word(HUD_POS) == HUD_HIDDEN ||
        !ram(ctl, PIVOT + 12) || !ram(camera, 0x24) || !ram(view, 4) || psx_mod_read_word(view) != camera ||
        psx_mod_read_word(camera + 0x20) || dir != sp + 0x50 || !can_orbit(pad)) {
        release_to_stock();
        return;
    }
    if (ctl != reserved_ctl) release_to_stock();
    reserved_ctl = ctl;

    /* Render space (y down) throughout, as SF2's maths: the pivot's y is negated. */
    double pivot[3], ray[3];
    for (unsigned i = 0; i < 3; ++i) {
        pivot[i] = (int32_t)psx_mod_read_word(ctl + PIVOT + 4 * i);
        if (i == 1) pivot[i] = -pivot[i];
        const int32_t e = (int32_t)psx_mod_read_word(camera + 0x14 + 4 * i);
        probe[i] = e;
        probe[3 + i] = i == 2 ? (int32_t)cpu->gpr[3] : (int32_t)psx_mod_read_word(dir + 4 * i);
        probe[6 + i] = (int32_t)psx_mod_read_word(ctl + PIVOT + 4 * i);
        ray[i] = e - pivot[i];
    }
    const double horizontal = hypot(ray[0], ray[2]), radius = hypot(horizontal, ray[1]);
    if (horizontal < 16 || radius > 1800) {
        release_to_stock();
        return;
    }

    const double target_yaw = MAX_YAW * stick_axis(psx_mod_read_byte(PLAYER_ONE_PAD + 4));
    const double target_pitch = (inverted ? -MAX_PITCH : MAX_PITCH) * stick_axis(psx_mod_read_byte(PLAYER_ONE_PAD + 5));
    /* Steps per camera update: SF2's playtested speed (SF1 updates the camera at the same 20 Hz). */
    yaw = approach(yaw, target_yaw, 0.120 * sensitivity);
    pitch = approach(pitch, target_pitch, 0.063 * sensitivity);
    if (yaw == 0 && pitch == 0) return;
    orbits++;

    const double azimuth = atan2(ray[0], ray[2]) + yaw;
    const double original_elevation = atan2(-ray[1], horizontal);
    const double elevation = fmax(-VERTICAL_ELEVATION, fmin(VERTICAL_ELEVATION, original_elevation + pitch));
    const double lift = elevation - original_elevation;
    const double az_sin = ray[0] / horizontal, az_cos = ray[2] / horizontal;
    const double or_sin = sin(azimuth), or_cos = cos(azimuth), lift_sin = sin(lift), lift_cos = cos(lift);

    const double new_horizontal = radius * cos(elevation);
    const double eye[3] = {new_horizontal * or_sin, -radius * sin(elevation), new_horizontal * or_cos};
    for (unsigned i = 0; i < 3; ++i) {
        const int32_t position = (int32_t)lround(pivot[i] + eye[i]);
        probe[9 + i] = position;
        psx_mod_write_word(camera + 0x14 + 4 * i, (uint32_t)position);
    }

    /* The direction (game space, y up) turns with the boom, so the stock framing holds at every angle. Its z is still
     * in $v1: the call's delay slot (0x8001FC94 sw v1,0x58(sp)) stores it after this hook, so z is read from and
     * written to $v1, not the stack. */
    const double x = (int32_t)psx_mod_read_word(dir), up = (int32_t)psx_mod_read_word(dir + 4), z = (int32_t)cpu->gpr[3];
    const double side = x * az_cos - z * az_sin, forward = x * az_sin + z * az_cos;
    const double tilted_forward = forward * lift_cos - up * lift_sin, tilted_up = forward * lift_sin + up * lift_cos;
    const double rotated[3] = {side * or_cos + tilted_forward * or_sin, tilted_up, tilted_forward * or_cos - side * or_sin};
    psx_mod_write_word(dir, (uint32_t)(int32_t)lround(rotated[0]));
    psx_mod_write_word(dir + 4, (uint32_t)(int32_t)lround(rotated[1]));
    cpu->gpr[3] = (uint32_t)(int32_t)lround(rotated[2]);
}

static void read_options(void) {
    char value[24];
    configured = psx_mod_current_option_value("orbit", value, sizeof value) && !strcmp(value, "on");
    inverted = psx_mod_current_option_value("invert_y", value, sizeof value) && !strcmp(value, "true");
    sensitivity = 1.0;
    if (psx_mod_current_option_value("sensitivity", value, sizeof value)) {
        if (!strcmp(value, "slow")) sensitivity = 0.75;
        if (!strcmp(value, "fast")) sensitivity = 1.30;
    }
    deadzone = 24;
    if (psx_mod_current_option_value("deadzone", value, sizeof value)) {
        if (!strcmp(value, "small")) deadzone = 12;
        if (!strcmp(value, "large")) deadzone = 38;
    }
}

static void activate(void) {
    read_options();
    const char* setting = getenv("SF1_RIGHT_STICK_CAMERA");
    override = setting && !strcmp(setting, "1") ? 1 : setting && !strcmp(setting, "0") ? 0 : -1;
    reset_orbit();
}

static int option_changed(const char* option, const char* value) {
    (void)option;
    (void)value;
    read_options();
    return 1;
}

static void reset_session(void) {
    override = -1;
    configured = 0;
    stock_handoffs = orbits = 0;
    reset_orbit();
}

static int status(const char* args, char* reply, int cap) {
    if (args && !strcmp(args, "probe"))
        return snprintf(reply, (size_t)cap,
                        "eye %d %d %d dir %d %d %d pivot %d %d %d new %d %d %d", probe[0], probe[1], probe[2],
                        probe[3], probe[4], probe[5], probe[6], probe[7], probe[8], probe[9], probe[10], probe[11]);
    if (args && (!strcmp(args, "0") || !strcmp(args, "1"))) override = args[0] - '0';
    return snprintf(reply, (size_t)cap,
                    "enabled=%d registration_failed=%u hook_word_ok=%d stock_handoffs=%u orbits=%u reserved=%d "
                    "yaw=%.3f pitch=%.3f",
                    orbit_enabled(), registration_failed, psx_mod_read_word(HOOK_PC) == HOOK_WORD, stock_handoffs,
                    orbits, reserved_ctl != 0, yaw, pitch);
}

PSX_MOD_CONSTRUCTOR(sf1_register_right_stick_camera) {
    (void)psx_mod_register_session_reset_plugin(ID, reset_session);
    (void)psx_mod_register_activation_plugin(ID, activate);
    (void)psx_mod_register_option_changed_plugin(ID, option_changed);
    (void)psx_mod_register_savestate_plugin(ID, reset_orbit);
    if (!psx_mod_register_instruction_plugin(ID, HOOK_PC, HOOK_WORD, orbit)) registration_failed = 1;
    (void)psx_mod_register_command("sf1_right_stick_camera", status);
}
