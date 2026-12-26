"""The open piano: iron frame, bridge, tuning pins, copper-wound strings and a coin. Original work, of no maker's design.
blender -b --factory-startup -P art/board.py -- output_folder"""
import os, sys; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from tools import *
import random

# The window's own measure: 1100 x 790, y downwards. A unit here is 100 of those. The strings are where the plugin plays them.
W, H, STRINGS = 1100, 790, 20
LEFT, REACH, FIRST, GAP = 96, 905, 514, 22
X = lambda x: (x - W / 2) / 100
Y = lambda y: (H / 2 - y) / 100
at = lambda x, y, z=0: (X(x), Y(y), z)
def box(x, y, w, h, r=2): return rounded(X(x), Y(y + h), X(x + w), Y(y), r / 100)
def ring(x, y, r, n=96): return [(X(x) + a, Y(y) + b) for a, b in circle(r / 100, n)]
def ends(i): y = FIRST - GAP * i; return LEFT, y, LEFT + REACH * (1.25 / 1.95) ** (i / (STRINGS - 1)), y - 6
def turn(i): return .034 * (.7 / 1.75) ** (i / (STRINGS - 1) * .5)
def beside(i, d): _, _, x, y = ends(i); return x + d, y

def wood(name, dark, light, scale, coat):
    m = material(name, light, .36, coat=coat); t = m.node_tree; b = next(n for n in t.nodes if n.type == "BSDF_PRINCIPLED"); c = t.nodes.new("ShaderNodeTexCoord")
    q = t.nodes.new("ShaderNodeMapping"); q.inputs["Scale"].default_value = (*scale, 1); t.links.new(c.outputs["Object"], q.inputs["Vector"])
    v = t.nodes.new("ShaderNodeTexNoise"); v.inputs["Scale"].default_value = 2.2; v.inputs["Detail"].default_value = 8; v.inputs["Distortion"].default_value = .8; t.links.new(q.outputs[0], v.inputs["Vector"])
    r = t.nodes.new("ShaderNodeValToRGB"); e = r.color_ramp.elements; e[0].position = .32; e[0].color = (*dark, 1); e[1].position = .7; e[1].color = (*light, 1); t.links.new(v.outputs[0], r.inputs[0]); t.links.new(r.outputs[0], b.inputs["Base Color"]); b.inputs["Specular IOR Level"].default_value = .25; return m

def cast(m, depth=.012, scale=42):
    """The skin that iron takes from the sand it was poured in."""
    t = m.node_tree; b = next(n for n in t.nodes if n.type == "BSDF_PRINCIPLED"); c = t.nodes.new("ShaderNodeTexCoord"); v = t.nodes.new("ShaderNodeTexNoise"); v.inputs["Scale"].default_value = scale; v.inputs["Detail"].default_value = 3
    u = t.nodes.new("ShaderNodeBump"); u.inputs["Strength"].default_value = .35; u.inputs["Distance"].default_value = depth; t.links.new(c.outputs["Object"], v.inputs["Vector"]); t.links.new(v.outputs[0], u.inputs["Height"]); t.links.new(u.outputs[0], b.inputs["Normal"]); return m

def tube(name, points, r, mat, n=12, wound=0):
    """A wire through points. wound: the length of one turn of copper round it; the turns are real ones, on a slant."""
    if wound:
        (x0, y0, z0), (x1, y1, z1) = points; length = math.hypot(x1 - x0, y1 - y0); per = 6; rows = int(length / wound * per); a = np.arange(n) / n * TAU
        u = np.arange(rows + 1)[:, None] / per * wound; ph = (np.arange(rows + 1)[:, None] / per + a[None] / TAU) % 1; rad = r - wound / 2 + np.sqrt(np.maximum(0, .25 - (ph - .5) ** 2)) * wound
        rad[0] = rad[-1] = r * .3; d = np.array([(x1 - x0) / length, (y1 - y0) / length]); s = np.array([-d[1], d[0]])
        px = x0 + u * d[0] + rad * np.cos(a) * s[0]; py = y0 + u * d[1] + rad * np.cos(a) * s[1]; pz = z0 + rad * np.sin(a) + 0 * u; v = np.stack([px, py, pz], -1).reshape(-1, 3)
        k, j = np.meshgrid(np.arange(rows), np.arange(n), indexing="ij"); q = (j + 1) % n; f = np.stack([k * n + j, k * n + q, (k + 1) * n + q, (k + 1) * n + j], -1).reshape(-1, 4)
        m = bpy.data.meshes.new(name); m.vertices.add(len(v)); m.vertices.foreach_set("co", v.ravel()); m.loops.add(f.size); m.loops.foreach_set("vertex_index", f.ravel()); m.polygons.add(len(f)); m.polygons.foreach_set("loop_start", np.arange(len(f)) * 4); m.polygons.foreach_set("use_smooth", np.ones(len(f), bool)); m.update(calc_edges=True); m.materials.append(mat)
        o = bpy.data.objects.new(name, m); C.collection.objects.link(o); return o
    c = bpy.data.curves.new(name, "CURVE"); c.dimensions = "3D"; c.bevel_depth = r; c.bevel_resolution = 4; s = c.splines.new("POLY"); s.points.add(len(points) - 1)
    for p, q in zip(s.points, points): p.co = (*q, 1)
    o = bpy.data.objects.new(name, c); C.collection.objects.link(o); c.materials.append(mat); return o

def coin(i, along, mat):
    """An old penny worn quite smooth, held on edge across the string."""
    x0, y0, x1, y1 = ends(i); r = .34; n = 240; prof = [(r * .97, 0), (r, .008), (r, .030), (r * .97, .038), (r * .9, .038), (r * .87, .031), (.004, .033)]
    o = lathe("coin", [(p, z, 0) for p, z in prof], mat, n=n); beads = [lathe("bead", [(.0062, 0, 0), (.0045, .004, 0), (.001, .0055, 0)], mat, (r * .935 * math.cos(TAU * k / 90), r * .935 * math.sin(TAU * k / 90), .037), n=8) for k in range(90)]
    for b in beads: b.parent = o
    o.rotation_euler = (math.radians(8), math.radians(-42), math.radians(3)); o.location = at(x0 + (x1 - x0) * along, (y0 + y1) / 2 - 8, .40); return o

def board(with_coin=True, samples=160, on=True):
    reset(W / 100, H / 100, W * 2, samples); rnd = random.Random(1963)
    spruce = worn(wood("spruce", (.075, .034, .012), (.15, .073, .027), (.25, 7), 0), .2, .8, .6); case = wood("case", (.022, .0055, .002), (.095, .024, .008), (.3, 4.5), .12)
    iron = cast(worn(material("iron", (.30, .165, .045), .46, .72), .25, 1.3, .42)); rib = cast(worn(material("rib", (.36, .205, .06), .38, .75), .2, 1.6, .7))
    steel = material("steel", (.46, .47, .48), .28, 1); blued = worn(material("blued", (.17, .185, .21), .33, 1), .2, 6, .6); brass = worn(material("brass", (.62, .42, .16), .3, 1), .2, 3, .6)
    copper = worn(material("copper", (.60, .235, .10), .34, 1), .2, 1.4, .45); maple = wood("maple", (.17, .085, .032), (.30, .165, .07), (2, 2), .25); felt = material("felt", (.20, .012, .014), .95); slot = material("slot", (.012, .011, .01), .9); ivory = worn(material("ivory", (.72, .64, .47), .3, coat=.4), .1, 1.2, .88); penny = worn(material("penny", (.58, .27, .13), .33, 1), .25, 5, .5)

    # Sounding board, far below.
    o = flat("sound", [box(0, 40, W, 520, 0)], 0, .04, .001, spruce); o.location = (0, 0, -.62); 
    for k in range(1, 9): block((14, .012, .01), at(550, 60 + 58 * k, -.597), slot, .001)
    # The plate, all one casting: its opening follows the bridge.
    edge = 30; inside = [(X(x), Y(y)) for x, y in [(92, 540), (*[beside(-.9, edge)][0][:1], 540)] + [beside(k / 4, edge) for k in range(-3, 80)] + [(beside(19.9, edge)[0], 66), (92, 66)]]
    holes = [(900, 146, 50), (1012, 196, 32), (985, 300, 36)]
    flat("plate", [box(-10, 40, W + 20, 518, 0), inside] + [ring(*h) for h in holes], -.13, .16, .025, iron)
    for x, y, r in holes: lathe("lip", [((r + 9) / 100, 0, 0), ((r + 8) / 100, .04, 0), ((r + 3) / 100, .05, 0), (r / 100, .02, 0), (r / 100, -.1, 0)], rib, at(x, y, -.055), lid=False)
    for size, place in (((11.2, .13, .16), at(550, 53, .0)), ((11.2, .11, .16), at(550, 547, .0))): block(size, place, rib, .05)
    a, b = beside(-.6, 77), beside(19.6, 77); a = (a[0], a[1]); o = block((math.hypot(b[0] - a[0], b[1] - a[1]) / 100, .10, .14), at((a[0] + b[0]) / 2, (a[1] + b[1]) / 2, .0), rib, .045); o.rotation_euler.z = math.atan2(-(b[1] - a[1]), b[0] - a[0])
    def screw(x, y, r=.07):
        lathe("head", [(r * 1.5, -.05, 0), (r * 1.5, -.035, 0), (r, -.03, 0), (r, .015, 0), (r * .8, .035, 0), (.004, .042, 0)], blued, at(x, y)); o = block((r * 1.7, r * .28, .03), at(x, y, .034), slot, .002); o.rotation_euler.z = rnd.uniform(0, 3)
    for x, y in ((1076, 86), (1076, 250), (1076, 420), (800, 84), (940, 238)): screw(x, y)
    # Bridge: a long maple rail standing on the sounding board, with a pair of pins to a string.
    left, right = [beside(k / 4, -9) for k in range(-4, 81)], [beside(k / 4, 13) for k in range(80, -5, -1)]; flat("bridge", [[(X(x), Y(y)) for x, y in left + right]], -.31, .56, .02, maple)
    # Red cloth under the ends that must not sound.
    flat("cloth", [[(X(x), Y(y)) for x, y in [beside(k / 4, 33) for k in range(-1, 78)] + [beside(k / 4, 44) for k in range(77, -2, -1)]]], -.035, .05, .012, felt); block((.13, 4.5, .06), at(73, 303, -.025), felt, .02)
    block((.09, 4.55, .10), at(90, 303, .0), brass, .03)
    for i in range(STRINGS):
        x0, y0, x1, y1 = ends(i); r = .066 - .030 * i / (STRINGS - 1); z = .05 + r * .4; px = 50 if i % 2 else 31; core = .0125 - .003 * i / 19; slope = (y1 - y0) / (x1 - x0); height = lambda x: y0 + slope * (x - x0)
        tube("copper", [at(x0 + 4, height(x0 + 4), z), at(x1 - 15, height(x1 - 15), z)], r, copper, 16, turn(i))
        tube("core", [at(px + 2, y0 + 5.2, .05), at(x0 - 6, y0, z), at(x0, y0, z), at(x1, y1, z - .01), at(x1 + 8, y1 + 1.5, .01), at(x1 + 52, y1 + 1.5, .01)], core, steel)
        # Round the hitch pin and wound back on itself.
        h = (x1 + 55, y1 + 1.5); pin(.026, .13, steel, at(*h, -.06)); tube("loop", [(X(h[0]) + .042 * math.cos(q), Y(h[1]) + .042 * math.sin(q), .012) for q in np.linspace(-2.6, 2.6, 24)] + [at(h[0] - 9, h[1], .012)], core, steel)
        tube("twist", [(X(h[0] - 8 - .09 * k), Y(h[1]) + .018 * math.cos(k * 1.05), .012 + .018 * math.sin(k * 1.05)) for k in range(90)], .008, steel)
        for d, e in ((-3, -3.2), (7, 4.4)): pin(.017, .12, brass, at(x1 + d, y1 + e, -.04))
        # Agraffe and tuning pin, with its coil.
        lathe("stud", [(.062, .0, 0), (.062, .09, 0), (.05, .125, 0), (.004, .13, 0)], brass, at(90, y0, 0), 48)
        for k in range(3): bpy.ops.mesh.primitive_torus_add(location=at(px, y0, .03 + .026 * k), major_radius=.056, minor_radius=.013, major_segments=48, minor_segments=8); C.object.data.materials.append(steel)
        pin(.046, .30, blued, at(px, y0, -.05), .08); o = block((.062, .062, .13), at(px, y0, .28), blued, .008); o.rotation_euler.z = rnd.uniform(0, 1.5)
    if with_coin: coin(7, .52, penny)
    # The case above and below, and the piano's long hinge.
    block((11.4, .5, .5), at(550, 19, .02), case, .05); block((11.4, 2.6, .5), at(550, 689, .02), case, .05)
    for k in range(47): lathe("knuckle", [(.036, 0, 0), (.036, .225, 0), (.03, .23, 0), (.004, .23, 0)], brass, at(4 + 23.6 * k, 556, .27), 24).rotation_euler = (0, TAU / 4, 0)
    # Fittings on the lower panel; the panel's face is at .27.
    F = .27
    def frame(x, y, w, h, r=4, m=3): flat("frame", [box(x - m, y - m, w + 2 * m, h + 2 * m, r + m), box(x, y, w, h, r)], F + .012, .035, .009, brass); flat("dark", [box(x, y, w, h, r)], F + .002, .006, .001, slot)
    frame(190, 9, 230, 24); frame(920, 17, 140, 9, 3, 2)
    for x, y, w in ((706, 568, 116), (706, 605, 116), (836, 605, 240)): flat("key", [box(x, y, w, 30, 3)], F + .045, .09, .018, ivory)
    for i in range(6): x = 65 + 125 * i if i < 5 else 995; frame(x - 38, 760, 76, 16, 3, 2)
    for i in range(4):
        x, y = 706 + 120 * (i % 2), 700 + 40 * (i // 2); lathe("nut", [(.125, F, 0), (.125, F + .02, 0), (.09, F + .03, 0), (.085, F + .07, 0), (.05, F + .075, 0)], brass, at(x, y), 6 * 16); o = lathe("lever", [(.026, 0, 0), (.044, .27, 0), (.036, .30, 0), (.004, .31, 0)], steel, at(x, y, F + .04), 32); o.rotation_euler = (math.radians(-28 if on else 28), 0, 0)
    for x, y in ((14, 20), (1086, 20), (14, 572), (1086, 572), (14, 778), (1086, 778)):
        lathe("cup", [(.075, F - .001, 0), (.07, F + .012, 0), (.055, F + .008, 0), (.05, F + .02, 0), (.004, F + .026, 0)], brass, at(x, y), 48); o = block((.09, .016, .012), at(x, y, F + .024), slot, .002); o.rotation_euler.z = rnd.uniform(0, 3)

if __name__ == "__main__":
    board(False, 160); shoot("board", True); board(False, 160, False); shoot("off", True)
    reset(1, 1, 300, 256); coin(0, 0, worn(material("penny", (.58, .27, .13), .33, 1), .25, 5, .5))
    for o in bpy.data.objects:
        if o.name.startswith("coin"): o.location = (0, 0, 0)
    shoot("coin", True)
    if "still" in sys.argv: board(True, 96); shoot("with_coin", True)          # for mockup.py
