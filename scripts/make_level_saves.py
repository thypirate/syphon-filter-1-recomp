"""Make (or verify) first-gameplay savestates for every Syphon Filter 1 campaign level.

Usage (from the repo root, pack Python):
  python -I scripts/make_level_saves.py --exe <build copy>/SyphonFilter_Recompiled.exe
         [--levels 0 3 19] [--verify-only] [--library analysis/levelsaves/library] [--port 4610]

Use a copy of a dev build that links the retail BIOS: the runs write to the build's cache/. Savestates only load on
a build with the same recompiled code, so make the set again after code or hook changes.

Route per level (cold boot, SCPH-1001, muted, pads blocked, one process at a time on --port):
  boot -> title (state 4) -> START/Cross taps. The level halfword 0x80130C88 has one writer, set_level
  (0x80014D24), which TITLE's New Game path calls with 0 as the title closes, about 20 frames before the load
  (state 1) reads it. The script puts a sentinel (0xFFFF) in the halfword at the title; when it changes, the
  script pauses the guest (PSX_X_DEBUG_PAUSE=1), writes the target level and resumes. Then briefing (state 8,
  level checked) -> Cross -> save on the first frame of gameplay: state 0 with the HUD placed on screen
  (word 0x8011BC98 leaves 0x04000400, the off-screen position it holds through briefings and cutscenes; observed
  in PARK, and each save is checked by its screenshot and the verify run).
Each save is then loaded in a fresh process: gameplay of the right level with the HUD on at +10 and +120
frames, then 480 more frames with no freeze (the HUD is not checked there: an idle player can fail the mission
by then, as in PARK2, WHOUSE and CAVE).

Library (12 slots per save folder): set1 = levels 0-10 (slots 01-11; slot 00 kept for a title save), set2 =
levels 11-19 (00-08), each set1|set2/scph1001/<save file>. TRANSTUN (index 20) has no level pack on the disc.
Load one set with --memcard-dir <library>/setN, or copy its scph1001/ into a build's saves/. UI slot = file + 1.
"""

import argparse
import hashlib
import json
import os
import shutil
import socket
import subprocess
import sys
import time
import traceback
from pathlib import Path

STATE, LEVEL, HUD = 0x80115C78, 0x80130C88, 0x8011BC98
HUD_HIDDEN = 0x04000400
SENTINEL = 0xFFFF
START, CROSS = 0xFFF7, 0xBFFF
LEVELS = ("SUBWAY SUBWAY2 SUBWAY3 PARK PARK2 MUSEUM MUSEUM2 BASEEXT BUNKER CHOPPER BASEEXT2 CHURCH CHURCH2 "
          "CATACOMB WHOUSE WHOUSE2 INWHOUSE CAVE CAVE2 SILO").split()
ROOT = Path(__file__).resolve().parent.parent


class Client:
    def __init__(self, port):
        self.port, self.next_id = port, 1

    def call(self, cmd, timeout=15, **args):
        req = {"cmd": cmd, "id": self.next_id, **args}
        self.next_id += 1
        with socket.create_connection(("127.0.0.1", self.port), timeout=timeout) as sock:
            sock.sendall((json.dumps(req) + "\n").encode())
            buf = b""
            while True:
                chunk = sock.recv(65536)
                buf += chunk
                whole = buf.strip()
                if whole.startswith(b"{"):
                    try:
                        return json.loads(whole)
                    except json.JSONDecodeError:
                        pass
                if not chunk:
                    raise ConnectionError(f"no reply to {cmd}")

    def ok(self, cmd, **args):
        reply = self.call(cmd, **args)
        if not reply.get("ok", True) or reply.get("error"):
            raise RuntimeError(f"{cmd}: {reply}")
        return reply

    def word(self, addr, size=4):
        r = self.call("read_ram", addr=f"0x{addr:08X}", len=size)
        data = r.get("hex") or r.get("data") or ""
        return int.from_bytes(bytes.fromhex(data[: size * 2]), "little")

    def write(self, addr, value, size):
        self.ok("write_bulk", addr=f"0x{addr:08X}", hex=value.to_bytes(size, "little").hex())

    def frame(self):
        return self.call("frame", timeout=5).get("frame", 0)

    def sample(self):
        return {"frame": self.frame(), "state": self.word(STATE), "level": self.word(LEVEL, 2),
                "hud": f"{self.word(HUD):#010x}"}


def wait_for(pred, seconds, interval=0.02):
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        v = pred()
        if v:
            return v
        time.sleep(interval)
    raise TimeoutError(f"timed out after {seconds}s")


class Game:
    """One muted, pad-blocked, headless runtime with its own save folder; quits (or kills) only its own PID."""

    def __init__(self, exe, out, port, bios, disc, seed_saves=None):
        self.exe, self.out, self.port = Path(exe), Path(out), port
        out.mkdir(parents=True, exist_ok=True)
        self.saves = out / "saves"
        (self.saves / "scph1001").mkdir(parents=True, exist_ok=True)
        for src in seed_saves or ():
            shutil.copyfile(src, self.saves / "scph1001" / Path(src).name)
        env = {**os.environ, "PSX_DEBUG_SERVER": "1", "PSX_X_DEBUG_PAUSE": "1",
               "SDL_AUDIODRIVER": "dummy", "SDL_AUDIO_DRIVER": "dummy"}
        for key in ("JOYSTICK_ALLOW_BACKGROUND_EVENTS", "XINPUT_ENABLED", "JOYSTICK_RAWINPUT", "JOYSTICK_HIDAPI",
                    "JOYSTICK_WGI", "DIRECTINPUT_ENABLED", "JOYSTICK_DIRECTINPUT", "JOYSTICK_GAMEINPUT"):
            env["SDL_" + key] = "0"
        # Some pads (a Steam Controller) get past those switches: ignore every device but one that does not exist.
        env["SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT"] = "0x0001/0x0001"
        with socket.socket() as test:  # fail early if another process owns the port
            test.setsockopt(socket.SOL_SOCKET, socket.SO_EXCLUSIVEADDRUSE, 1)
            test.bind(("127.0.0.1", port))
        self.args = [str(self.exe), "--headless", "--no-launcher", "--bios", str(bios), "--disc", str(disc),
                     "--debug-port", str(port), "--memcard-dir", str(self.saves)]
        self.log = (out / "runtime.log").open("w")
        self.proc = subprocess.Popen(self.args, cwd=self.exe.parent, env=env, stdout=self.log,
                                     stderr=subprocess.STDOUT, creationflags=subprocess.CREATE_NO_WINDOW)
        self.client = Client(port)

        def up():
            if self.proc.poll() is not None:
                raise RuntimeError(f"runtime exited {self.proc.returncode}")
            try:
                return self.client.frame() > 0
            except OSError:
                return False
        wait_for(up, 120, 0.25)

    def close(self):
        if self.proc.poll() is None:
            try:
                self.client.call("quit", timeout=8)
            except (OSError, ValueError):
                pass
            try:
                self.proc.wait(timeout=60)
            except subprocess.TimeoutExpired:
                self.proc.kill()
                self.proc.wait(timeout=20)
        self.log.close()
        return self.proc.returncode


def state_request(c, op, slot):
    gen = c.ok("savestate_status")["generation"]
    ack = c.ok("savestate", op=op, slot=slot)

    def done():
        s = c.ok("savestate_status")
        return s if s["generation"] != gen and not s["pending"] else None
    status = wait_for(done, 60, 0.002)
    if not status.get("last_ok") or status.get("last_slot") != slot or status.get("last_op") != op:
        raise RuntimeError(f"savestate {op} {slot}: {status}")
    return {"ack": ack, "status": status}


def wait_frames(c, n):
    target = c.frame() + n
    wait_for(lambda: c.frame() >= target, 120, 0.02)


def shot(c, out, stem):
    path = (out / f"{stem}.png").resolve()
    path.unlink(missing_ok=True)
    reply = c.call("screenshot_file", path=path.as_posix(), timeout=30)
    if not reply.get("ok", False):
        raise RuntimeError(f"screenshot_file: {reply}")
    # The file is written after the reply, on the next presented frame.
    wait_for(lambda: path.is_file() and path.stat().st_size > 33, 10, 0.05)
    time.sleep(0.05)
    return path


def png_width(path):
    data = Path(path).read_bytes()
    return int.from_bytes(data[16:20], "big") if len(data) > 24 else 0


def to_briefing(c, level, log):
    """Cold boot -> New Game with the level halfword replaced by `level` -> briefing (state 8)."""
    wait_for(lambda: c.word(STATE) == 4, 180, 0.1)
    log["title_frame"] = c.frame()
    wait_for(lambda: c.frame() >= 1500, 120, 0.1)  # past the intro movies; the title takes input from here
    if c.word(STATE) != 4:
        raise RuntimeError(f"not on the title at frame {c.frame()}")
    c.write(LEVEL, SENTINEL, 2)
    seen, picked = [], None
    end = time.monotonic() + 300
    next_press, toggle = 0.0, 0
    while time.monotonic() < end:
        st = c.word(STATE)
        if not seen or seen[-1][1] != st:
            seen.append((c.frame(), st))
        if picked is None and c.word(LEVEL, 2) != SENTINEL:
            c.ok("pause")
            time.sleep(0.05)
            f, got = c.frame(), c.word(LEVEL, 2)
            c.write(LEVEL, level, 2)
            back = c.word(LEVEL, 2)
            c.ok("continue")
            picked = {"frame": f, "state": st, "set_level_value": got, "written": back}
            if back != level:
                raise RuntimeError(f"level write did not take: {picked}")
            if got != 0:
                raise RuntimeError(f"set_level wrote {got}, not New Game's 0 (attract demo?): {picked}")
        if picked is not None and st == 8:
            break
        if picked is None and st == 4 and time.monotonic() >= next_press:
            c.call("press", buttons=START if toggle % 2 == 0 else CROSS, frames=8)
            toggle += 1
            next_press = time.monotonic() + 1.5
        time.sleep(0.005)
    else:
        raise TimeoutError(f"no briefing; states {seen}, pick {picked}")
    c.call("clear_input")
    log.update(pick=picked, state_path=seen)
    s = log["briefing"] = c.sample()
    if s["level"] != level:
        raise RuntimeError(f"briefing shows level {s['level']}, wanted {level}")


def where(level):
    """Library folder and file slot: set1 = levels 0-10 (slots 01-11), set2 = levels 11-19 (00-08)."""
    return ("set1", level + 1) if level <= 10 else ("set2", level - 11)


def save_files(folder, slot):
    """The save and thumbnail files for `slot` in a save folder (the file stem is the runtime's own)."""
    return sorted((Path(folder) / "scph1001").glob(f"state_*_slot{slot:02}.*"))


def capture(c, level, slot, log, out):
    """From a cold boot: briefing of `level`, then save at the first gameplay frame into `slot`."""
    to_briefing(c, level, log)
    wait_frames(c, 30)
    log["briefing_shot"] = str(shot(c, out, "briefing"))
    c.ok("wtrace_arm", lo=hex(STATE), hi=hex(STATE + 4))
    c.ok("wtrace_arm", lo=hex(HUD), hi=hex(HUD + 4))
    pressed_at = c.frame()
    next_press = 0.0
    end = time.monotonic() + 600  # some levels open with a long movie (state 3) or an in-engine scene
    while time.monotonic() < end:
        st = c.word(STATE)
        if st == 0 and c.word(HUD) != HUD_HIDDEN:
            break
        if st == 8 and time.monotonic() >= next_press:
            c.call("press", buttons=CROSS, frames=8)
            next_press = time.monotonic() + 1.5
        time.sleep(0.002)
    else:
        raise TimeoutError(f"no gameplay after the briefing: {c.sample()}")
    request_frame = c.frame()
    gen = c.ok("savestate_status")["generation"]
    c.ok("savestate", op="save", slot=slot)
    c.call("clear_input")

    def done():
        s = c.ok("savestate_status")
        return s if s["generation"] != gen and not s["pending"] else None
    status = wait_for(done, 60, 0.002)
    if not status.get("last_ok") or status.get("last_slot") != slot or status.get("last_op") != "save":
        raise RuntimeError(f"save failed: {status}")
    states = c.call("wtrace_dump", addr_lo=hex(STATE), addr_hi=hex(STATE + 4), count=2048).get("entries", [])
    huds = c.call("wtrace_dump", addr_lo=hex(HUD), addr_hi=hex(HUD + 4), count=2048).get("entries", [])
    first_hud = next((e["frame"] for e in huds if e["frame"] >= pressed_at and int(e["new"], 16) != HUD_HIDDEN),
                     None)
    log.update(save_status=status, save_request_frame=request_frame, first_gameplay_frame=first_hud,
               frames_after_first_gameplay=None if first_hud is None else request_frame - first_hud,
               state_trace=[(e["frame"], e["old"], e["new"]) for e in states if e["frame"] >= pressed_at])
    s = log["after_save"] = c.sample()
    if (s["state"], s["level"]) != (0, level) or int(s["hud"], 16) == HUD_HIDDEN:
        raise RuntimeError(f"saved outside gameplay of level {level}: {s}")
    p = shot(c, out, "gameplay")
    log["gameplay_shot"], log["gameplay_width"] = str(p), png_width(p)


def verify(exe, files, slot, level, out, port, bios, disc, log):
    """Fresh process: boot to the title, load the slot, check the scene at +10 and +120 frames, screenshot,
    then run to +600 frames and check the process is alive and not frozen."""
    g = Game(exe, out, port, bios, disc, seed_saves=files)
    try:
        c = g.client
        wait_for(lambda: c.word(STATE) == 4, 180, 0.1)
        log["load"] = state_request(c, "load", slot)
        wait_frames(c, 10)
        start = log["start"] = c.sample()
        wait_frames(c, 110)
        end = log["end"] = c.sample()
        ok = all((s["state"], s["level"]) == (0, level) and int(s["hud"], 16) != HUD_HIDDEN for s in (start, end))
        log["shot"] = str(shot(c, out, "verify"))
        # Idle play past here can end in "Mission failed" (HUD hidden), so the late sample is logged, not judged.
        wait_frames(c, 480)
        late = log["late"] = c.sample()
        log["frames_run"] = late["frame"] - start["frame"]
        log["freeze_check"] = c.call("freeze_check")
        log["alive"] = g.proc.poll() is None
        log["sha256"] = {f.name: hashlib.sha256(f.read_bytes()).hexdigest() for f in files}
        log["verified"] = bool(ok and log["alive"])
        return log["verified"]
    finally:
        log["verify_exit"] = g.close()


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--exe", required=True)
    ap.add_argument("--levels", type=int, nargs="*", default=list(range(len(LEVELS))))
    ap.add_argument("--library", default=str(ROOT / "analysis" / "levelsaves" / "library"))
    ap.add_argument("--out", default=str(ROOT / "analysis" / "levelsaves" / "runs"))
    ap.add_argument("--port", type=int, default=4610)
    ap.add_argument("--bios", default=str(ROOT / "bios" / "SCPH1001.BIN"))
    ap.add_argument("--disc", default=str(ROOT / "disc" / "Syphon Filter (v1.1).cue"))
    ap.add_argument("--probe", action="store_true", help="only reach the briefing and report")
    ap.add_argument("--verify-only", action="store_true")
    a = ap.parse_args()
    if any(level not in range(len(LEVELS)) for level in a.levels):
        ap.error(f"campaign levels are 0-{len(LEVELS) - 1}")
    # The runtime starts in the exe's folder, so hand it absolute paths.
    a.exe, a.bios, a.disc = (str(Path(p).resolve()) for p in (a.exe, a.bios, a.disc))
    library = Path(a.library).resolve()
    failed = False
    for level in a.levels:
        name = f"{level:02}-{LEVELS[level].lower()}"
        out = Path(a.out).resolve() / f"{name}-{time.strftime('%H%M%S')}"
        setname, slot = where(level)
        log = {"level": level, "name": LEVELS[level], "set": setname, "file_slot": slot, "ui_slot": slot + 1}
        g = None
        try:
            if not a.verify_only:
                g = Game(a.exe, out / "capture", a.port, a.bios, a.disc)
                log["pid"] = g.proc.pid
                if a.probe:
                    to_briefing(g.client, level, log)
                    print(name, "briefing", log["briefing"], flush=True)
                    continue
                capture(g.client, level, slot, log, out / "capture")
                log["capture_exit"] = g.close()
                g = None
                made = save_files(out / "capture" / "saves", slot)
                if len(made) < 2 or not all(f.stat().st_size for f in made):
                    raise RuntimeError(f"save files missing: {made}")
                dest_dir = library / setname / "scph1001"
                dest_dir.mkdir(parents=True, exist_ok=True)
                for old in save_files(library / setname, slot):
                    old.unlink()
                for src in made:
                    shutil.copyfile(src, dest_dir / src.name)
                (library / "shots").mkdir(parents=True, exist_ok=True)
                for png in ("briefing.png", "gameplay.png"):
                    if (out / "capture" / png).is_file():
                        shutil.copyfile(out / "capture" / png, library / "shots" / f"{name}-{png}")
                print(name, "captured", {k: log.get(k) for k in ("first_gameplay_frame",
                      "frames_after_first_gameplay", "gameplay_width")}, flush=True)
            files = save_files(library / setname, slot)
            vlog = log["verify"] = {}
            okv = verify(a.exe, files, slot, level, out / "verify", a.port, a.bios, a.disc, vlog)
            if (out / "verify" / "verify.png").is_file():
                (library / "shots").mkdir(parents=True, exist_ok=True)
                shutil.copyfile(out / "verify" / "verify.png", library / "shots" / f"{name}-after-120.png")
            print(name, "verified" if okv else "VERIFY FAILED", vlog.get("start"), vlog.get("end"), vlog.get("late"), flush=True)
            failed |= not okv
        except Exception:
            log["error"] = traceback.format_exc()
            print(name, "FAILED", log["error"], flush=True)
            failed = True
        finally:
            if g:
                log["exit"] = g.close()
            out.mkdir(parents=True, exist_ok=True)
            (out / "log.json").write_text(json.dumps(log, indent=1, default=str))
    return int(failed)


if __name__ == "__main__":
    sys.exit(main())
