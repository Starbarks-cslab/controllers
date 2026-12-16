"""Export the seed-1 stacked rail model for the native Windows bench."""
from pathlib import Path
import shutil
import xml.etree.ElementTree as ET

import mujoco
import rail


def export():
    p = rail.P
    root = ET.fromstring(rail.build_xml())
    assets = Path(__file__).resolve().parent / "assets"
    assets.mkdir(exist_ok=True)
    meshes = root.findall("./asset/mesh[@file]")
    if len(meshes) != len(rail.DRAWN):
        raise FileNotFoundError(f"Generate the single dispenser STL exports in {rail.EXPORT}")
    for mesh in meshes:
        source = Path(mesh.attrib["file"])
        shutil.copyfile(source, assets / source.name)
        mesh.set("file", source.name)
    root.find("./default/default[@class='capsule']/geom").set("group", "2")
    # Five integration steps per 2 ms HIL tick; offline sweeps retain 0.1 ms.
    root.find("option").set("timestep", "0.0004")
    root.find("./visual/global").attrib.update(offwidth="640", offheight="480")

    # Capture the exact settled state just before the first commanded motion.
    model = mujoco.MjModel.from_xml_string(rail.build_xml())
    data = mujoco.MjData(model)
    rail.run_trial(seed=1, built=(model, data), cycles=0)
    key = ET.SubElement(root, "keyframe")
    ET.SubElement(key, "key", name="loaded", qpos=" ".join(map(str, data.qpos)),
                  qvel=" ".join(map(str, data.qvel)))
    values = (p.n_capsules, p.capsule_mass_g * 1000, p.swing_deg,
              p.servo_speed_rad_s * p.rocker_speed_fraction, rail.DWELL_S,
              p.ir_beam_y * rail.MM, p.ir_z * rail.MM, p.dispensed_below_z * rail.MM)
    ET.SubElement(ET.SubElement(root, "custom"), "numeric", name="hil",
                  data=" ".join(map(str, values)))
    dest = assets / "rail.xml"
    ET.ElementTree(root).write(dest, encoding="utf-8")
    mujoco.MjModel.from_xml_path(str(dest))


if __name__ == "__main__":
    export()
