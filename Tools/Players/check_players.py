"""Open each exported .blend in headless Blender and verify its render dependencies."""
from pathlib import Path
import bpy

sources = sorted((Path(__file__).parent / "Blender").glob("SKM_Fut_*.blend"))
assert len(sources) == 13, len(sources)
for path in sources:
    bpy.ops.wm.open_mainfile(filepath=str(path), load_ui=False)
    athlete = bpy.data.objects[path.stem]
    rig = athlete.find_armature()
    assert rig and all(name in rig.data.bones for name in ("pelvis", "head", "foot_l", "foot_r"))
    assert len(athlete.vertex_groups) and len(athlete.data.uv_layers) >= 2
    textures = {node.image for mat in athlete.data.materials
                for node in mat.node_tree.nodes if node.type == "TEX_IMAGE"}
    assert len(textures) >= 2 and all(tex and tex.packed_file for tex in textures), path
    print("Verified", path.name, len(athlete.data.vertices), "vertices", len(textures), "packed images")
