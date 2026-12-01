"""Run with Blender --background --factory-startup --python tools/prepare_scooter.py."""
import math
import struct
from pathlib import Path

import bpy
from mathutils import Matrix, Vector

ROOT = Path(__file__).resolve().parents[1]
ART = ROOT / "Resource" / "Vehicles"
RUNTIME = ROOT / "Resource" / "Runtime" / "scooter.sgr"
ART.mkdir(exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.preferences.filepaths.save_version = 0
groups = {name: [] for name in ("ScooterBody", "ScooterFrontWheel", "ScooterRearWheel", "ScooterRider")}


def material(name, color, metal=0, rough=0.34):
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = (*color, 1)
    mat.use_nodes = True
    shader = mat.node_tree.nodes["Principled BSDF"]
    shader.inputs["Base Color"].default_value = mat.diffuse_color
    shader.inputs["Metallic"].default_value = metal
    shader.inputs["Roughness"].default_value = rough
    return mat


jade = material("Lagoon enamel", (.105, .54, .44), .32)
ivory = material("Ivory enamel", (.90, .79, .55), .26)
dark = material("Tyre rubber", (.021, .025, .030), rough=.74)
metal = material("Polished alloy", (.63, .72, .77), .82)
leather = material("Oxblood saddle", (.19, .055, .033), rough=.62)
lamp = material("Warm glass", (1, .88, .58))
red = material("Tail light", (.78, .039, .016))


def finish(obj, name, mat, group):
    obj.name = name
    obj.data.materials.append(mat)
    groups[group].append(obj)
    for face in obj.data.polygons:
        face.use_smooth = True
    return obj


def oval(name, position, radii, mat, group="ScooterBody"):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=24, ring_count=12, location=position)
    obj = bpy.context.object
    obj.scale = radii
    return finish(obj, name, mat, group)


def tube(name, start, end, radius, mat, group="ScooterBody"):
    delta = Vector(end) - Vector(start)
    bpy.ops.mesh.primitive_cylinder_add(vertices=12, radius=radius, depth=delta.length,
                                         location=(Vector(start) + Vector(end)) / 2)
    obj = bpy.context.object
    obj.rotation_euler = delta.to_track_quat('Z', 'Y').to_euler()
    return finish(obj, name, mat, group)


def hoop(name, x, y, z, major, minor, mat, group):
    bpy.ops.mesh.primitive_torus_add(major_segments=36, minor_segments=10, major_radius=major,
                                    minor_radius=minor, location=(x, y, z), rotation=(0, math.pi / 2, 0))
    return finish(bpy.context.object, name, mat, group)


for y, group in ((-.63, "ScooterFrontWheel"), (.63, "ScooterRearWheel")):
    hoop("Blackwall", 0, y, .25, .197, .053, dark, group)
    tube("Brake drum", (-.048, y, .25), (.048, y, .25), .086, metal, group)
    for side in (-1, 1):
        hoop("Ivory rim", side * .036, y, .25, .157, .018, ivory, group)
        for i in range(8):
            a = math.tau * i / 8
            tube("Cast spoke", (side * .039, y, .25),
                 (side * .037, y + .157 * math.cos(a), .25 + .157 * math.sin(a)), .013, metal, group)

oval("Pressed rear body", (0, .44, .49), (.28, .48, .25), jade)
oval("Saddle piping", (0, .34, .715), (.228, .403, .066), ivory)
oval("Two-up saddle", (0, .34, .746), (.235, .413, .075), leather)
oval("Step-through floor", (0, -.19, .279), (.235, .45, .050), jade)
for x in (-.15, -.075, 0, .075, .15):
    tube("Floor runner", (x, -.44, .306), (x, .08, .306), .008, dark)
for side in (-1, 1):
    oval("Engine cowl", (side * .208, .51, .49), (.121, .376, .192), jade)
    for i in range(5):
        y = .44 + i * .045
        tube("Cowl louvre", (side * (.322 - i * .0015), y, .48),
             (side * (.318 - i * .0015), y + .022, .54), .006, dark)
    tube("Rear bumper rail", (side * .248, .68, .35), (side * .19, .87, .37), .012, metal)

# Transverse elliptical sections form the rolled edges and rake of the leg shield.
sections = [(.28, -.40, .17, .032), (.33, -.47, .228, .042),
            (.48, -.52, .238, .049), (.70, -.57, .245, .052),
            (.84, -.58, .232, .050), (.90, -.57, .198, .039), (.92, -.56, .135, .026)]
vertices = []
for z, y, width, depth in sections:
    for i in range(32):
        a = math.tau * i / 32
        vertices.append((width * math.cos(a), y + depth * math.sin(a) + .09 * math.cos(a)**2, z))
faces = [tuple(reversed(range(32)))]
for j in range(len(sections) - 1):
    for i in range(32):
        n = (i + 1) % 32
        faces.append((j * 32 + i, j * 32 + n, (j + 1) * 32 + n, (j + 1) * 32 + i))
faces.append(tuple(range(len(vertices) - 32, len(vertices))))
mesh = bpy.data.meshes.new("Pressed leg shield")
mesh.from_pydata(vertices, [], faces)
shield = bpy.data.objects.new("Leg shield", mesh)
bpy.context.collection.objects.link(shield)
finish(shield, "Rolled leg shield", jade, "ScooterBody")
for side in (-1, 1):
    edge = [(side * w, y + .09, z) for z, y, w, _ in sections]
    for a, b in zip(edge, edge[1:]):
        tube("Shield piping", a, b, .009, ivory)

oval("Horn cascade", (0, -.59, .666), (.057, .061, .181), ivory)
for i in range(3):
    tube("Horn grille", (-.032, -.649, .64+i*.022), (.032, -.649, .64+i*.022), .004, dark)
tube("Steering column", (0, -.51, .71), (0, -.48, 1.05), .043, jade)
tube("Monofork", (.068, -.60, .25), (.072, -.53, .64), .032, metal)
oval("Front mudguard", (0, -.64, .47), (.115, .31, .099), jade)
oval("Front crest", (0, -.69, .558), (.012, .10, .021), metal)
oval("Headset nacelle", (0, -.50, 1.035), (.165, .099, .076), jade)
oval("Headlamp bezel", (0, -.579, 1.047), (.079, .043, .076), metal)
oval("Headlamp lens", (0, -.610, 1.047), (.067, .027, .064), lamp)
for side in (-1, 1):
    tube("Handlebar", (0, -.49, 1.025), (side*.29, -.41, 1.012), .020, metal)
    tube("Grip", (side*.215, -.433, 1.012), (side*.30, -.405, 1.012), .025, dark)
    tube("Mirror stem", (side*.20, -.46, 1.04), (side*.29, -.46, 1.205), .008, metal)
    oval("Mirror", (side*.29, -.46, 1.21), (.050, .018, .043), metal)
oval("Tail light housing", (0, .899, .53), (.058, .031, .045), metal)
oval("Red lens", (0, .922, .53), (.049, .017, .031), red)

# Pose the actual player rig so boots meet the floor and hands meet the grips.
bpy.ops.import_scene.gltf(filepath=str(ROOT / "Resource/IndustrialLowPoly/Exports/Humans/Presets/H_Survivor.glb"))
rig = next(o for o in bpy.context.scene.objects if o.type == 'ARMATURE')
rig.animation_data_clear()
for bone in rig.pose.bones:
    bone.matrix_basis = Matrix.Identity(4)
rig.location += Vector((0, .24, -.055))
bpy.context.view_layer.update()


def point_bone(name, direction):
    bone = rig.pose.bones[name]
    local = rig.matrix_world.to_3x3().inverted() @ Vector(direction)
    turn = (bone.tail - bone.head).rotation_difference(local)
    bone.matrix = Matrix.Translation(bone.head) @ turn.to_matrix().to_4x4() @ Matrix.Translation(-bone.head) @ bone.matrix
    bpy.context.view_layer.update()


for side, sign in (('L', 1), ('R', -1)):
    point_bone('thigh.'+side, (.14*sign, -.94, -.32))
    point_bone('shin.'+side, (0, -.20, -.98))
    point_bone('foot.'+side, (0, -1, -.15))
    point_bone('upperarm.'+side, (.26*sign, -.48, -.84))
    elbow = rig.matrix_world @ rig.pose.bones['forearm.'+side].head
    grip = Vector((sign*.25, -.415, 1.02))
    point_bone('forearm.'+side, grip-elbow)
    point_bone('hand.'+side, grip-elbow)

for obj in bpy.context.scene.objects:
    if obj.type == 'MESH' and obj.find_armature() == rig:
        groups['ScooterRider'].append(obj)
assert groups['ScooterRider']
bpy.ops.wm.save_as_mainfile(filepath=str(ART/'PortScooter.blend'), compress=True)

# Use the game's SGRPACK1 static mesh layout and its white atlas layer.
def mesh_data(objects, pivot):
    vertices, indices, lookup = [], [], {}
    graph = bpy.context.evaluated_depsgraph_get()
    for obj in objects:
        evaluated = obj.evaluated_get(graph)
        mesh = evaluated.to_mesh()
        mesh.calc_loop_triangles()
        normal_matrix = evaluated.matrix_world.to_3x3().inverted().transposed()
        normals = mesh.corner_normals
        for triangle in mesh.loop_triangles:
            mat = mesh.materials[triangle.material_index]
            color = tuple(mat.diffuse_color)
            if obj in groups['ScooterRider']:
                shader = next((n for n in mat.node_tree.nodes if n.type == 'BSDF_PRINCIPLED'), None) if mat.use_nodes else None
                if shader:
                    color = tuple(shader.inputs['Base Color'].default_value)
                    if shader.inputs['Base Color'].is_linked:
                        color = (.12, .27, .34, 1) if 'Jacket' in obj.name else (.14, .13, .105, 1)
            for loop in triangle.loops:
                p = evaluated.matrix_world @ mesh.vertices[mesh.loops[loop].vertex_index].co - pivot
                n = (normal_matrix @ normals[loop].vector).normalized()
                data = (*p, *n, 0, 0, *color[:3], 1, 0, 0, 0, 0, 0, 1, 0, 0, 0)
                key = struct.pack('<21f', *data)
                if key not in lookup:
                    lookup[key] = len(vertices)
                    vertices.append(key)
                indices.append(lookup[key])
        evaluated.to_mesh_clear()
    coords = list(zip(*(struct.unpack_from('<3f',v) for v in vertices)))
    bounds = [min(a) for a in coords] + [max(a) for a in coords]
    return bounds, vertices, indices


def string(value):
    b = value.encode()
    return struct.pack('<I', len(b)) + b


with RUNTIME.open('wb') as out:
    out.write(b'SGRPACK1' + struct.pack('<4I', 2, 256, 1, len(groups)) + string('white') + b'\xff' * (256*256*4))
    for name, objects in groups.items():
        pivot = Vector((0, -.63 if name=='ScooterFrontWheel' else .63, .25)) if name.endswith('Wheel') else Vector((0,0,0))
        bounds, vs, ix = mesh_data(objects, pivot)
        out.write(string(name) + struct.pack('<6f', *bounds) + string('-') + struct.pack('<4I',len(vs),len(ix),0,0))
        out.write(b''.join(vs) + struct.pack(f'<{len(ix)}I', *ix))
        print(name, len(ix)//3, 'triangles', bounds)
