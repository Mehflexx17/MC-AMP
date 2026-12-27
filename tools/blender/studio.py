"""Render original MC AMP studio equipment using procedural materials."""
import sys
from pathlib import Path
import bpy
sys.path.insert(0, str(Path(__file__).parent))
from render_gear import aim, material, box, cylinder

out = Path(sys.argv[-1]).resolve()
out.mkdir(parents=True, exist_ok=True)
names = "Dawn Polar Slate Ember Honey Coast Regent Volt Crown Carbon Iron Rift".split()
palette = [(0.12,.21,.22),(.54,.52,.4),(.02,.024,.033),(.32,.05,.025),(.45,.24,.07),(.03,.16,.14),(.15,.04,.04),(.022,.02,.023),(.18,.12,.07),(.026,.035,.05),(.08,.08,.08),(.01,.01,.014)]

def build(kind, i):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    skin = material("Cover", palette[i], roughness=.67)
    black = material("Graphite", (.018,.019,.022))
    cloth = material("Cloth", (.054,.045,.036))
    trim = material("Trim", [(.67,.39,.12),(.56,.58,.6),(.29,.28,.26)][i%3], .72,.29)
    white = material("Ivory", (.86,.76,.57))
    wood = material("Walnut", (.21,.085,.039))
    width, height, scale = 1440, 600, 6.6
    focus = (0,0,1)
    camera = (0,-12,1)
    if kind == "head":
        w = [5.3,5.8,5,4.75,5.1,5.6][i%6]
        h = 1.74 + .09*(i%4)
        box("Tolex", (0,0,1),(w,1.65,h),skin,.13)
        box("Piping",(0,-.83,1),(w-.23,.06,h-.22),trim)
        box("Baffle",(0,-.87,1),(w-.29,.04,h-.29),cloth)
        top = i in (1,4,6,10)
        panel = 1.39 if top else .61
        centre = .76 if top else 1.24
        box("Faceplate",(0,-.907,panel),(w-.32,.06,.53),trim if i%3!=2 else black)
        for j in range(6+i%4):
            x = (j/(5+i%4)-.5)*(w-1.7)
            cylinder("Dial",(x,-1,panel),.135,.14,white if i%2 else black)
            box("Index",(x,-1.075,panel+.07),(.02,.01,.08),black if i%2 else white,.002)
        for side in (-1,1):
            cylinder("Socket",(side*(w/2-.44),-.96,panel),.09,.07,black)
            cylinder("Contact",(side*(w/2-.44),-1,panel),.05,.04,trim)
            box("Foot",(side*w*.36,0,1-h/2-.055),(.39,1,.11),black)
        for j in range(24+i):
            x = (j/(23+i)-.5)*(w-.5)
            box("Vent",(x,-.91,centre),(.025+.012*(i%4),.05,.54+.06*(i%4)),black,.009)
        box("Badge",(0,-.95,centre),(1.65,.09,.39),skin)
        bpy.ops.object.text_add(location=(0,-1.01,centre),rotation=(1.5708,0,0))
        label = bpy.context.object.data
        label.align_x = label.align_y = 'CENTER'
        label.body = names[i].upper()
        label.size = .245
        label.extrude = .012
        label.materials.append(white)
        box("Grip",(0,0,1+h/2+.07),(1.35,.3,.16),black)
    elif kind == "box":
        width = height = 510
        scale = 5.1
        camera = (0,-16,2.55)
        focus = (0,0,2)
        cols, rows = (1 if i<3 else 2), (1 if i<6 else 2)
        w = (3.56 if i<3 else 4.55) + .1*(i%3)
        h = (3.66 if i<3 else 2.57 if i<6 else 4.51) + .07*(i%3)
        box("Shell",(0,0,2),(w,1.7,h),skin,.16)
        box("Lip",(0,-.86,2),(w-.22,.09,h-.22),trim)
        box("Baffle",(0,-.93,2),(w-.29,.08,h-.29),cloth)
        r = (1.39 if i<3 else .94)+.018*(i%3)
        for col in range(cols):
            for row in range(rows):
                x,z = (col-(cols-1)/2)*2.12, 2+(row-(rows-1)/2)*2.12
                for j,(radius,surface) in enumerate([(1,trim),(.96,black),(.81,cloth),(.72,black),(.31,cloth),(.27,black)]):
                    cylinder("Driver",(x,-1-j*.026,z),r*radius,.07,surface)
        for side in (-1,1):
            for end in (-1,1):
                box("Corner",(side*(w/2-.15),-.87,2+end*(h/2-.15)),(.28,.19,.26),black if i%2 else trim)
    elif kind == "room":
        width,height,scale = 960,560,12
        camera,focus = (0,-12,4.3),(0,0,1.45)
        box("Wall",(0,3,2),(15,.3,9),black)
        for j in range(55):
            box("Diffuser",((j-27)*.24,2.63,3),(.16,.32+.12*(j%3),7),wood)
        for x in (-4,0,4):
            box("Absorber",(x,2.24,2.7),(2.7,.42,4.3),cloth)
        for j in range(25):
            box("Floor",(0,3-j*.46,-.09),(15,.45,.17),wood,.015)
        box("Mat",(0,-1,.02),(8,4,.04),black)
    else:
        width,height,scale = 210,420,3
        camera,focus = (3,-8,3),(0,0,1.5)
        cylinder("Stand",(0,0,.81),.042,1.6,trim,False)
        cylinder("Body",(0,0,1.93),.15+.025*i,.84,black,False)
        for j in range(13):
            cylinder("Mesh",(0,0,2.33+j*.035),.19+.03*i,.032,trim,False)
        cylinder("Collar",(0,0,1.68),.2,.1,skin,False)
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 8 if kind == "head" else 32
    scene.cycles.use_denoising = True
    scene.render.resolution_x, scene.render.resolution_y = width,height
    scene.render.resolution_percentage = 100
    scene.render.film_transparent = True
    bpy.ops.object.camera_add(location=camera)
    scene.camera = bpy.context.object
    scene.camera.data.type = "ORTHO"
    scene.camera.data.ortho_scale = scale
    aim(scene.camera,focus)
    for pos,power,size in [((-4,-5,7),1050,5),((5,-3,4),480,4),((1,2,6),830,3)]:
        bpy.ops.object.light_add(type="AREA",location=pos)
        light = bpy.context.object
        light.data.energy,light.data.size = power,size
        aim(light,focus)
    scene.render.filepath = str(out/f"{kind}{i}.png")
    bpy.ops.wm.save_as_mainfile(filepath=str(out/f"{kind}{i}.blend"),compress=True)
    bpy.ops.render.render(write_still=True)

for kind,count in [("head",12),("box",10),("room",1),("mic",4)]:
    if "--heads-only" in sys.argv and kind != "head":
        continue
    for index in range(count):
        build(kind,index)
