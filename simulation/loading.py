"""Load the single-tube module through a slot in the side of the tube.

    python loading.py                 sweep push speed and force, print the tables
    python loading.py --seeds 10      more random fills per setting
    python loading.py --view --speed 100 --force 1    watch one fill and its dispense cycles
    python loading.py --render slot.png               save a picture, half loaded

The tube is closed on top and has a loading port in its front, just above a full
stack (see ../../docs/06_cad/01_single; scene.py builds it). Each capsule is held rim down in
front of the port and a fingertip pushes it in until it is over the bore, where it
falls onto the stack. The fingertip moves at a set speed with a set force limit.
After the fill the usual dispense cycles run (run.run_trial).

The port's opening has the capsule's outline. Every capsule is offered the right way
up, so this tests whether the port lets it in cleanly, not whether it keeps a wrong
one out.
"""

import argparse
import math
import random
from dataclasses import replace

import mujoco

import run
import scene

P = scene.SCENARIOS.get("single")
if P is None:
    raise SystemExit("loading.py tested the loading port of the tube design. ../../docs/06_cad/01_single is now "
                     "the rail dispenser, which is filled from the top: see rail.py.")
MM = scene.MM

SPEEDS = (20.0, 50.0, 100.0, 200.0, 400.0)   # fingertip speed, mm/s
FORCES = (0.05, 0.2, 1.0, 5.0)               # fingertip force limit, N (a capsule weighs 0.06 N)
HEIGHTS = (6.0, 16.0, 27.0)                  # where the fingertip touches, mm above the sill
PAUSE_S = 0.5                                # between one capsule and the next
SETTLE_S = 1.0                               # after the last capsule
TIP_R = 5.0                                  # fingertip radius, mm
OVERTRAVEL = 12.0                            # the fingertip keeps pushing this far past centre, mm
SIDEWAYS = 0.8                               # a capsule starts up to this far off the centre line, mm


def geometry(p):
    """Heights and distances of the loading port, in millimetres."""
    return {"sill": p.slot_sill_z, "mouth": p.slot_mouth_y,
            "start": p.slot_mouth_y + p.capsule_rim_d / 2 + 3.0}   # capsule centre before the push


def build(p=P, friction=0.3, force=1.0, push_h=16.0):
    """(model, data, info) for the module with a hand and a fingertip at its loading port.

    The tube and its port come from scene.py. Added here: the hand, a flat support
    level with the sill on which the capsule waits in front of the port, and the
    fingertip that pushes it in.
    """
    g = geometry(p)
    tx, ty = p.tube_xy
    xml = scene.build_slide_xml(p, friction, 0, "stacked")
    y0, y1 = g["mouth"], g["mouth"] + p.capsule_rim_d + 8.0
    hand = (f'<geom class="solid" type="box" group="3" '
            f'pos="{tx * MM:.6f} {(y0 + y1) / 2 * MM:.6f} {(g["sill"] - 1.5) * MM:.6f}" '
            f'size="{(p.capsule_rim_d / 2 + 5) * MM:.6f} {(y1 - y0) / 2 * MM:.6f} 0.0015"/>')
    reach = p.capsule_r(push_h) + TIP_R
    tip_start = g["start"] + reach + 2.0
    # Centred over the bore the capsule should fall; the finger pushes on a little, as a
    # person would, until it does or until the force limit stops it.
    travel = tip_start - (ty + reach) + OVERTRAVEL
    eye = ((tx - 150) * MM, (ty + 200) * MM, (g["sill"] + 90) * MM)
    target = (tx * MM, (ty + 15) * MM, (g["sill"] - 10) * MM)
    pusher = f"""
    <camera name="slot" pos="{eye[0]:.4f} {eye[1]:.4f} {eye[2]:.4f}" xyaxes="{scene.look_at(eye, target)}"/>
    <body name="pusher" pos="{tx * MM:.6f} {tip_start * MM:.6f} {(g['sill'] + push_h) * MM:.6f}">
      <joint name="pusher" type="slide" axis="0 -1 0" range="0 {travel * MM:.6f}" damping="0.2"/>
      <geom type="sphere" size="{TIP_R * MM}" mass="0.1" contype="0" conaffinity="1" group="1"
            rgba="0.9 0.3 0.3 1"/>
    </body>"""
    xml = xml.replace("</worldbody>", hand + pusher + "</worldbody>")
    xml = xml.replace("</actuator>", f'<velocity name="pusher" joint="pusher" kv="100" '
                                     f'forcerange="{-force} {force}"/></actuator>')
    model = mujoco.MjModel.from_xml_string(xml)
    data = mujoco.MjData(model)
    return model, data, dict(g, travel=travel)


def _capsules(model, p):
    """(body id, qpos address, qvel address) per capsule."""
    out = []
    for name in scene.capsule_names(p)[0]:
        b = model.body(name).id
        j = model.body_jntadr[b]
        out.append((b, model.jnt_qposadr[j], model.jnt_dofadr[j]))
    return out


def _put(data, q, v, pos, quat=(1, 0, 0, 0)):
    data.qpos[q:q + 7] = (*pos, *quat)
    data.qvel[v:v + 6] = 0


def _park(data, p, i, q, v):
    _put(data, q, v, (-0.2 - 0.05 * i, 0.25, p.ground_z * MM + 0.001))


def _in_tube(data, p, b, below_z):
    """Is the middle of capsule `b` inside the bore and lower than `below_z` (mm)?"""
    mid = data.xpos[b] + data.xmat[b].reshape(3, 3) @ (0, 0, p.capsule_h / 2 * MM)
    tx, ty = p.tube_xy
    return (math.hypot(mid[0] - tx * MM, mid[1] - ty * MM) < p.tube_inner_r * MM
            and mid[2] < below_z * MM)


def measure(model, data, p, bodies, on_step=None):
    """Tilt of each capsule in the tube (degrees) and the pad's error (g)."""
    tilts = [math.degrees(math.acos(min(1.0, abs(data.xmat[b][8])))) for b in bodies]
    steps = int(run.WEIGH_S / model.opt.timestep)
    total = 0.0
    for _ in range(steps):
        mujoco.mj_step(model, data)
        total += scene.pad_grams(model, data)
        if on_step:
            on_step(model, data)
    return tilts, abs(total / steps - len(bodies) * p.capsule_mass_g)


def trial(p=P, friction=0.3, speed=100.0, force=1.0, push_h=16.0, seed=0,
          pause=PAUSE_S, on_step=None, stop_after=None):
    """Push the capsules in one by one, then run the dispense cycles.

    Returns `loaded` and `refused` (capsules that did not end up in the tube), `tilts`
    and `pad_err` after the fill, and `single` / `jams` from the dispense cycles.
    """
    rng = random.Random(seed)
    model, data, g = build(p, friction, force, push_h)
    dt = model.opt.timestep
    caps = _capsules(model, p)
    push_q = model.joint("pusher").qposadr[0]
    push_v = model.joint("pusher").dofadr[0]
    tx, _ = p.tube_xy
    for i, (_, q, v) in enumerate(caps):
        _park(data, p, i, q, v)

    def steps(seconds):
        for _ in range(int(seconds / dt)):
            mujoco.mj_step(model, data)
            if on_step:
                on_step(model, data)

    steps(0.2)
    loaded, refused = [], 0
    for i, (b, q, v) in enumerate(caps[:stop_after]):
        yaw = rng.uniform(0, 2 * math.pi)
        _put(data, q, v, ((tx + rng.uniform(-SIDEWAYS, SIDEWAYS)) * MM, g["start"] * MM,
                          (g["sill"] + 0.3) * MM), (math.cos(yaw / 2), 0, 0, math.sin(yaw / 2)))
        data.ctrl[1] = speed * MM
        give_up = data.time + g["travel"] / speed + 0.6
        while data.time < give_up and data.qpos[push_q] < (g["travel"] - 0.5) * MM:
            steps(1.5 * dt)         # one step
        data.ctrl[1] = 0.0         # the finger comes straight back out
        data.qpos[push_q] = 0.0
        data.qvel[push_v] = 0.0
        steps(pause)
        if _in_tube(data, p, b, g["sill"]):
            loaded.append(b)
        else:                       # still in the slot: the user takes it back
            refused += 1
            _park(data, p, i, q, v)
    steps(SETTLE_S)
    tilts, pad_err = measure(model, data, p, loaded, on_step)
    out = {"loaded": len(loaded), "refused": refused, "tilts": tilts, "pad_err": pad_err,
           "single": 0, "jams": 0, "model": model, "data": data}
    if loaded and stop_after is None:
        r = run.run_trial(p, friction, seed=seed, cycles=len(loaded), built=(model, data),
                          on_step=on_step)
        out["single"] = sum(1 for k in r["per_cycle"] if k == 1)
        out["jams"] = len(r["jams"])
    return out


def top_drop(p=P, friction=0.3, seed=0):
    """The comparison: capsules dropped in from the top, tilted and either way up."""
    model, data = scene.build(p, friction, seed, loading="dropped")
    for _ in range(int(run.DROP_SETTLE_S / model.opt.timestep)):
        mujoco.mj_step(model, data)
    bodies = [b for b, _, _ in _capsules(model, p)]
    tilts, pad_err = measure(model, data, p, bodies)
    r = run.run_trial(p, friction, seed=seed, built=(model, data))
    return {"loaded": len(bodies), "refused": 0, "tilts": tilts, "pad_err": pad_err,
            "single": sum(1 for k in r["per_cycle"] if k == 1), "jams": len(r["jams"])}


def summary(results, offered):
    tilts = [t for r in results for t in r["tilts"]]
    loaded = sum(r["loaded"] for r in results)
    return {"entered": f"{loaded}/{offered}",
            "tilt": f"{sum(tilts) / len(tilts):.1f} / {max(tilts):.1f}" if tilts else "-",
            "pad": f"{max(r['pad_err'] for r in results):.1f}",
            "single": f"{sum(r['single'] for r in results)}/{loaded}",
            "jams": str(sum(r["jams"] for r in results))}


COLUMNS = (("entered", "entered the tube"), ("tilt", "tilt, mean / max (deg)"),
           ("pad", "largest pad error (g)"), ("single", "released exactly one"), ("jams", "jammed cycles"))


def table(title, first, rows):
    print(f"\n{title}\n")
    print("| " + " | ".join([first] + [name for _, name in COLUMNS]) + " |")
    print("|" + "---|" * (len(COLUMNS) + 1))
    for label, s in rows:
        print("| " + " | ".join([label] + [s[key] for key, _ in COLUMNS]) + " |")


def _job(job):
    """One fill, in a worker process: `job` is (seed, keyword arguments), or (seed, None) for the top."""
    seed, kw = job
    r = top_drop(seed=seed) if kw is None else trial(seed=seed, **kw)
    return {k: v for k, v in r.items() if k not in ("model", "data")}


def sweep(seeds):
    import multiprocessing

    offered = seeds * P.n_capsules
    pool = multiprocessing.Pool()

    def many(**kw):
        return summary(pool.map(_job, [(s, kw) for s in range(seeds)]), offered)

    table("Dropped in from the top (tilted, either way up)", "loading",
          [("top", summary(pool.map(_job, [(s, None) for s in range(seeds)]), offered))])
    table("Side slot: push speed and force (fingertip at mid height)", "speed (mm/s), force (N)",
          [(f"{int(v)}, {f}", many(speed=v, force=f)) for v in SPEEDS for f in FORCES])
    table("Side slot: where the fingertip pushes (100 mm/s, 1 N)", "height above the sill (mm)",
          [(f"{int(h)}", many(push_h=h)) for h in HEIGHTS])
    table("Side slot: roof clearance (100 mm/s, 1 N)", "roof above the capsule (mm)",
          [(f"{c:g}", many(p=replace(P, slot_roof_clear=c))) for c in (1.0, 2.0, 5.0, 10.0)])
    table("Side slot: play around the capsule's outline (100 mm/s, 1 N)", "play (mm)",
          [(f"{c:g}", many(p=replace(P, slot_clear=c))) for c in (0.5, 1.0, 1.4)])
    table("Side slot: tunnel length (100 mm/s, 1 N)", "tunnel in front of the tube (mm)",
          [(f"{t:g}", many(p=replace(P, slot_tunnel=t))) for t in (0.0, 12.0, 25.0)])
    table("Side slot: time between capsules (100 mm/s, 1 N)", "pause (s)",
          [(f"{t:g}", many(pause=t)) for t in (0.1, 0.5)])
    table("Side slot: friction (100 mm/s, 1 N)", "friction coefficient",
          [(f"{f:g}", many(friction=f)) for f in (0.15, 0.3, 0.5)])


def view(args):
    import time

    import mujoco.viewer

    state = {"viewer": None, "n": 0, "t0": None}

    def on_step(model, data):
        if state["viewer"] is None:
            state["viewer"] = mujoco.viewer.launch_passive(model, data)
            state["t0"] = time.time() - data.time
        state["n"] += 1
        if state["n"] % 20:
            return True
        viewer = state["viewer"]
        if not viewer.is_running():
            raise KeyboardInterrupt
        viewer.sync()
        lag = data.time - (time.time() - state["t0"])
        if lag > 0:
            time.sleep(lag)
        return True

    try:
        r = trial(speed=args.speed, force=args.force, push_h=args.height, seed=args.seed, on_step=on_step)
    except KeyboardInterrupt:
        return
    print({k: v for k, v in r.items() if k not in ("model", "data")})
    while state["viewer"].is_running():
        state["viewer"].sync()
        time.sleep(0.05)


def render(path, args):
    r = trial(speed=args.speed, force=args.force, push_h=args.height, seed=args.seed, stop_after=3)
    model, data = r["model"], r["data"]
    for i, (_, q, v) in enumerate(_capsules(model, P)[3:4]):   # one more, waiting at the tunnel
        g = geometry(P)
        _put(data, q, v, (P.tube_xy[0] * MM, g["start"] * MM, (g["sill"] + 0.3) * MM))
    mujoco.mj_forward(model, data)
    with mujoco.Renderer(model, 960, 1280) as renderer:
        renderer.update_scene(data, camera="slot")
        run.write_png(path, renderer.render())
    print("wrote", path)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--seeds", type=int, default=5, help="random fills per setting")
    ap.add_argument("--view", action="store_true", help="watch one fill in a window")
    ap.add_argument("--render", metavar="PNG", help="save a picture of the slot and exit")
    ap.add_argument("--speed", type=float, default=100.0, help="fingertip speed, mm/s")
    ap.add_argument("--force", type=float, default=1.0, help="fingertip force limit, N")
    ap.add_argument("--height", type=float, default=16.0, help="fingertip height above the sill, mm")
    ap.add_argument("--seed", type=int, default=0)
    args = ap.parse_args()
    if args.view:
        view(args)
    elif args.render:
        render(args.render, args)
    else:
        sweep(args.seeds)


if __name__ == "__main__":
    main()
