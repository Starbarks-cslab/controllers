"""Run dispense cycles on the simulated module.

    python run.py                    interactive viewer (Space pauses, R restarts)
    python run.py --headless         run every cycle and print what each one released
    python run.py --render shot.png  save a picture of the loaded module

--scenario single (the default, and the current design): capsules on their side in two
rails, released by a rocker. This runs the simulation in rail.py (see there);
--loading is stacked or dropped.

--scenario dual (an earlier design, kept for history): two tubes on one disc. The
pocket rests empty over the exit hole. One cycle turns the disc to a tube, waits for a
capsule to drop in, turns back to the exit hole and waits. The cycles alternate
between the tubes.

A capsule counts as dispensed once it is below the floor plate.
"""

import argparse
import math
import time

import mujoco

import scene

SETTLE_S = 1.0     # let the stack come to rest before the first cycle
DROP_SETTLE_S = 2.5  # longer when the capsules start apart and fall in
BACKOFF_DWELL_S = 0.15
DWELL_S = 0.6      # wait at each end of the travel
JAM_TOL = math.radians(3.0)
WEIGH_S = 0.1      # the pad reading is averaged over this long


def run_trial(p=scene.P, friction=0.3, speed_scale=None, seed=0, cycles=None, on_step=None,
              built=None, strict=True, loading="stacked"):
    """Run `cycles` dispense cycles (default: one per capsule) and return the outcome.

    The result has, per cycle, `tube` (the tube asked for, counted from 0) and
    `per_cycle` (capsules released); `jams` (cycles in which the servo did not reach a
    target); `wrong` (capsules released from a tube that was not asked for); and
    `stray` (capsules that ended up neither dispensed nor in a tube). `built` is an
    existing (model, data) pair to run on instead of building a new one.

    For the sliding plate the result also has `pad_g`, the pad reading before the
    first cycle and after each one, and `expected_g`, the weight of the capsules
    that should be in the tube at those moments.
    """
    model, data = built or scene.build(p, friction, seed, strict, loading)
    dt = model.opt.timestep
    slide = scene.is_slide(p)
    speed = p.servo_speed_rad_s * (speed_scale or scene.speed_fraction(p))
    ids = [[model.body(name).id for name in names] for names in scene.capsule_names(p)]
    if slide:
        # Servo angles from rest; the crank and link turn them into plate travel.
        qadr = model.joint("servo").qposadr[0]
        below = p.dispensed_below_z * scene.MM
        at_exit, at_tube = math.radians(p.servo_swing_deg), [0.0]
    else:
        qadr = model.joint("disc").qposadr[0]
        below = -(p.floor_t + 10.0) * scene.MM
        # Disc joint angles, measured from the home angle.
        home = math.radians(p.home_angle_deg)
        at_exit = p.release_angle - home
        at_tube = [math.radians(a) - home for a in p.tube_angles_deg]
    command = 0.0
    taken = set()

    def dispensed():
        return [sum(1 for b in tube if data.xpos[b][2] < below) for tube in ids]

    def drive(target, hold):
        nonlocal command
        end = data.time + abs(target - command) / speed + hold
        while data.time < end:
            step = max(-speed * dt, min(speed * dt, target - command))
            command += step
            data.ctrl[0] = command
            mujoco.mj_step(model, data)
            if on_step and on_step(model, data) is False:
                raise KeyboardInterrupt
        return abs(data.qpos[qadr] - target) > JAM_TOL

    def take_away():
        """Put every dispensed capsule aside on the table, as the user would."""
        for tube in ids:
            for b in tube:
                if b in taken or data.xpos[b][2] >= below:
                    continue
                joint = model.body_jntadr[b]
                q, v = model.jnt_qposadr[joint], model.jnt_dofadr[joint]
                data.qpos[q:q + 7] = (0.2 + 0.05 * len(taken), 0.2, p.ground_z * scene.MM, 1, 0, 0, 0)
                data.qvel[v:v + 6] = 0
                taken.add(b)

    def weigh():
        """Pad reading averaged over WEIGH_S, and the weight that should be in the tube."""
        steps = int(WEIGH_S / dt)
        total = 0.0
        for _ in range(steps):
            mujoco.mj_step(model, data)
            total += scene.pad_grams(model, data)
            if on_step and on_step(model, data) is False:
                raise KeyboardInterrupt
        left = sum(1 for tube in ids for b in tube if data.xpos[b][2] >= below)
        pad_g.append(total / steps)
        expected_g.append(left * p.capsule_mass_g)

    drive(0.0, SETTLE_S if loading == "stacked" else DROP_SETTLE_S)
    tubes, per_cycle, jams, wrong, pad_g, expected_g = [], [], [], 0, [], []
    if slide:
        weigh()
    for cycle in range(cycles or p.n_tubes * p.n_capsules):
        t = cycle % p.n_tubes
        before = dispensed()
        # One tube: the capsule already waits in the pocket. Several: fetch it first.
        if p.n_tubes == 1:
            stops = (at_exit, at_tube[0])
        elif p.exit_backoff_deg:
            back = math.copysign(math.radians(p.exit_backoff_deg), at_tube[t] - at_exit)
            stops = (at_tube[t], at_exit, at_exit + back, at_exit)
        else:
            stops = (at_tube[t], at_exit)
        jammed = False
        for i, target in enumerate(stops):
            # Wait at a tube or at the exit hole; only pause briefly when backing off.
            hold = BACKOFF_DWELL_S if len(stops) == 4 and i in (1, 2) else DWELL_S
            jammed = drive(target, hold) or jammed
        released = [now - was for now, was in zip(dispensed(), before)]
        tubes.append(t)
        per_cycle.append(sum(released))
        wrong += sum(n for k, n in enumerate(released) if k != t)
        if jammed:
            jams.append(cycle + 1)
        if slide:
            take_away()
            weigh()

    stray = 0
    for tube in ids:
        for b in tube:
            x, y, z = data.xpos[b]
            in_a_tube = any(math.hypot(x - tx * scene.MM, y - ty * scene.MM) < p.tube_inner_r * scene.MM
                            for tx, ty in p.tubes_xy)
            if z >= below and not in_a_tube:
                stray += 1
    return {"tube": tubes, "per_cycle": per_cycle, "jams": jams, "wrong": wrong, "stray": stray,
            "pad_g": pad_g, "expected_g": expected_g, "model": model, "data": data}


def render(path, p=scene.P):
    model, data = scene.build(p)
    for _ in range(int(SETTLE_S / model.opt.timestep)):
        mujoco.mj_step(model, data)
    with mujoco.Renderer(model, 960, 1280) as renderer:
        renderer.update_scene(data, camera="overview")
        pixels = renderer.render()
    write_png(path, pixels)
    print("wrote", path)


def write_png(path, pixels):
    """Save an (height, width, 3) uint8 array as a PNG, without extra dependencies."""
    import struct
    import zlib

    height, width, _ = pixels.shape
    raw = b"".join(b"\x00" + pixels[y].tobytes() for y in range(height))

    def chunk(kind, payload):
        body = kind + payload
        return struct.pack(">I", len(payload)) + body + struct.pack(">I", zlib.crc32(body))

    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n")
        f.write(chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)))
        f.write(chunk(b"IDAT", zlib.compress(raw, 9)))
        f.write(chunk(b"IEND", b""))


KEY_SPACE, KEY_BACKSPACE, KEY_R = 32, 259, 82


class Restart(Exception):
    """Raised inside a trial when the user asks to start again."""


def view(args):
    """Show the trial in a window. The script, not the viewer, advances the simulation,
    so the viewer's own pause and reset controls have no effect; these keys do."""
    import mujoco.viewer

    p = scene.SCENARIOS[args.scenario]
    model, data = scene.build(p, args.friction, args.seed, loading=args.loading)
    state = {"paused": False, "restart": False, "n": 0, "t0": 0.0}

    def on_key(key):
        if key == KEY_SPACE:
            state["paused"] = not state["paused"]
        elif key in (KEY_R, KEY_BACKSPACE):
            state["restart"] = True

    print("Space: pause / resume    R or Backspace: restart    close the window to quit")
    with mujoco.viewer.launch_passive(model, data, key_callback=on_key) as viewer:

        def on_step(m, d):
            state["n"] += 1
            if state["n"] % 20:  # redraw every 10 ms of simulated time
                return True
            viewer.sync()
            if state["paused"]:
                while state["paused"] and not state["restart"] and viewer.is_running():
                    viewer.sync()
                    time.sleep(0.02)
                state["t0"] = time.time() - d.time  # do not rush to catch up afterwards
            if not viewer.is_running():
                return False
            if state["restart"]:
                raise Restart
            lag = d.time - (time.time() - state["t0"])  # keep to real time
            if lag > 0:
                time.sleep(lag)
            return True

        while viewer.is_running():
            state.update(restart=False, paused=False, n=0, t0=time.time())
            mujoco.mj_resetData(model, data)
            mujoco.mj_forward(model, data)
            try:
                report(run_trial(p, args.friction, args.speed, args.seed, args.cycles, on_step,
                                 built=(model, data), loading=args.loading))
            except Restart:
                continue
            except KeyboardInterrupt:
                break
            print("Finished. Press R to run it again.")
            while viewer.is_running() and not state["restart"]:
                viewer.sync()
                time.sleep(0.05)


def report(result):
    several = len(set(result["tube"])) > 1
    pad = list(zip(result["pad_g"], result["expected_g"]))
    if pad:
        print(f"loaded: pad reads {pad[0][0]:.1f} g, tube holds {pad[0][1]:.0f} g")
    for i, (t, n) in enumerate(zip(result["tube"], result["per_cycle"]), start=1):
        source = f" (tube {'ABCDEFGH'[t]})" if several else ""
        note = "  jammed" if i in result["jams"] else ""
        weight = f"; pad reads {pad[i][0]:.1f} g, tube holds {pad[i][1]:.0f} g" if pad else ""
        print(f"cycle {i}{source}: released {n}{weight}{note}")
    singles = sum(1 for n in result["per_cycle"] if n == 1)
    print(f"{singles} of {len(result['per_cycle'])} cycles released exactly one capsule; "
          f"{result['wrong']} from the wrong tube; {result['stray']} capsule(s) stray")


def rails(args, ap):
    """The single module is the rail dispenser, which rail.py simulates."""
    import rail

    if args.loading not in rail.LOADINGS:
        ap.error(f"--scenario single is filled {' or '.join(rail.LOADINGS)}, not {args.loading}")
    if args.render:
        rail.render(args.render, args)
    elif args.headless:
        r = rail.run_trial(friction=args.friction, speed_scale=args.speed, seed=args.seed,
                           loading=args.loading, cycles=args.cycles)
        singles = sum(1 for n in r["per_cycle"] if n == 1)
        print(f"{r['loaded']} capsules loaded; {singles} of {len(r['per_cycle'])} cycles released exactly "
              f"one capsule; jammed cycles: {r['jams'] or 'none'}; left in the rails: {r['left']}")
    else:
        rail.view(args)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--scenario", choices=["single", *scene.SCENARIOS], default="single",
                    help="which module: single (capsules in rails, see rail.py; the default) or dual "
                         "(two tubes, an earlier design)")
    ap.add_argument("--headless", action="store_true", help="no window; print the result")
    ap.add_argument("--render", metavar="PNG", help="save a picture of the loaded module and exit")
    ap.add_argument("--friction", type=float, default=0.3)
    ap.add_argument("--speed", type=float, default=None,
                    help="fraction of the servo's rated speed (default: from params.py)")
    ap.add_argument("--seed", type=int, default=0)
    ap.add_argument("--cycles", type=int, default=None)
    ap.add_argument("--loading", choices=scene.LOADINGS, default="stacked",
                    help="how each tube is filled: neatly stacked, mixed way up, or dropped in tilted")
    args = ap.parse_args()

    if args.scenario == "single":
        return rails(args, ap)
    p = scene.SCENARIOS[args.scenario]
    if args.render:
        render(args.render, p)
    elif args.headless:
        report(run_trial(p, args.friction, args.speed, args.seed, args.cycles,
                         loading=args.loading))
    else:
        view(args)


if __name__ == "__main__":
    main()
