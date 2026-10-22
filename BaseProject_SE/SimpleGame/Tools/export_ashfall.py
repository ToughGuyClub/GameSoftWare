"""Convert the supplied Ashfall FBX kit to small, static quarter-view meshes.

Run with Blender 4.5: blender -b -t 1 --python Tools/export_ashfall.py
The original FBX files in Resource are never changed.
"""

from pathlib import Path
from array import array
from shutil import copyfile
import bpy
from mathutils import Vector


GAME = Path(__file__).resolve().parents[1]
SOURCE = GAME.parent / "Resource" / "Ashfall_Kit"
DEST = GAME / "Assets" / "Models"
ATLAS = bpy.data.images.load(str(SOURCE / "Textures" / "Ashfall_SurfaceAtlas_1024.png"), check_existing=True)
PIXELS = array("f", [0]) * (ATLAS.size[0] * ATLAS.size[1] * 4)
ATLAS.pixels.foreach_get(PIXELS)

ASSETS = {
    "warden": "Characters/Presets/Human_Bastion_Merged_LOD2.fbx",
    "survivor": "Characters/Presets/Human_Scavenger_Merged_LOD2.fbx",
    "guard": "Characters/Presets/Human_Bastion_Merged_LOD2.fbx",
    "administrator": "Characters/Presets/Human_Unbound_Merged_LOD2.fbx",
    "infected": "Creatures/Minoris_Razorling_LOD2.fbx",
    "spitter": "Creatures/Minoris_Spitter_LOD2.fbx",
    "rubble_a": "Environment/Nature/Rubble_Cluster_1.fbx",
    "rubble_b": "Environment/Nature/Rubble_Cluster_2.fbx",
    "rubble_c": "Environment/Nature/Rubble_Cluster_3.fbx",
    "pillar": "Environment/Architecture/Pillar_Gothic_3m.fbx",
    "ruined_wall_a": "Environment/Architecture/Wall_Ruined_4m_1.fbx",
    "ruined_wall_b": "Environment/Architecture/Wall_Ruined_4m_2.fbx",
    "wall_fragment": "Environment/Architecture/Wall_Ruined_4m_1.fbx",
    "wall_door": "Environment/Architecture/Wall_Door_4m.fbx",
    "wall_window": "Environment/Architecture/Wall_Window_4m.fbx",
    "wall_solid": "Environment/Architecture/Wall_Solid_4m.fbx",
    "roof": "Environment/Architecture/Roof_Flat_4m.fbx",
    "floor": "Environment/Architecture/Floor_2m.fbx",
    "road": "Environment/Architecture/Road_4m.fbx",
    "medicine": "Environment/Props/Crate_Supply.fbx",
    "cell": "Environment/Props/Generator.fbx",
    "fire_stove": "Environment/Props/Stove.fbx",
    "workbench": "Environment/Props/Table_Workbench.fbx",
    "relay": "Environment/Props/Terminal.fbx",
    "barrel": "Environment/Props/Barrel_Fuel.fbx",
    "lantern": "Environment/Props/Lantern.fbx",
}


def export_one(name, relative):
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete(use_global=False)
    bpy.ops.import_scene.fbx(filepath=str(SOURCE / relative), use_anim=False)
    meshes = [obj for obj in bpy.context.scene.objects if obj.type == "MESH"]
    if not meshes:
        raise RuntimeError(f"No mesh in {relative}")
    if name in ("warden", "survivor", "guard", "administrator", "infected", "spitter"):
        for obj in meshes:
            bpy.ops.object.select_all(action="DESELECT")
            obj.select_set(True)
            bpy.context.view_layer.objects.active = obj
            modifier = obj.modifiers.new("GameLOD", "DECIMATE")
            modifier.ratio = 0.42
            for _ in range(len(obj.modifiers) - 1):
                bpy.ops.object.modifier_move_up(modifier=modifier.name)
            bpy.ops.object.modifier_apply(modifier=modifier.name)

    # Blender's FBX importer applies its axis/unit conversion to matrix_world.
    # Bake the bind/rest pose so the renderer does not need an FBX skeleton.
    vertices = []
    faces = []
    for obj in meshes:
        mesh = obj.data
        mesh.calc_loop_triangles()
        offset = len(vertices)
        vertices.extend(tuple(obj.matrix_world @ vertex.co) for vertex in mesh.vertices)
        uv_layer = mesh.uv_layers.active
        for triangle in mesh.loop_triangles:
            rgb = (0.8, 0.8, 0.8)
            if uv_layer:
                uv = sum((uv_layer.data[index].uv for index in triangle.loops), Vector((0, 0))) / 3
                px = min(ATLAS.size[0] - 1, max(0, int((uv.x % 1) * ATLAS.size[0])))
                py = min(ATLAS.size[1] - 1, max(0, int((uv.y % 1) * ATLAS.size[1])))
                pixel = 4 * (py * ATLAS.size[0] + px)
                rgb = tuple(PIXELS[pixel + channel] for channel in range(3))
            faces.append((tuple(offset + index for index in triangle.vertices), rgb))

    lower = [min(vertex[i] for vertex in vertices) for i in range(3)]
    upper = [max(vertex[i] for vertex in vertices) for i in range(3)]
    if name in ("floor", "road"):
        top_colors = [rgb for indices, rgb in faces if all(vertices[index][2] >= upper[2] - .03 for index in indices)]
        if not top_colors:
            raise RuntimeError(f"No top surface in {relative}")
        color = tuple(sum(rgb[i] for rgb in top_colors) / len(top_colors) for i in range(3))
        vertices = [(lower[0], lower[1], upper[2]), (upper[0], lower[1], upper[2]),
                    (upper[0], upper[1], upper[2]), (lower[0], upper[1], upper[2])]
        faces = [((0, 1, 2), color), ((0, 2, 3), color)]
    center_x = (lower[0] + upper[0]) / 2
    center_y = (lower[1] + upper[1]) / 2
    # Character and prop origins are at the feet/ground. Floor and road use
    # their own centered tiles so a single tile Actor can place them.
    scale = (0.5 if name == "floor" else 0.25 if name in ("road", "wall_fragment") else
             0.7 if name in ("warden", "survivor", "guard", "administrator") else
             0.8 if name in ("infected", "spitter") else
             0.6 if name.startswith("wall_") or name.startswith("ruined_wall") or name == "roof" else
             0.65 if name == "pillar" else 0.8)
    with (DEST / f"{name}.obj").open("w", encoding="ascii", newline="\n") as target:
        target.write(f"# Ashfall_Kit/{relative}; static rest-pose render mesh\n")
        for x, y, z in vertices:
            ground = upper[2] if name in ("floor", "road") else lower[2]
            target.write(f"v {(x-center_x)*scale:.5f} {(y-center_y)*scale:.5f} {(z-ground)*scale:.5f}\n")
        for (a, b, c), (r, g, bl) in faces:
            target.write(f"f {a+1} {b+1} {c+1} {r:.4f} {g:.4f} {bl:.4f}\n")
    print(f"ASHFALL {name}: {len(vertices)} vertices {len(faces)} faces; bounds {lower} {upper}")


DEST.mkdir(parents=True, exist_ok=True)
for asset_name, source_path in ASSETS.items():
    export_one(asset_name, source_path)


def assemble_building(name, ruin=False):
    parts = []
    for source, ox, oy, oz, quarter in (
        ("ruined_wall_a" if ruin else "wall_door", 0, 1.2, 0, 0),
        ("ruined_wall_b" if ruin else "wall_window", 0, -1.2, 0, 0),
        ("ruined_wall_a" if ruin else "wall_solid", -1.2, 0, 0, 1),
        ("ruined_wall_b" if ruin else "wall_window", 1.2, 0, 0, 1),
        ("roof", 0, 0, 1.8, 0),
    ):
        parts.append((source, ox, oy, oz, quarter))
    vertices = []
    faces = []
    for source, ox, oy, oz, quarter in parts:
        offset = len(vertices)
        for line in (DEST / f"{source}.obj").read_text(encoding="ascii").splitlines():
            if line.startswith("v "):
                x, y, z = map(float, line[2:].split())
                if quarter:
                    x, y = -y, x
                vertices.append((x + ox, y + oy, z + oz))
            elif line.startswith("f "):
                values = line[2:].split()
                faces.append((tuple(int(value) + offset for value in values[:3]), values[3:]))
    with (DEST / f"{name}.obj").open("w", encoding="ascii", newline="\n") as target:
        target.write("# House assembled from Ashfall architecture meshes\n")
        for x, y, z in vertices:
            target.write(f"v {x:.5f} {y:.5f} {z:.5f}\n")
        for (a, b, c), color in faces:
            target.write(f"f {a} {b} {c} {' '.join(color)}\n")


assemble_building("building")
assemble_building("building_ruined", ruin=True)


CLIPS = {"idle": ("Idle", 6), "walk": ("Walk", 12), "run": ("Run", 10),
         "attack": ("Attack", 8), "hit": ("Hit", 4)}


def export_animation(name, relative, skeleton):
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete(use_global=False)
    bpy.ops.import_scene.fbx(filepath=str(SOURCE / relative), use_anim=False)
    obj = next(item for item in bpy.context.scene.objects if item.type == "MESH" and item.parent and item.parent.type == "ARMATURE")
    rig = obj.parent
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    modifier = obj.modifiers.new("GameLOD", "DECIMATE")
    modifier.ratio = 0.42
    for _ in range(len(obj.modifiers) - 1):
        bpy.ops.object.modifier_move_up(modifier=modifier.name)
    bpy.ops.object.modifier_apply(modifier=modifier.name)
    bind_vertices = [obj.matrix_world @ vertex.co for vertex in obj.data.vertices]
    center_x = (min(v.x for v in bind_vertices) + max(v.x for v in bind_vertices)) / 2
    center_y = (min(v.y for v in bind_vertices) + max(v.y for v in bind_vertices)) / 2
    ground = min(v.z for v in bind_vertices)
    scale = 0.8 if skeleton != "SK_Human_A" else 0.7

    for clip_name, (fbx_name, frame_count) in CLIPS.items():
        before = set(bpy.context.scene.objects)
        bpy.ops.import_scene.fbx(filepath=str(SOURCE / "Animations" / skeleton / (fbx_name + ".fbx")), use_anim=True)
        imported = list(set(bpy.context.scene.objects) - before)
        clip_rig = next(item for item in imported if item.type == "ARMATURE")
        action = clip_rig.animation_data.action
        rig.animation_data_create()
        rig.animation_data.action = action
        rig.animation_data.action_slot = action.slots[0]
        start, stop = action.frame_range
        period = stop - start
        for frame_index in range(frame_count):
            bpy.context.scene.frame_set(round(start + period * frame_index / frame_count))
            depsgraph = bpy.context.evaluated_depsgraph_get()
            evaluated = obj.evaluated_get(depsgraph)
            mesh = evaluated.to_mesh()
            mesh.calc_loop_triangles()
            vertices = [evaluated.matrix_world @ vertex.co for vertex in mesh.vertices]
            uv_layer = mesh.uv_layers.active
            output = DEST / f"{name}_{clip_name}_{frame_index}.obj"
            with output.open("w", encoding="ascii", newline="\n") as target:
                target.write(f"# Ashfall animated {relative} {fbx_name} frame {frame_index}\n")
                for vertex in vertices:
                    target.write(f"v {(vertex.x-center_x)*scale:.5f} {(vertex.y-center_y)*scale:.5f} {(vertex.z-ground)*scale:.5f}\n")
                for triangle in mesh.loop_triangles:
                    rgb = (0.8, 0.8, 0.8)
                    if uv_layer:
                        uv = sum((uv_layer.data[index].uv for index in triangle.loops), Vector((0, 0))) / 3
                        px = min(ATLAS.size[0] - 1, max(0, int((uv.x % 1) * ATLAS.size[0])))
                        py = min(ATLAS.size[1] - 1, max(0, int((uv.y % 1) * ATLAS.size[1])))
                        pixel = 4 * (py * ATLAS.size[0] + px)
                        rgb = tuple(PIXELS[pixel + channel] for channel in range(3))
                    a, b, c = triangle.vertices
                    target.write(f"f {a+1} {b+1} {c+1} {rgb[0]:.4f} {rgb[1]:.4f} {rgb[2]:.4f}\n")
            evaluated.to_mesh_clear()
        rig.animation_data.action = None
        bpy.ops.object.select_all(action="DESELECT")
        for item in imported:
            item.select_set(True)
        bpy.ops.object.delete(use_global=False)
    print(f"ASHFALL animation {name}: {sum(count for _, count in CLIPS.values())} poses")


for model_name, rig_name in (("warden", "SK_Human_A"), ("survivor", "SK_Human_A"),
                             ("administrator", "SK_Human_A"),
                             ("infected", "SK_Minoris_Razorling"), ("spitter", "SK_Minoris_Spitter")):
    export_animation(model_name, ASSETS[model_name], rig_name)

for clip_name, (_, count) in CLIPS.items():
    for frame_index in range(count):
        copyfile(DEST / f"warden_{clip_name}_{frame_index}.obj", DEST / f"guard_{clip_name}_{frame_index}.obj")
