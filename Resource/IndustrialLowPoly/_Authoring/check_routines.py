import bpy,sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
import capture_preview as P
bpy.ops.wm.open_mainfile(filepath=str(P.ROOT/'Source/NPC_Districts.blend'),load_ui=False,use_scripts=False)
r=next(o for o in bpy.context.scene.objects if o.type=='ARMATURE')
print('RIG',r.name,'NLA',len(r.animation_data.nla_tracks))
for name in ['H_Idle','H_PhoneCall','H_WorkIdle','H_Talk','H_Shelter','H_CarryWalk']:
    a=bpy.data.actions[name];P.setaction(r,a);P.frame(16);bpy.context.view_layer.update()
    print('POSE',name,'slot',r.animation_data.action_slot,'RUA',tuple(r.pose.bones['upperarm.R'].rotation_quaternion),'RFA',tuple(r.pose.bones['forearm.R'].rotation_quaternion),'HAND',tuple(r.pose.bones['hand.R'].head),'HEAD',tuple(r.pose.bones['head'].head))