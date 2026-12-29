#!/usr/bin/env python3
"""Japan Time faceplate. Builds the rack panel in Blender and renders every GUI state with Cycles.

    pip install bpy pillow numpy
    python3 render_faceplate.py OUT_DIR [width_px] [samples] [--draft]

Units: 1 Blender unit = 100 mm. Panel coordinates below are in millimetres from the panel centre.
"""
import bpy, math, os, sys
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
args = [a for a in sys.argv[1:] if not a.startswith("--")]
OUT = os.path.abspath(args[0]) if args else os.path.join(HERE, "out")
WIDTH = int(args[1]) if len(args) > 1 else 2400
SAMPLES = int(args[2]) if len(args) > 2 else 192
DRAFT = "--draft" in sys.argv
os.makedirs(OUT, exist_ok=True)

S = 0.01                     # mm -> blender units
VIEW_W, VIEW_H = 500.0, 146.0
VIEW_CY = 21.0               # centre of the view above the panel centre, mm
CAM_D, CAM_H = 1800.0, 300.0

POWER_X, WC_X, RATE_X = -161.0, -121.0, 133.0
SW_Y, LED_Y = -1.5, 10.0
LOCK = (0.0, -21.0)
COLS, ROWS = (152.5, 171.5, 190.5), (5.0, -7.5)
RATES = [("44.1", 0, 0), ("48", 0, 1), ("88.2", 1, 0), ("96", 1, 1), ("176.4", 2, 0), ("192", 2, 1)]

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
root = scene.collection

# ------------------------------------------------------------------ materials
def principled(name, base, metallic, rough, **kw):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    b = next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    b.inputs["Base Color"].default_value = (*base, 1)
    b.inputs["Metallic"].default_value = metallic
    b.inputs["Roughness"].default_value = rough
    for k, v in kw.items():
        b.inputs[k].default_value = v
    return m, b

def add_grain(m, b, scale, strength, distance):
    t = m.node_tree
    co = t.nodes.new("ShaderNodeTexCoord")
    mp = t.nodes.new("ShaderNodeMapping"); mp.inputs["Scale"].default_value = scale
    nz = t.nodes.new("ShaderNodeTexNoise"); nz.inputs["Scale"].default_value = 1.0
    nz.inputs["Detail"].default_value = 4.0
    bp = t.nodes.new("ShaderNodeBump")
    bp.inputs["Strength"].default_value = strength
    bp.inputs["Distance"].default_value = distance
    t.links.new(co.outputs["Object"], mp.inputs["Vector"])
    t.links.new(mp.outputs["Vector"], nz.inputs["Vector"])
    t.links.new(nz.outputs[0], bp.inputs["Height"])
    t.links.new(bp.outputs["Normal"], b.inputs["Normal"])

M_PLATE, b_ = principled("blasted anodise", (0.030, 0.032, 0.038), 0.85, 0.44)
add_grain(M_PLATE, b_, (140, 140, 140), 0.30, 0.004)
M_INSET, b_ = principled("brushed anodise", (0.026, 0.028, 0.035), 0.88, 0.40)
add_grain(M_INSET, b_, (3, 260, 60), 0.35, 0.003)
M_TOP, b_ = principled("chassis", (0.022, 0.023, 0.026), 0.6, 0.55)
add_grain(M_TOP, b_, (160, 160, 160), 0.25, 0.004)
M_INK, _ = principled("ink", (0.90, 0.91, 0.94), 0.0, 0.5, **{"Emission Color": (0.9, 0.92, 1.0, 1), "Emission Strength": 0.22})
M_SUN, _ = principled("vermilion enamel", (0.62, 0.045, 0.022), 0.0, 0.32)
M_BAT, _ = principled("black chrome", (0.055, 0.055, 0.06), 1.0, 0.16)
M_COLLAR, _ = principled("switch well", (0.012, 0.012, 0.013), 0.3, 0.5)
M_DARK, _ = principled("cavity", (0.004, 0.004, 0.004), 0.0, 0.9)

def led_material(name):
    m, b = principled(name, (0.16, 0.006, 0.005), 0.0, 0.18)
    b.inputs["Emission Color"].default_value = (1.0, 0.012, 0.007, 1)
    b.inputs["Emission Strength"].default_value = 0.0
    return m, b

# ------------------------------------------------------------------ geometry
def link(o):
    root.objects.link(o); return o

def rounded_rect(cx, cy, w, h, r, n=10):
    pts = []
    for sx, sy, a0 in ((1, 1, 0), (-1, 1, 90), (-1, -1, 180), (1, -1, 270)):
        for i in range(n + 1):
            a = math.radians(a0 + 90 * i / n)
            pts.append((cx + sx * (w / 2 - r) + r * math.cos(a), cy + sy * (h / 2 - r) + r * math.sin(a)))
    return pts

def circle(cx, cy, r, n=48):
    return [(cx + r * math.cos(2 * math.pi * i / n), cy + r * math.sin(2 * math.pi * i / n)) for i in range(n)]

def plate(name, outlines, front_y, thick, mat, bevel=0.0):
    """Extruded 2D outline (first loop solid, the rest holes). front_y: mm toward the viewer."""
    c = bpy.data.curves.new(name, "CURVE")
    c.dimensions = "2D"; c.fill_mode = "BOTH"
    c.extrude = (thick / 2 - bevel) * S
    c.bevel_depth = bevel * S; c.bevel_resolution = 4; c.offset = -bevel * S
    for loop in outlines:
        sp = c.splines.new("POLY"); sp.points.add(len(loop) - 1); sp.use_cyclic_u = True
        for p, (x, y) in zip(sp.points, loop):
            p.co = (x * S, y * S, 0, 1)
    c.materials.append(mat)
    o = link(bpy.data.objects.new(name, c))
    o.rotation_euler = (math.radians(90), 0, 0)
    o.location = (0, -(front_y - thick / 2) * S, 0)
    return o

FONT = bpy.data.fonts.load(os.path.join(HERE, "ShipporiMincho-Bold.ttf"))
def text(s, x, y, size, front, mat=M_INK, spacing=1.0):
    c = bpy.data.curves.new("t_" + s, "FONT")
    c.body = s; c.font = FONT; c.size = size * S
    c.align_x = "CENTER"; c.align_y = "CENTER"
    c.space_character = spacing; c.extrude = 0.0004
    c.materials.append(mat)
    o = link(bpy.data.objects.new("t_" + s, c))
    o.rotation_euler = (math.radians(90), 0, 0)
    o.location = (x * S, -front * S, y * S)
    return o

F_EAR, F_MAIN, F_INSET = 0.0, 5.0, 7.2
rack_holes = [rounded_rect(sx * 232.0, sy * 31.75, 10.5, 6.6, 3.29) for sx in (-1, 1) for sy in (-1, 1)]
plate("ears", [rounded_rect(0, 0, 482, 88, 1.2)] + rack_holes, F_EAR, 6, M_PLATE, 0.5)

# Middle plate: full panel with the four corners stepped down around the rack slots.
def stepped():
    W, H, cw, ch, r = 241.0, 44.0, 23.0, 20.0, 2.0
    q = []
    def arc(cx, cy, a0, a1, n=8):
        for i in range(n + 1):
            a = math.radians(a0 + (a1 - a0) * i / n)
            q.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    arc(W - cw - r, H - r, 90, 0); arc(W - cw + r, H - ch + r, 180, 270); arc(W - r, H - ch - r, 90, 0)
    right = list(q)
    lower = [(x, -y) for x, y in reversed(right)]
    half = right + lower
    return half + [(-x, y) for x, y in reversed(half)]

led_positions = {"power": (POWER_X, LED_Y), "wc": (WC_X, LED_Y), "lock": LOCK}
for i, (_, c, r) in enumerate(RATES):
    led_positions[f"rate{i}"] = (COLS[c], ROWS[r])
switches = {"power": POWER_X, "wc": WC_X, "rate": RATE_X}

plate("main", [stepped()], F_MAIN, 5, M_PLATE, 0.8)
holes = [circle(x, y, 2.35) for x, y in led_positions.values()]
holes += [rounded_rect(x, SW_Y, 6.4, 12.4, 3.19) for x in switches.values()]
plate("inset", [rounded_rect(0, 0, 427, 74, 5.0)] + holes, F_INSET, 6.6, M_INSET, 0.55)

# Cavity floor behind the holes sits just proud of the main plate.
plate("floor", [rounded_rect(0, 0, 420, 60, 2)], F_MAIN + 0.12, 0.2, M_DARK)

def box(name, x0, x1, y0, y1, z0, z1, mat, bevel):
    bpy.ops.mesh.primitive_cube_add(size=1)
    o = bpy.context.object; o.name = name
    o.scale = ((x1 - x0) * S, (y1 - y0) * S, (z1 - z0) * S)
    o.location = ((x0 + x1) / 2 * S, (y0 + y1) / 2 * S, (z0 + z1) / 2 * S)
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    m = o.modifiers.new("b", "BEVEL"); m.width = bevel * S; m.segments = 4
    o.data.materials.append(mat); return o
box("chassis", -217, 217, 6, 430, -42.5, 42.5, M_TOP, 0.8)

# LEDs
LEDS = {}
for name, (x, y) in led_positions.items():
    m, b = led_material("led_" + name)
    bpy.ops.mesh.primitive_uv_sphere_add(segments=40, ring_count=24, radius=1.75 * S,
                                         location=(x * S, -(F_MAIN + 0.35) * S, y * S))
    o = bpy.context.object; o.data.materials.append(m)
    for p in o.data.polygons: p.use_smooth = True
    LEDS[name] = b

# Toggle switches: a tapered bat on a pivot inside the slot.
BATS = {}
for name, x in switches.items():
    piv = link(bpy.data.objects.new("pivot_" + name, None))
    piv.location = (x * S, -(F_MAIN - 1.0) * S, SW_Y * S)
    prof = [(0, 0), (1.55, 0), (1.55, 3.0), (1.75, 5.0), (2.25, 9.5), (2.45, 11.2), (2.25, 12.6), (1.5, 13.5), (0.7, 13.85), (0, 13.9)]
    nseg = 48; verts = []; faces = []
    for r, h in prof:
        for k in range(nseg):
            a = 2 * math.pi * k / nseg
            verts.append((r * math.cos(a) * S, -h * S, r * math.sin(a) * S))
    for j in range(len(prof) - 1):
        for k in range(nseg):
            k2 = (k + 1) % nseg
            faces.append((j * nseg + k, j * nseg + k2, (j + 1) * nseg + k2, (j + 1) * nseg + k))
    me = bpy.data.meshes.new("bat"); me.from_pydata(verts, [], faces); me.validate(); me.update()
    for p in me.polygons: p.use_smooth = True
    me.materials.append(M_BAT)
    o = link(bpy.data.objects.new("bat_" + name, me)); o.parent = piv
    sub = o.modifiers.new("s", "SUBSURF"); sub.levels = sub.render_levels = 1
    BATS[name] = piv
    plate("well_" + name, [rounded_rect(x, SW_Y, 6.3, 12.3, 3.14), rounded_rect(x, SW_Y, 5.3, 11.3, 2.64)],
          F_INSET - 0.5, 1.2, M_COLLAR, 0.2)

# ------------------------------------------------------------------ silkscreen
INK = F_INSET + 0.03
text("Power", POWER_X, -13.2, 4.0, INK)
text("W/C distr.", WC_X, -13.2, 4.0, INK)
text("Lock", LOCK[0], -28.4, 4.0, INK)
text("Japan Time", 0, -4.4, 10.2, INK, spacing=1.05)
text("Master Clock Processor", 0, -12.0, 3.9, INK, spacing=1.08)
for label, c, r in RATES:
    text(label, COLS[c], ROWS[r] + (5.6 if r == 0 else -5.6), 3.9, INK)
for s in (1, -1):
    y = SW_Y + s * 11.0
    plate("arrow", [[(RATE_X - 1.2, y - s * 0.95), (RATE_X + 1.2, y - s * 0.95), (RATE_X, y + s * 1.15)]], INK + 0.03, 0.05, M_INK)

# Emblem: a sun on the horizon inside a dial whose upper half carries the hour marks.
EX, EY = 0.0, 9.8
plate("sun", [[(EX + 4.0 * math.cos(math.pi * i / 40), EY + 4.0 * math.sin(math.pi * i / 40)) for i in range(41)]], INK + 0.05, 0.08, M_SUN)
for i in range(13):
    a = math.pi * i / 12
    long_ = i % 3 == 0
    r0, r1, w = 5.6, (8.8 if long_ else 7.5), (0.42 if long_ else 0.24)
    ca, sa = math.cos(a), math.sin(a)
    if i in (0, 12):
        continue
    plate("ray", [[(EX + r * ca - t * w * sa, EY + r * sa + t * w * ca) for r, t in ((r0, -1), (r1, -1), (r1, 1), (r0, 1))]], INK + 0.03, 0.05, M_INK)
for k, hw in enumerate((9.4, 6.4, 3.4)):
    y = EY - 1.0 - 1.45 * k
    plate("horizon", [rounded_rect(EX, y, 2 * hw, 0.62, 0.3, 4)], INK + 0.03, 0.05, M_INK)

# ------------------------------------------------------------------ light, camera, backdrop
def area(name, loc, target, sx, sy, power, col=(1, 1, 1)):
    l = bpy.data.lights.new(name, "AREA"); l.shape = "RECTANGLE"
    l.size, l.size_y, l.energy, l.color = sx, sy, power, col
    o = link(bpy.data.objects.new(name, l)); o.location = loc
    o.rotation_euler = (Vector(target) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
area("key", (-5.5, -7.0, 5.5), (-1, 0, 0), 5.0, 1.6, 520, (0.93, 0.96, 1.0))
area("rim", (0.5, 5.5, 6.0), (0, 0.5, 0.4), 9.0, 0.8, 170, (0.92, 0.96, 1.0))
area("fill", (6.0, -8.0, 2.0), (1.6, 0, 0), 2.0, 3.0, 95, (1.0, 0.95, 0.90))
area("sheen", (-6.2, -9.0, -1.9), (-1.6, 0, 0), 5.0, 2.6, 430, (0.86, 0.92, 1.0))
area("low", (1.0, -9.0, -4.6), (0, 0, 0), 9.0, 0.5, 60, (0.9, 0.94, 1.0))

w = bpy.data.worlds.new("w"); scene.world = w; w.use_nodes = True
bg = next(n for n in w.node_tree.nodes if n.type == "BACKGROUND")
bg.inputs["Color"].default_value = (0.020, 0.022, 0.027, 1); bg.inputs["Strength"].default_value = 0.8

cam = bpy.data.cameras.new("cam"); co = link(bpy.data.objects.new("cam", cam))
co.location = (0, -CAM_D * S, CAM_H * S); co.rotation_euler = (math.radians(90), 0, 0)
cam.sensor_fit = "HORIZONTAL"; cam.sensor_width = 36.0
plane_d = CAM_D - F_INSET                       # the view is framed on the inset's front face
cam.lens = 36.0 * plane_d / VIEW_W
cam.shift_y = (VIEW_CY - CAM_H) / VIEW_W         # keeps the panel rectangular while the lid shows
cam.clip_end = 200
scene.camera = co

r = scene.render
r.engine = "CYCLES"; r.resolution_x = WIDTH; r.resolution_y = round(WIDTH * VIEW_H / VIEW_W); r.resolution_percentage = 100
r.image_settings.file_format = "PNG"; r.image_settings.color_depth = "8"; r.image_settings.color_mode = "RGB"
r.use_persistent_data = True
cy = scene.cycles
cy.device = "CPU"; cy.samples = SAMPLES; cy.use_adaptive_sampling = True; cy.adaptive_threshold = 0.015
cy.use_denoising = True; cy.denoiser = "OPENIMAGEDENOISE"; cy.max_bounces = 6; cy.seed = 7
scene.view_settings.view_transform = "Standard"; scene.view_settings.look = "None"

ANG = math.radians(17)
def state(power=0, wc=0, rate=0, leds=()):
    BATS["power"].rotation_euler = (-ANG if power else ANG, 0, 0)
    BATS["wc"].rotation_euler = (-ANG if wc else ANG, 0, 0)
    BATS["rate"].rotation_euler = (-ANG * rate, 0, 0)
    for n, b in LEDS.items():
        b.inputs["Emission Strength"].default_value = 7.0 if n in leds else 0.0

def shoot(name, region=None):
    """region: (x0, y0, x1, y1) in panel mm; None renders the whole frame."""
    if region:
        fx = lambda x: 0.5 + x / VIEW_W
        fy = lambda y: 0.5 + (y - VIEW_CY) / VIEW_H
        r.use_border = r.use_crop_to_border = True
        r.border_min_x, r.border_max_x = fx(region[0]), fx(region[2])
        r.border_min_y, r.border_max_y = fy(region[1]), fy(region[3])
    else:
        r.use_border = r.use_crop_to_border = False
    r.filepath = os.path.join(OUT, name + ".png")
    bpy.ops.render.render(write_still=True)

if DRAFT:
    state(1, 1, 0, ("power", "wc", "lock", "rate3")); shoot("draft")
    sys.exit()

state(); shoot("base")
SW = 17.0
def around(x, y0=-11.5, y1=22.0, half=SW): return (x - half, y0, x + half, y1)
state(power=1, leds=("power",)); shoot("power_on", around(POWER_X))
state(wc=1); shoot("wc_on_dark", around(WC_X))
state(wc=1, leds=("wc",)); shoot("wc_on_lit", around(WC_X))
state(leds=("lock",)); shoot("lock_on", (-15, -35, 15, -7))
for i, (_, c, rr) in enumerate(RATES):
    x, y = COLS[c], ROWS[rr]
    state(leds=(f"rate{i}",)); shoot(f"rate_{i}", (x - 14, y - 14, x + 14, y + 14))
state(rate=1); shoot("sel_up", around(RATE_X, -10.5, 8.5, 8.0))
state(rate=-1); shoot("sel_down", around(RATE_X, -10.5, 8.5, 8.0))
