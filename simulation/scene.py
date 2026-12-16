"""Build the MuJoCo model of a dispenser from ../../docs/06_cad/<variant>/params.py.

MuJoCo works in metres and collides a mesh as its convex hull, so a tube or a disc
with a pocket cannot be loaded as one mesh: it would behave as a solid block. Each
hollow part is therefore split here into convex wedges around its hole. The STL
files exported by the CAD build are used only as the picture.
"""

import importlib.util
import math
import os
import random

import mujoco
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
CAD_ROOT = os.path.abspath(os.environ.get("DISPENSER_CAD", os.path.join(
    HERE, "..", "..", "docs", "06_cad")))
if not os.path.isdir(CAD_ROOT):
    raise SystemExit(f"CAD directory not found: {CAD_ROOT}. Set DISPENSER_CAD to docs/06_cad.")
CAD = {"single": os.path.join(CAD_ROOT, "01_single"),  # one folder per variant
       "dual": os.path.join(CAD_ROOT, "02_dual")}


def _load(variant):
    spec = importlib.util.spec_from_file_location(f"params_{variant}",
                                                  os.path.join(CAD[variant], "params.py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module.P


SCENARIOS = {v: _load(v) for v in CAD if os.path.exists(os.path.join(CAD[v], "params.py"))}
# The single module is now the rail dispenser, which rail.py simulates: this file
# only builds the sliding-plate and disc mechanisms.
SCENARIOS = {v: p for v, p in SCENARIOS.items() if getattr(p, "mechanism", "disc") != "rail"}
P = SCENARIOS["dual"]  # the default


def is_slide(p):
    """The single-tube module moves a sliding plate; the two-tube one turns a disc."""
    return getattr(p, "mechanism", "disc") == "slide"


def speed_fraction(p):
    """Commanded speed as a fraction of the servo's rated speed."""
    return p.plate_speed_fraction if is_slide(p) else p.disc_speed_fraction

MM = 0.001
WEDGES = 32             # convex pieces per hollow part
STRIPS = 16             # convex pieces across the sliding plate's shelf
PRINT_DENSITY = 400.0   # kg/m3, PLA at a typical infill

# How each tube is filled:
#   stacked  every capsule upright and the same way up (as the design intends)
#   mixed    upright, but each one randomly rim up or rim down
#   dropped  randomly rim up or down and tilted up to MAX_TILT_DEG, as if dropped in by hand
LOADINGS = ("stacked", "mixed", "dropped")
MAX_TILT_DEG = 18.0     # about the most a capsule can lean inside the tube
DROP_SPACING = 15.0     # extra room (mm) between capsules that start tilted
DROP_FUNNEL = 150.0     # the tube is this much taller (mm) while they fall in
PORT_STRIP = 3.0        # widest convex piece (mm) beside the bore in the loading port


def _quat_mul(a, b):
    aw, ax, ay, az = a
    bw, bx, by, bz = b
    return (aw * bw - ax * bx - ay * by - az * bz,
            aw * bx + ax * bw + ay * bz - az * by,
            aw * by - ax * bz + ay * bw + az * bx,
            aw * bz + ax * by - ay * bx + az * bw)


def wedges(plate_c, plate_r, hole_c, hole_r, z0, z1, chamfer=0.0, n=WEDGES):
    """Split a round plate with a round hole into `n` convex wedges around the hole.

    Returns one vertex list (mm) per wedge. `chamfer` bevels the top edge of the hole.
    """
    ox, oy = hole_c[0] - plate_c[0], hole_c[1] - plate_c[1]
    inner = hole_r / math.cos(math.pi / n)  # the flat sides touch the hole, never enter it

    def reach(a):  # distance from the hole centre to the plate edge in direction a
        b = ox * math.cos(a) + oy * math.sin(a)
        return -b + math.sqrt(b * b - (ox * ox + oy * oy - plate_r * plate_r))

    pieces = []
    for i in range(n):
        verts = []
        for a in (2 * math.pi * i / n, 2 * math.pi * (i + 1) / n):
            dx, dy = math.cos(a), math.sin(a)

            def at(r, z):
                return (hole_c[0] + r * dx, hole_c[1] + r * dy, z)

            outer = reach(a)
            verts += [at(outer, z0), at(outer, z1), at(inner, z0)]
            if chamfer > 0:
                verts += [at(inner, z1 - chamfer), at(inner + chamfer, z1)]
            else:
                verts.append(at(inner, z1))
        pieces.append(verts)
    return pieces


def _vertex_attr(verts):
    return " ".join(f"{c * MM:.6f}" for v in verts for c in v)


def look_at(eye, target):
    """MuJoCo camera `xyaxes` for a camera at `eye` looking at `target`, upright."""
    f = [t - e for t, e in zip(target, eye)]
    n = math.sqrt(sum(c * c for c in f))
    f = [c / n for c in f]
    x = [f[1], -f[0], 0.0]  # f x up
    n = math.hypot(x[0], x[1])
    x = [c / n for c in x]
    y = [x[1] * f[2] - x[2] * f[1], x[2] * f[0] - x[0] * f[2], x[0] * f[1] - x[1] * f[0]]
    return " ".join(f"{c:.4f}" for c in x + y)


def capsule_names(p):
    """Body names of the capsules, one list per tube, bottom capsule first."""
    return [[f"capsule_{t}_{i}" for i in range(p.n_capsules)] for t in range(p.n_tubes)]


def _capsule_body(p):
    """The mesh asset for the capsule's body, and the height of the rim's middle.

    The body is a tapered side and a cone with a flat top (`p.capsule_profile`); it
    bulges nowhere, so one convex mesh is exact.
    """
    n = 24
    rings = p.capsule_profile()
    rim_z = p.capsule_rim_t / 2
    if p.capsule_rim_up:
        rings = [(r, p.capsule_h - h) for r, h in rings]
        rim_z = p.capsule_h - rim_z
    body = []
    for r, z in rings:
        body += [(r * math.cos(2 * math.pi * k / n), r * math.sin(2 * math.pi * k / n), z)
                 for k in range(n)]
    return f'<mesh name="capsule_body" vertex="{_vertex_attr(body)}"/>', rim_z


def _capsules(p, rng, loading, rim_z, floors, picture):
    """One free body per capsule. `floors` is the height each tube's stack starts at."""
    rim_mass = 0.1 * p.capsule_mass_g / 1000
    body_mass = 0.9 * p.capsule_mass_g / 1000
    capsules = []
    for names, floor_z, (tx, ty) in zip(capsule_names(p), floors, p.tubes_xy):
        for i, name in enumerate(names):
            # Slightly apart and off-centre, so they settle instead of starting in contact.
            x = (tx + rng.uniform(-0.5, 0.5)) * MM
            y = (ty + rng.uniform(-0.5, 0.5)) * MM
            yaw = rng.uniform(0, 2 * math.pi)
            quat = (math.cos(yaw / 2), 0.0, 0.0, math.sin(yaw / 2))
            spacing = p.capsule_h + (DROP_SPACING if loading == "dropped" else 1.0)
            z = floor_z + 0.5 + i * spacing
            if loading != "stacked" and rng.random() < 0.5:
                quat = _quat_mul(quat, (0.0, 1.0, 0.0, 0.0))  # upside down
                z += p.capsule_h                                 # the body origin is now on top
            if loading == "dropped":
                tilt = math.radians(rng.uniform(0, MAX_TILT_DEG))
                lean = rng.uniform(0, 2 * math.pi)
                quat = _quat_mul((math.cos(tilt / 2), math.sin(tilt / 2) * math.cos(lean),
                                  math.sin(tilt / 2) * math.sin(lean), 0.0), quat)
                z += DROP_SPACING / 2
            z *= MM
            capsules.append(f"""
    <body name="{name}" pos="{x:.6f} {y:.6f} {z:.6f}" quat="{quat[0]:.6f} {quat[1]:.6f} {quat[2]:.6f} {quat[3]:.6f}">
      <freejoint/>
      <geom class="capsule" type="cylinder" size="{p.capsule_rim_d / 2 * MM} {p.capsule_rim_t / 2 * MM}"
            pos="0 0 {rim_z * MM}" mass="{rim_mass}"/>
      <geom class="capsule" type="mesh" mesh="capsule_body" mass="{body_mass}"/>
      {picture}
    </body>""")
    return capsules


def _prism(outline, z0, z1):
    return [(x, y, z) for x, y in outline for z in (z0, z1)]


def has_port(p):
    """Does the tube have a loading port in its side (and a closed top)?"""
    return hasattr(p, "slot_tunnel")


def tube_with_port(p):
    """Convex pieces (mm) of the single-tube module's tube: closed on top, with the
    loading port in its front.

    Below the sill the tube is a plain ring. Beside and above the opening, the port is
    cut into strips that each start on the bore, so that no piece reaches into it. The
    opening follows the capsule's outline in steps (`p.slot_steps`). The gusset under
    the sill is left out: nothing touches it.
    """
    tx, ty = p.tube_xy
    ri, ro, w, mouth = p.tube_inner_r, p.tube_outer_r, p.slot_outer_hx, p.slot_mouth_y
    sill, top = p.slot_sill_z, p.slot_top_z

    def beside_bore(x0, x1, z0, z1):
        """Material between x0 and x1, from the bore to the front of the port."""
        n = max(1, math.ceil((x1 - x0) / PORT_STRIP))
        out = []
        for i in range(n):
            xs = (x0 + (x1 - x0) * i / n, x0 + (x1 - x0) * (i + 1) / n)
            outline = [(tx + x, ty + math.sqrt(max(ri * ri - x * x, 0.0))) for x in xs]
            outline += [(tx + xs[1], mouth), (tx + xs[0], mouth)]
            out.append(_prism(outline, z0, z1))
        return out

    pieces = wedges(p.tube_xy, ro, p.tube_xy, ri, p.tube_z0, sill)
    pieces += beside_bore(-w, w, sill - p.slot_sill_t, sill)                     # the sill
    # Behind the opening the wall goes on up to the cap.
    half = math.asin(p.slot_hw / ri)   # the opening, as an angle each side of straight ahead
    pieces += [piece for i, piece in enumerate(wedges(p.tube_xy, ro, p.tube_xy, ri, sill, top))
               if abs((i + 0.5) * 2 * math.pi / WEDGES - math.pi / 2) >= half + math.pi / WEDGES]
    for z0, z1, r in p.slot_steps():                                              # both sides of the opening
        pieces += beside_bore(r, w, z0, z1) + beside_bore(-w, -r, z0, z1)
    pieces.append(_prism([(tx - w, ty), (tx + w, ty), (tx + w, mouth), (tx - w, mouth)], top, p.tube_z1))
    pieces.append(_prism([(tx + ro * math.cos(2 * math.pi * k / WEDGES), ty + ro * math.sin(2 * math.pi * k / WEDGES))
                          for k in range(WEDGES)], top, p.tube_z1))               # the cap
    return pieces


def build_slide_xml(p, friction=0.3, seed=0, loading="stacked"):
    """MJCF text for the single-tube module: a plate with one pocket slides under the tube.

    The servo turns the horn (joint `servo`, its angle from rest). A link joins the
    horn's crank pin to the pin under the plate. The plate is free to move forward,
    sideways and to turn in the plane; the two rails keep it straight, so the
    sideways pull of the link rubs it against them as in the real module.
    """
    rng = random.Random(seed)
    export = os.path.join(CAD[p.variant], "export" + p.suffix)
    pictured = ("tube", "plate", "capsule", "housing", "lid", "stand", "pad", "servo", "load_cell",
                "horn", "link")
    visuals = p == SCENARIOS.get(p.variant) and all(
        os.path.exists(os.path.join(export, part + ".stl")) for part in pictured)
    hidden = 3 if visuals else 0  # geom group of the collision shapes

    tx, ty = p.tube_xy
    # Capsules can only be dropped in from above through an open top, so that loading
    # gets a plain tube, taller while they fall. Otherwise the tube is the printed one.
    port = has_port(p) and loading != "dropped"
    tube_top = p.tube_z1 + (DROP_FUNNEL if loading == "dropped" else 0.0)
    tube = tube_with_port(p) if port else wedges(p.tube_xy, p.tube_outer_r, p.tube_xy, p.tube_inner_r,
                                                 p.tube_z0, tube_top)
    # The shelf behind the pocket, cut into strips along the travel. Each strip ends on
    # the ring around the pocket, so its hull only reaches into the ring's own wall.
    r = p.block_r
    shelf = []
    for i in range(STRIPS):
        xs = [-r + 2 * r * (i + k / 2) / STRIPS for k in range(3)]
        reach = [math.sqrt(max(r * r - x * x, 0.0)) for x in xs]
        outline = [(x, ty - p.stroke - d) for x, d in zip(xs, reach)]
        outline += [(xs[0], ty - reach[0]), (xs[2], ty - reach[2])]
        shelf.append(_prism(outline, p.shelf_z0, p.plate_z1))
    # The pad: a disc cut straight at the front.
    half = math.acos(min(1.0, (p.pad_front_y - ty) / p.pad_r))
    pad = [(tx + p.pad_r * math.sin(a), ty + p.pad_r * math.cos(a))
           for a in (half + (2 * math.pi - 2 * half) * k / 40 for k in range(41))]
    # The stand's base: a wedge the dispensed capsule lands on.
    so = p.stand_hx
    base = [(x, y, z) for x in (-so, so)
            for y, z in ((p.stand_back_y, p.ground_z), (p.stand_back_y, p.stand_base_top(p.stand_back_y)),
                         (p.stand_base_y, p.ground_z), (p.stand_base_y, p.stand_base_top(p.stand_base_y)))]
    hollow = {
        "floor": wedges((0.0, 0.0), 2 * p.housing_hx + p.stroke, p.exit_xy, p.exit_r,
                        p.floor_bottom_z, p.floor_top_z),
        "tube0": tube,
        "plate": wedges(p.tube_xy, r, p.tube_xy, p.pocket_r, p.plate_z0, p.plate_z1,
                        chamfer=p.pocket_chamfer) + shelf,
        "pad": [_prism(pad, p.pad_top_z - p.pad_t, p.pad_top_z)],
        "base": [base],
    }
    assets = [f'<mesh name="{part}_{i}" vertex="{_vertex_attr(verts)}"/>'
              for part, pieces in hollow.items() for i, verts in enumerate(pieces)]
    capsule_mesh, rim_z = _capsule_body(p)
    assets.append(capsule_mesh)
    if visuals:
        for part in pictured:
            path = os.path.join(export, part + ".stl").replace(os.sep, "/")
            assets.append(f'<mesh name="v_{part}" file="{path}" scale="{MM} {MM} {MM}" inertia="shell"/>')

    def solid(part, density=None, name=False, shown=False):
        extra = f' density="{density}"' if density else ""
        extra += ' group="1"' if shown else ""
        return "\n".join(f'<geom class="solid" type="mesh" mesh="{part}_{i}"{extra}'
                         + (f' name="{part}"' if name else "") + "/>"
                         for i in range(len(hollow[part])))

    def visual(part, rgba):
        return f'<geom class="visual" type="mesh" mesh="v_{part}" rgba="{rgba}"/>' if visuals else ""

    capsules = _capsules(p, rng, loading, rim_z, [p.pad_top_z], visual("capsule", "0.42 0.24 0.11 1"))
    colours = {"stand": "0.10 0.10 0.11 1", "pad": "0.25 0.70 0.50 1", "servo": "0.18 0.37 0.69 1",
               "load_cell": "0.79 0.80 0.82 1", **({"tube": "0.6 0.75 0.9 0.35"} if port or not has_port(p) else {}),
               "housing": "0.91 0.90 0.87 0.3", "lid": "0.91 0.90 0.87 0.3"}
    structure = "\n".join(visual(part, rgba) for part, rgba in colours.items())
    # Crank and link, as they stand at rest. The meshes are in world coordinates, so
    # each picture is moved back by its body's position.
    cx, cy = p.crank_pin(0.0)
    mid_z = (p.link_z0 + p.link_z1) / 2
    shaft = (p.shaft_x * MM, p.shaft_y * MM, 0.0)
    crank = ((cx - p.shaft_x) * MM, (cy - p.shaft_y) * MM, 0.0)   # in the horn's frame
    pin = ((p.pin_x - cx) * MM, (p.pin_y - cy) * MM, mid_z * MM)  # in the link's frame

    def at(part, rgba, x, y):
        return (f'<geom class="visual" type="mesh" mesh="v_{part}" rgba="{rgba}" '
                f'pos="{-x:.6f} {-y:.6f} 0"/>') if visuals else ""

    # Rails: a block each side of the plate. Only the plate's guide touches them.
    hx, ri = p.block_r + p.rail_gap, p.housing_inner_hx
    rails = "\n".join(
        f'<geom class="rail" type="box" pos="{s * (hx + ri) / 2 * MM:.6f} {(p.housing_yb + p.housing_yf) / 2 * MM:.6f} '
        f'{(p.floor_top_z + p.plate_z1) / 2 * MM:.6f}" size="{(ri - hx) / 2 * MM:.6f} '
        f'{(p.housing_yf - p.housing_yb) / 2 * MM:.6f} {(p.plate_z1 - p.floor_top_z) / 2 * MM:.6f}"/>'
        for s in (-1, 1))
    guide = (f'<geom class="guide" type="box" pos="0 {(ty - p.stroke / 2) * MM:.6f} '
             f'{(p.shelf_z0 + p.plate_z1) / 2 * MM:.6f}" size="{r * MM:.6f} {p.stroke / 2 * MM:.6f} '
             f'{p.shelf_t / 2 * MM:.6f}"/>')
    centre = f"0 {(ty - p.stroke / 2) * MM:.6f} 0"
    target = (0.0, 0.0, (p.ground_z + p.tube_z1) / 2 * MM)
    span = (p.tube_z1 - p.ground_z) * MM
    eye = (-0.9 * span, 1.0 * span, target[2] + 0.25 * span)
    return f"""
<mujoco model="capsule_dispenser_{p.name}_{p.variant}">
  <compiler angle="radian"/>
  <option timestep="0.0005" integrator="implicitfast" cone="elliptic"/>
  <visual>
    <global offwidth="1280" offheight="960"/>
    <map znear="0.01"/>
  </visual>
  <default>
    <geom friction="{friction} 0.005 0.0001" solref="0.004 1"/>
    <default class="solid">
      <geom contype="0" conaffinity="1" group="{hidden}" rgba="0.6 0.7 0.8 0.5"/>
    </default>
    <default class="capsule">
      <geom contype="1" conaffinity="1" group="{hidden}" rgba="0.55 0.35 0.15 1"/>
    </default>
    <default class="visual">
      <geom contype="0" conaffinity="0" group="1" density="0"/>
    </default>
    <default class="rail">
      <geom contype="2" conaffinity="0" group="{hidden}" rgba="0.5 0.5 0.55 0.5"/>
    </default>
    <default class="guide">
      <geom contype="0" conaffinity="2" group="3" density="0"/>
    </default>
  </default>
  <asset>
    {chr(10).join(assets)}
  </asset>
  <worldbody>
    <light pos="-0.3 0.5 0.8" dir="0.3 -0.5 -0.8" diffuse="0.8 0.8 0.8" castshadow="true"/>
    <light pos="0.4 -0.3 0.5" dir="-0.4 0.3 -0.6" diffuse="0.35 0.35 0.35" castshadow="false"/>
    <camera name="overview" pos="{eye[0]:.4f} {eye[1]:.4f} {eye[2]:.4f}" xyaxes="{look_at(eye, target)}"/>
    <geom name="table" type="plane" size="0.5 0.5 0.01" pos="0 0 {p.ground_z * MM:.4f}" conaffinity="1"
          contype="0" rgba="0.82 0.82 0.80 1"/>
    {structure}
    {solid("floor")}
    {solid("tube0", shown=has_port(p) and not port)}
    {solid("pad", name=True)}
    {solid("base")}
    {rails}
    <body name="plate">
      <joint name="plate" type="slide" axis="0 1 0" damping="0.05"/>
      <joint name="plate_side" type="slide" axis="1 0 0" pos="{centre}" damping="0.05"/>
      <joint name="plate_turn" type="hinge" axis="0 0 1" pos="{centre}" damping="0.00001"/>
      {solid("plate", PRINT_DENSITY)}
      {guide}
      {visual("plate", "0.85 0.65 0.29 1")}
    </body>
    <body name="horn" pos="{shaft[0]:.6f} {shaft[1]:.6f} 0">
      <joint name="servo" type="hinge" axis="0 0 -1" armature="0.00001" damping="0.0005"/>
      <inertial pos="{crank[0] / 2:.6f} {crank[1] / 2:.6f} {p.horn_z0 * MM:.6f}" mass="0.001"
                diaginertia="1e-7 1e-7 1e-7"/>
      {at("horn", "0.70 0.71 0.73 1", shaft[0], shaft[1])}
      <body name="link" pos="{crank[0]:.6f} {crank[1]:.6f} 0">
        <joint name="crank_pin" type="hinge" axis="0 0 1"/>
        <inertial pos="{pin[0] / 2:.6f} {pin[1] / 2:.6f} {pin[2]:.6f}" mass="0.001" diaginertia="1e-7 1e-7 1e-7"/>
        {at("link", "0.85 0.33 0.31 1", cx * MM, cy * MM)}
      </body>
    </body>
    {"".join(capsules)}
  </worldbody>
  <equality>
    <connect name="plate_pin" body1="link" body2="plate" anchor="{pin[0]:.6f} {pin[1]:.6f} {pin[2]:.6f}"
             solref="0.001 1" solimp="0.99 0.999 0.0001"/>
  </equality>
  <actuator>
    <position name="servo" joint="servo" kp="8" kv="0.05"
              forcerange="{-p.servo_torque_nm:.4f} {p.servo_torque_nm:.4f}"/>
  </actuator>
</mujoco>
"""


def pad_grams(model, data):
    """What the load cell under the pad reads right now: the weight pressing on the pad, in grams."""
    pad = model.geom("pad").id
    force = np.zeros(6)
    down = 0.0
    for i in range(data.ncon):
        contact = data.contact[i]
        if pad not in (contact.geom1, contact.geom2):
            continue
        mujoco.mj_contactForce(model, data, i, force)
        world = contact.frame.reshape(3, 3).T @ force[:3]
        down += world[2] if contact.geom1 == pad else -world[2]
    return abs(down) / 9.81 * 1000.0


def build_xml(p=P, friction=0.3, seed=0, loading="stacked"):
    """Return the MJCF text for parameters `p`, with every tube filled as `loading` says.

    The disc joint angle is 0 at the home angle (`p.home_angle_deg`).
    """
    if loading not in LOADINGS:
        raise ValueError(f"loading must be one of {LOADINGS}")
    if is_slide(p):
        return build_slide_xml(p, friction, seed, loading)
    rng = random.Random(seed)
    home = math.radians(p.home_angle_deg)
    # The STL pictures match only the unmodified scenario; a swept value shows the wedges.
    export = os.path.join(CAD[p.variant], "export" + p.suffix)
    pictured = ("tube", "disc", "floor", "capsule")
    visuals = p == SCENARIOS.get(p.variant) and all(
        os.path.exists(os.path.join(export, part + ".stl")) for part in pictured)
    hidden = 3 if visuals else 0  # geom group of the collision shapes

    tube_top = p.tube_z1 + (DROP_FUNNEL if loading == "dropped" else 0.0)
    hollow = {
        "floor": wedges((0, 0), p.floor_r, p.exit_xy, p.exit_r, -p.floor_t, 0.0),
        "disc": wedges((0, 0), p.disc_r, (p.track_r, 0.0), p.pocket_r, p.disc_z0, p.disc_z1,
                       chamfer=p.pocket_chamfer),
    }
    for t, xy in enumerate(p.tubes_xy):
        hollow[f"tube{t}"] = wedges(xy, p.tube_outer_r, xy, p.tube_inner_r, p.tube_z0, tube_top)

    assets = []
    for part, pieces in hollow.items():
        for i, verts in enumerate(pieces):
            assets.append(f'<mesh name="{part}_{i}" vertex="{_vertex_attr(verts)}"/>')
    capsule_mesh, rim_z = _capsule_body(p)
    assets.append(capsule_mesh)
    # The housing and the stand do not take part in the simulation (a dispensed capsule
    # falls straight through the exit channel to the table); they are only pictured,
    # so that the module stands on its stand instead of floating.
    structure = [part for part in ("housing", "stand_picture")
                 if visuals and os.path.exists(os.path.join(export, part + ".stl"))]
    if visuals:
        for part in (*pictured, *structure):
            path = os.path.join(export, part + ".stl").replace(os.sep, "/")
            assets.append(f'<mesh name="v_{part}" file="{path}" scale="{MM} {MM} {MM}" inertia="shell"/>')

    def solid(part, density=None):
        extra = f' density="{density}"' if density else ""
        return "\n".join(f'<geom class="solid" type="mesh" mesh="{part}_{i}"{extra}/>'
                         for i in range(len(hollow[part])))

    def visual(part, rgba, turn_deg=0.0):
        if not visuals:
            return ""
        a = math.radians(turn_deg) / 2
        return (f'<geom class="visual" type="mesh" mesh="v_{part}" rgba="{rgba}" '
                f'quat="{math.cos(a):.6f} 0 0 {math.sin(a):.6f}"/>')

    capsules = _capsules(p, rng, loading, rim_z, [0.0 if in_pocket else p.disc_z1 for in_pocket in p.preloaded],
                         visual("capsule", "0.55 0.35 0.15 1"))
    tubes = "\n".join(solid(f"tube{t}") + "\n" + visual("tube", "0.6 0.75 0.9 0.35", angle)
                      for t, angle in enumerate(p.tube_angles_deg))
    colours = {"housing": "0.91 0.90 0.87 1", "stand_picture": "0.17 0.17 0.19 1"}
    structure_geoms = "\n".join(visual(part, colours[part]) for part in structure)
    # The whole module, table to tube top, seen from the front and a little to the right.
    target = (0.0, 0.0, (p.ground_z + p.tube_z1) / 2 * MM)
    span = (p.tube_z1 - p.ground_z) * MM
    eye = (0.55 * span, 1.35 * span, target[2] + 0.35 * span)
    return f"""
<mujoco model="capsule_dispenser_{p.name}">
  <compiler angle="radian"/>
  <option timestep="0.0005" integrator="implicitfast" cone="elliptic"/>
  <visual>
    <global offwidth="1280" offheight="960"/>
    <map znear="0.01"/>
  </visual>
  <default>
    <geom friction="{friction} 0.005 0.0001" solref="0.004 1"/>
    <default class="solid">
      <geom contype="0" conaffinity="1" group="{hidden}" rgba="0.6 0.7 0.8 0.5"/>
    </default>
    <default class="capsule">
      <geom contype="1" conaffinity="1" group="{hidden}" rgba="0.55 0.35 0.15 1"/>
    </default>
    <default class="visual">
      <geom contype="0" conaffinity="0" group="1" density="0"/>
    </default>
  </default>
  <asset>
    {chr(10).join(assets)}
  </asset>
  <worldbody>
    <light pos="0.3 0.5 0.8" dir="-0.3 -0.5 -0.8" diffuse="0.8 0.8 0.8" castshadow="true"/>
    <light pos="-0.4 -0.3 0.5" dir="0.4 0.3 -0.6" diffuse="0.35 0.35 0.35" castshadow="false"/>
    <camera name="overview" pos="{eye[0]:.4f} {eye[1]:.4f} {eye[2]:.4f}" xyaxes="{look_at(eye, target)}"/>
    <geom name="table" type="plane" size="0.5 0.5 0.01" pos="0 0 {p.ground_z * MM:.4f}" conaffinity="1"
          contype="0" rgba="0.82 0.82 0.80 1"/>
    {structure_geoms}
    {solid("floor")}
    {visual("floor", "0.91 0.90 0.87 1")}
    {tubes}
    <body name="disc" quat="{math.cos(home / 2):.6f} 0 0 {math.sin(home / 2):.6f}">
      <joint name="disc" type="hinge" axis="0 0 1" damping="0.002"/>
      {solid("disc", PRINT_DENSITY)}
      {visual("disc", "0.9 0.6 0.2 1")}
    </body>
    {"".join(capsules)}
  </worldbody>
  <actuator>
    <position name="servo" joint="disc" kp="8" kv="0.12"
              forcerange="{-p.servo_torque_nm:.4f} {p.servo_torque_nm:.4f}"/>
  </actuator>
</mujoco>
"""


def build(p=P, friction=0.3, seed=0, strict=True, loading="stacked"):
    """Return (model, data) for parameters `p`.

    `strict=False` skips the dimension check, so that a sweep can show what happens
    with values the check would reject.
    """
    problems = p.check() if strict else []
    if problems:
        raise ValueError("inconsistent dimensions: " + "; ".join(problems))
    model = mujoco.MjModel.from_xml_string(build_xml(p, friction, seed, loading))
    return model, mujoco.MjData(model)
