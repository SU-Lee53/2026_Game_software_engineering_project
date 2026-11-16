import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).parent))
import capture_preview as C
C.thumb(next(e for e in C.CAT if e['id']=='H_Face_Neutral'))
for o in C.meshobjects():
    me=o.evaluated_get(C.bpy.context.evaluated_depsgraph_get()).to_mesh()
    points=C.np.array([o.matrix_world@v.co for v in me.vertices])
    print('MESH_BOUND',o.name,len(points),points.min(axis=0),points.max(axis=0),flush=True)
    o.to_mesh_clear()
cam=C.bpy.context.scene.camera
print('CAMERA',list(cam.location),list(cam.rotation_euler),cam.data.ortho_scale,flush=True)
print('FRAME',[tuple(p) for p in cam.data.view_frame(scene=C.bpy.context.scene)],flush=True)