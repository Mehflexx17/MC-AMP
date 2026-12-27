"""Render editable MC AMP pedals in EffectType order."""

from pathlib import Path
import math
import sys

import bpy

sys.path.insert(0, str(Path(__file__).resolve().parent))
from render_gear import aim, box, cylinder, material


# Name, finish, enclosure width/depth, and control layout.
PEDALS = [
    ("Noise Gate", (0.10, 0.15, 0.2), 1.8, 2.2, (2, 2)),
    ("Compressor", (0.03, 0.32, 0.32), 2.2, 2.5, (3, 2)),
    ("Overdrive", (0.10, 0.34, 0.14), 1.7, 2.6, (2, 1)),
    ("Distortion", (0.67, 0.20, 0.03), 1.95, 2.5, (3,)),
    ("Fuzz", (0.32, 0.07, 0.38), 2.5, 2.1, (1, 2)),
    ("Graphic EQ", (0.20, 0.27, 0.37), 2.3, 2.5, (5,)),
    ("Parametric EQ", (0.45, 0.48, 0.51), 2.7, 2.4, (4, 3)),
    ("Chorus", (0.04, 0.28, 0.62), 1.65, 2.45, (1, 2)),
    ("Flanger", (0.20, 0.12, 0.58), 1.7, 2.8, (2, 2)),
    ("Phaser", (0.66, 0.25, 0.07), 2.15, 2.45, (1, 3)),
    ("Delay", (0.04, 0.36, 0.47), 2.3, 2.7, (2, 2)),
    ("Reverb", (0.09, 0.16, 0.38), 2.75, 2.4, (4,)),
    ("Tremolo", (0.50, 0.045, 0.07), 1.75, 2.45, (1, 1, 1)),
    ("Volume", (0.15, 0.17, 0.19), 1.55, 3.0, (2,)),
    ("Wah", (0.43, 0.29, 0.07), 1.75, 3.0, (2, 2)),
    ("Clean Boost", (0.57, 0.43, 0.13), 1.45, 2.1, (2,)),
    ("Octaver", (0.28, 0.12, 0.32), 2.1, 2.5, (3,)),
    ("Tape Echo", (0.055, 0.28, 0.23), 2.8, 2.35, (2, 2)),
]


def label(text, position, size, surface):
    bpy.ops.object.text_add(location=position)
    obj = bpy.context.object
    obj.data.body = text
    obj.data.align_x = "CENTER"
    obj.data.size = size
    obj.data.materials.append(surface)


def render_pedal(index, destination):
    name, colour, width, depth, rows = PEDALS[index]
    bpy.ops.wm.read_factory_settings(use_empty=True)
    enamel = material(name + " enamel", colour, 0.36)
    rubber = material("Dark rubber", (0.025, 0.029, 0.034), roughness=0.75)
    metal = material("Machined steel", (0.47, 0.52, 0.57), 0.8, 0.28)
    ink = material("Ivory markings", (0.86, 0.79, 0.63), roughness=0.6)
    led = material("Power indicator", (0.85, 0.19, 0.035))
    shader = led.node_tree.nodes.get("Principled BSDF")
    shader.inputs["Emission Color"].default_value = (1, 0.22, 0.03, 1)
    shader.inputs["Emission Strength"].default_value = 1.8
    box(name + " enclosure", (0, 0, 0.25), (width, depth, 0.48), enamel, 0.08 + 0.065 * (index % 3))
    box("Rubber base", (0, 0, 0.05), (width * 1.015, depth * 1.012, 0.08), rubber, 0.04)
    if index in (13, 14):
        rocker = box("Hinged treadle", (0, -0.18, 0.65), (width * 0.83, depth * 0.71, 0.27), rubber, 0.09)
        rocker.rotation_euler.x = math.radians(8 if index == 14 else -6)
        for stripe in range(7):
            y = -0.89 + stripe * 0.20
            box("Tread rib", (0, y, 0.8 + (y + 0.18) * math.sin(rocker.rotation_euler.x)),
                (width * 0.64, 0.045, 0.04), metal, 0.012)
        label(name.upper(), (0, depth * 0.37, 0.493), 0.15, ink)
    else:
        box("Control plate", (0, depth * 0.20, 0.51), (width * 0.86, depth * 0.46, 0.045), rubber, 0.045)
        for row, count in enumerate(rows):
            y = depth * (0.34 - 0.27 * row / max(1, len(rows) - 1))
            for knob in range(count):
                x = width * ((knob + 0.5) / count - 0.5) * 0.81
                if index == 5:
                    box("EQ slider track", (x, y - 0.23, 0.54), (0.07, 0.56, 0.025), metal, 0.01)
                    box("EQ slider cap", (x, y - 0.38 + knob * 0.072, 0.595), (0.14, 0.10, 0.10), ink, 0.015)
                else:
                    radius = min(0.20, width * 0.32 / count)
                    cylinder("Dial bezel", (x, y, 0.56), radius * 1.09, 0.05, metal, False)
                    cylinder("Dial", (x, y, 0.65), radius, 0.16, rubber, False)
                    box("Dial marker", (x, y + radius * 0.52, 0.736),
                        (0.02, radius * 0.65, 0.012), ink, 0.004)
        label(name.upper(), (0, -depth * 0.13, 0.498), min(0.155, width / (len(name) + 1)), ink)
        for x in ((-0.43, 0.43) if index in (10, 11, 17) else (0,)):
            cylinder("Footswitch", (x, -depth * 0.35, 0.59), 0.12, 0.18, metal, False)
        cylinder("Status LED", (0, -depth * 0.22, 0.52), 0.036, 0.048, led, False)
    for x in (-0.38 * width, 0.38 * width):
        cylinder("Cable socket", (x, depth * 0.51, 0.27), 0.075, 0.12, metal)

    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 12
    scene.cycles.use_denoising = True
    scene.render.resolution_x = 480
    scene.render.resolution_y = 440
    scene.render.resolution_percentage = 100
    scene.render.film_transparent = True
    scene.render.image_settings.color_mode = "RGBA"
    scene.world = bpy.data.worlds.new("Ambient fill")
    scene.world.use_nodes = True
    scene.world.node_tree.nodes["Background"].inputs["Strength"].default_value = 0.25
    scene.render.threads_mode = "FIXED"
    scene.render.threads = 4
    bpy.ops.object.camera_add(location=(3.2, -6, 6.5))
    scene.camera = bpy.context.object
    scene.camera.data.type = "ORTHO"
    scene.camera.data.ortho_scale = max(width, depth) * 1.28
    aim(scene.camera, (0, 0, 0.35))
    for position, power, size in [((-3, -4, 6), 820, 4), ((4, -1, 3), 480, 3), ((0, 4, 5), 900, 3)]:
        bpy.ops.object.light_add(type="AREA", location=position)
        light = bpy.context.object
        light.data.energy = power
        light.data.size = size
        aim(light, (0, 0, 0.3))
    stem = f"pedal_{index:02d}"
    scene.render.filepath = str(destination / f"{stem}.png")
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(filepath=str(destination / f"{stem}.blend"))
    bpy.ops.render.render(write_still=True)


if __name__ == "__main__":
    arguments = sys.argv[sys.argv.index("--") + 1:]
    output = Path(arguments[0]).resolve()
    output.mkdir(parents=True, exist_ok=True)
    for item in (map(int, arguments[1:]) if len(arguments) > 1 else range(len(PEDALS))):
        render_pedal(item, output)
