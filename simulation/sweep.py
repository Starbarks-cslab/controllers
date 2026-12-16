"""Vary one setting at a time and count how the dispense cycles end.

    python sweep.py                     every table, 5 random fills per value
    python sweep.py --seeds 10          more random fills per value
    python sweep.py --scenario dual --only loading      just the table comparing how the tubes are filled
    python sweep.py --scenario dual --loading stacked   neatly stacked tubes in the other tables

--scenario single (the default, and the current design) runs the sweep in rail.py: its
loadings are stacked and dropped (the default), and it has no --only. --scenario dual
is the earlier two-tube module, kept for history; the rest of this text describes it.

Every row is `seeds` trials of one full module. A cycle is "single" when it released
exactly one capsule, "multi" when it released more, "none" when it released nothing.
"jam" counts cycles in which the disc or plate did not reach a target, "wrong" counts
capsules that came from a tube that was not asked for, and "stray" counts capsules
that ended up outside a tube without being dispensed.
"""

import argparse
import dataclasses
import os
from concurrent.futures import ProcessPoolExecutor

import run
import scene

# name -> (how the value is applied, field, values). The nominal value is marked in the table.
SWEEPS = {
    "loading: how the tubes are filled":
        ("loading", None, list(scene.LOADINGS)),
    "disc_extra_t (mm): disc or plate thickness minus capsule height":
        ("param", "disc_extra_t", [-2.5, -2.0, -1.5, -1.0, -0.5, 0.0, 0.5]),
    "tube_gap (mm): air gap between disc or plate and tube end":
        ("param", "tube_gap", [1.0, 1.5, 2.0, 2.5, 3.5]),
    "pocket_extra (mm): pocket radius minus tube inner radius":
        ("param", "pocket_extra", [0.0, 2.0, 4.0, 6.0]),
    "clearance (mm): radial play of the rim in the tube":
        ("param", "clearance", [0.75, 1.5, 2.5]),
    "pocket_chamfer (mm): chamfer on the top edge of the pocket":
        ("param", "pocket_chamfer", [0.0, 1.5, 3.0]),
    "speed: fraction of the servo's rated speed":
        ("speed", None, [0.1, 0.25, 0.5, 1.0]),
    "friction: coefficient between all surfaces":
        ("friction", None, [0.15, 0.3, 0.5]),
}
FRICTION = 0.3


def field_for(p, field):
    """The single-tube module has a plate where the two-tube one has a disc."""
    return field if hasattr(p, field) else field.replace("disc_", "plate_")


def trial(job):
    scenario, kind, field, value, seed, loading = job
    p = scene.SCENARIOS[scenario]
    kwargs = {"friction": FRICTION, "speed_scale": scene.speed_fraction(p), "loading": loading}
    if kind == "param":
        p = dataclasses.replace(p, **{field_for(p, field): value})
    elif kind == "speed":
        kwargs["speed_scale"] = value
    elif kind == "friction":
        kwargs["friction"] = value
    else:
        kwargs["loading"] = value
    r = run.run_trial(p, seed=seed, strict=False, **kwargs)
    return {"per_cycle": r["per_cycle"], "jams": len(r["jams"]), "wrong": r["wrong"],
            "stray": r["stray"]}


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--scenario", choices=["single", *scene.SCENARIOS], default="single",
                    help="which module: single (capsules in rails, see rail.py; the default) or dual "
                         "(two tubes, an earlier design)")
    ap.add_argument("--seeds", type=int, default=5)
    ap.add_argument("--loading", choices=scene.LOADINGS, default=None,
                    help="how the module is filled in every table except the loading one "
                         "(default: dropped for single, mixed for dual)")
    ap.add_argument("--only", metavar="WORD", help="only the tables whose title starts with WORD (dual)")
    args = ap.parse_args()
    if args.scenario == "single":
        import rail

        loading = args.loading or "dropped"
        if loading not in rail.LOADINGS:
            ap.error(f"--scenario single is filled {' or '.join(rail.LOADINGS)}, not {loading}")
        if args.only:
            ap.error("--only is for --scenario dual")
        problems = rail.P.check()
        if problems:
            raise SystemExit("inconsistent dimensions: " + "; ".join(problems))
        return rail.sweep(args.seeds, loading)
    args.loading = args.loading or "mixed"

    base = scene.SCENARIOS[args.scenario]
    sweeps = {title: spec for title, spec in SWEEPS.items()
              if not args.only or title.startswith(args.only)}
    jobs = [(args.scenario, kind, field, value, seed, args.loading)
            for kind, field, values in sweeps.values()
            for value in values
            for seed in range(args.seeds)]
    with ProcessPoolExecutor(max_workers=max(1, (os.cpu_count() or 2) - 1)) as pool:
        results = dict(zip(jobs, pool.map(trial, jobs)))

    nominal = {"speed": scene.speed_fraction(base), "friction": FRICTION, "loading": None}
    for title, (kind, field, values) in sweeps.items():
        usual = getattr(base, field_for(base, field)) if kind == "param" else nominal[kind]
        print(f"\n{title}\n")
        print("| value | cycles | single | multi | none | jam | wrong | stray |")
        print("|---|---|---|---|---|---|---|---|")
        for value in values:
            rows = [results[(args.scenario, kind, field, value, s, args.loading)]
                    for s in range(args.seeds)]
            cycles = [n for r in rows for n in r["per_cycle"]]
            single = sum(1 for n in cycles if n == 1)
            label = f"**{value}** (nominal)" if value == usual else f"{value}"
            print(f"| {label} | {len(cycles)} | {single} ({100 * single // len(cycles)}%) "
                  f"| {sum(1 for n in cycles if n > 1)} | {sum(1 for n in cycles if n == 0)} "
                  f"| {sum(r['jams'] for r in rows)} | {sum(r['wrong'] for r in rows)} "
                  f"| {sum(r['stray'] for r in rows)} |")


if __name__ == "__main__":
    main()
