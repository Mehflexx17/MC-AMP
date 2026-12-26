"""Build and render three original MC AMP equipment studies."""

from pathlib import Path
import math
import sys

import bpy
from mathutils import Vector


def material(name, colour, metal=0, roughness=0.45):
    result = bpy.data.materials.new(name)
    result.diffuse_color = (*colour, 1)
    result.use_nodes = True
    shader = result.node_tree.nodes.get("Principled BSDF")
    shader.inputs["Base Color"].default_value = (*colour, 1)
    shader.inputs["Metallic"].default_value = metal
    shader.inputs["Roughness"].default_value = roughness
    return result


def finish(obj, name, surface, bevel):
    obj.name = name
    obj.data.materials.append(surface)
    if bevel:
        modifier = obj.modifiers.new("Rounded edges", "BEVEL")
        modifier.width = bevel
        modifier.segments = 4
        obj.modifiers.new("Weighted normals", "WEIGHTED_NORMAL")
    return obj


def box(name, position, size, surface, bevel=0.06):
    bpy.ops.mesh.primitive_cube_add(size=1, location=position)
    obj = bpy.context.object
    obj.dimensions = size
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    return finish(obj, name, surface, bevel)


def cylinder(name, position, radius, depth, surface, front=True):
    rotation = (math.pi / 2, 0, 0) if front else (0, 0, 0)
    bpy.ops.mesh.primitive_cylinder_add(vertices=64, radius=radius,
                                      depth=depth, rotation=rotation, location=position)
    return finish(bpy.context.object, name, surface, min(depth / 4, 0.03))


def aim(obj, target):
    obj.rotation_euler = (Vector(target) - obj.location).to_track_quat("-Z", "Y").to_euler()


def render(kind, destination):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    leather = material("Charcoal covering", (0.022, 0.028, 0.035), roughness=0.82)
    mesh = material("Woven dark grille", (0.078, 0.068, 0.057), roughness=0.95)
    metal = material("Satin aluminium", (0.44, 0.48, 0.51), 0.7, 0.32)
    orange = material("Copper enamel", (0.56, 0.12, 0.034), 0.32)
    rubber = material("Knob rubber", (0.028, 0.03, 0.032), roughness=0.62)
    lamp = material("Amber lamp", (0.8, 0.15, 0.015), roughness=0.25)
    lamp_shader = lamp.node_tree.nodes.get("Principled BSDF")
    lamp_shader.inputs["Emission Color"].default_value = (1, 0.17, 0.012, 1)
    lamp_shader.inputs["Emission Strength"].default_value = 2

    if kind == "amp":
        box("Head enclosure", (0, 0, 0.83), (5.5, 1.5, 1.6), leather, 0.15)
        box("Recessed grille", (0, -0.76, 1.04), (5.14, 0.08, 0.9), mesh)
        box("Control panel", (0, -0.79, 0.39), (5.14, 0.09, 0.39), orange, 0.025)
        for index in range(6):
            x = -1.8 + 0.66 * index
            cylinder("Control dial", (x, -0.9, 0.39), 0.126, 0.16, rubber)
            box("Dial pointer", (x, -0.99, 0.44), (0.024, 0.017, 0.08), metal, 0.006)
        cylinder("Pilot lamp", (-2.27, -0.86, 0.39), 0.055, 0.055, lamp)
        cylinder("Input jack", (2.28, -0.86, 0.39), 0.07, 0.065, metal)
        box("Carry handle", (0, 0, 1.73), (1.45, 0.27, 0.18), rubber)
        focus, scale = (0, 0, 0.85), 7.25
    elif kind == "pedal":
        box("Die cast enclosure", (0, 0, 0.31), (1.75, 2.7, 0.57), orange, 0.14)
        box("Inset control plate", (0, 0.56, 0.62), (1.52, 1.27, 0.05), leather)
        for x in (-0.46, 0, 0.46):
            cylinder("Control dial", (x, 0.68, 0.76), 0.16, 0.24, rubber, False)
            box("Dial pointer", (x, 0.73, 0.886), (0.025, 0.13, 0.014), metal, 0.004)
        cylinder("Footswitch", (0, -0.73, 0.76), 0.18, 0.25, metal, False)
        cylinder("Status light", (0, -0.27, 0.63), 0.06, 0.06, lamp, False)
        focus, scale = (0, 0, 0.34), 3.8
    else:
        box("Cabinet shell", (0, 0, 1.45), (4.5, 1.6, 2.85), leather, 0.17)
        box("Speaker baffle", (0, -0.81, 1.45), (4.12, 0.09, 2.48), mesh)
        for x in (-1.02, 1.02):
            cylinder("Speaker rim", (x, -0.88, 1.49), 0.88, 0.12, rubber)
            cylinder("Speaker cone", (x, -0.95, 1.49), 0.72, 0.06, leather)
            cylinder("Dust cap", (x, -0.99, 1.49), 0.26, 0.09, rubber)
        box("Cabinet badge", (0, -0.89, 2.51), (0.6, 0.06, 0.13), orange, 0.018)
        focus, scale = (0, 0, 1.45), 6.25

    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 24
    scene.cycles.use_denoising = True
    scene.render.resolution_x = 960
    scene.render.resolution_y = 680
    scene.render.resolution_percentage = 100
    scene.render.film_transparent = True
    scene.render.image_settings.color_mode = "RGBA"
    scene.world = bpy.data.worlds.new("Studio ambient")
    scene.world.use_nodes = True
    scene.world.node_tree.nodes["Background"].inputs["Strength"].default_value = 0.25
    camera_position = (3.2, -6, 6.5) if kind == "pedal" else (3, -9, 4.3)
    bpy.ops.object.camera_add(location=camera_position)
    scene.camera = bpy.context.object
    scene.camera.data.type = "ORTHO"
    scene.camera.data.ortho_scale = scale
    aim(scene.camera, focus)
    for position, power, size in [((-4, -5, 7), 900, 5), ((5, -2, 4), 550, 4), ((0, 5, 6), 1100, 3)]:
        bpy.ops.object.light_add(type="AREA", location=position)
        light = bpy.context.object
        light.data.energy = power
        light.data.size = size
        aim(light, focus)
    scene.render.filepath = str(destination / f"{kind}.png")
    bpy.ops.wm.save_as_mainfile(filepath=str(destination / f"{kind}.blend"))
    bpy.ops.render.render(write_still=True)


if __name__ == "__main__":
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    output = Path(args[0] if args else "release/gear-preview").resolve()
    output.mkdir(parents=True, exist_ok=True)
    for gear in ("amp", "pedal", "cabinet"):
        render(gear, output)
