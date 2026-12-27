"""Export control hotspots from the pedal scenes' orthographic camera."""
from pathlib import Path
import sys

import bpy
from bpy_extras.object_utils import world_to_camera_view
from mathutils import Vector


def project(scene, point):
    uv = world_to_camera_view(scene, scene.camera, point)
    return f"{{{uv.x:.6f}f, {1-uv.y:.6f}f}}"


source, output = map(Path, sys.argv[sys.argv.index("--") + 1:])
rows = []
radii = []
switches = []
for index in range(18):
    bpy.ops.wm.open_mainfile(filepath=str(source.resolve() / f"pedal_{index:02d}.blend"))
    scene = bpy.context.scene
    objects = list(scene.objects)
    if index in (13, 14):
        treadle = next(obj for obj in objects if obj.name == "Hinged treadle")
        controls = [treadle.matrix_world @ Vector((0, -0.1, 0.15))]
        count = 2 if index == 13 else 4
        for i in range(count - 1):
            controls.append(Vector(((i - (count - 2) / 2) * 0.42, 1.24, 0.51)))
    else:
        prefix = "EQ slider track" if index == 5 else "Dial marker"
        controls = [obj.location for obj in sorted(objects, key=lambda o: o.name)
                    if obj.name == prefix or obj.name.startswith(prefix + ".")]
        if index != 5:
            controls = [Vector((obj.location.x, obj.location.y, 0.73)) for obj in sorted(objects, key=lambda o: o.name)
                        if obj.name == "Dial" or obj.name.startswith("Dial.")]
    dials = sorted((obj for obj in objects if obj.name == "Dial" or obj.name.startswith("Dial.")), key=lambda obj: obj.name)
    sizes = [obj.dimensions.x / (2 * scene.camera.data.ortho_scale) for obj in dials] if index not in (5, 13, 14) else [0] * len(controls)
    radii.append("    {{" + ", ".join(f"{r:.8f}f" for r in sizes) + "}}")
    feet = [obj for obj in objects if obj.name == "Footswitch" or obj.name.startswith("Footswitch.")]
    switches.append("    {{" + ", ".join(project(scene, Vector((obj.location.x, obj.location.y, 0.68))) for obj in feet) + "}}")
    assert len(controls) == [4, 5, 3, 3, 3, 5, 7, 3, 4, 4, 4, 4, 3, 2, 4, 2, 3, 4][index]
    rows.append("    {{" + ", ".join(project(scene, p) for p in controls) + "}}")
output.write_text("#pragma once\n\n#include <array>\n#include <juce_gui_basics/juce_gui_basics.h>\n\n"
                  "namespace mcamp\n{\n// Generated with tools/blender/export_pedal_controls.py.\n"
                  "inline const std::array<std::array<juce::Point<float>, 7>, 18> pedalControls {{\n"
                  + ",\n".join(rows) + "\n}};\n"
                  "inline constexpr std::array<std::array<float, 7>, 18> pedalCapRadii {{\n"
                  + ",\n".join(radii) + "\n}};\n"
                  "inline const std::array<std::array<juce::Point<float>, 2>, 18> pedalSwitches {{\n"
                  + ",\n".join(switches) + "\n}};\n}\n", encoding="utf-8")
