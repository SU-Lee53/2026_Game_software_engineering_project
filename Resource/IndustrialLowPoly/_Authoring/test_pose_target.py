import bpy,sys,math
from pathlib import Path
from mathutils import Matrix,Vector
sys.path.insert(0,str(Path(__file__).resolve().parent))
import common as C
bpy.ops.wm.open_mainfile(filepath=str(C.ROOT/'Source/NPC_Districts.blend'),load_ui=False,use_scripts=False)
rig=next(o for o in bpy.context.scene.objects if o.type=='ARMATURE');rig.animation_data.action=None
for p in rig.pose.bones:p.rotation_quaternion=(1,0,0,0);p.location=(0,0,0)
def pm(name):
    pb=rig.pose.bones[name];b=pb.bone;basis=Matrix.Translation(pb.location)@pb.rotation_quaternion.to_matrix().to_4x4()
    return pm(pb.parent.name)@pb.parent.bone.matrix_local.inverted()@b.matrix_local@basis if pb.parent else b.matrix_local@basis
def aim(name,target):
    pb=rig.pose.bones[name];b=pb.bone;parent=pm(pb.parent.name)@pb.parent.bone.matrix_local.inverted()@b.matrix_local if pb.parent else b.matrix_local
    direction=Vector(target)-parent.translation
    targetq=(b.tail_local-b.head_local).rotation_difference(direction)@b.matrix_local.to_quaternion()
    pb.rotation_quaternion=parent.to_quaternion().inverted()@targetq
un='upperarm.R';fn='forearm.R';shoulder=pm(un).translation;target=Vector((-.145,-.04,1.555));axis=(target-shoulder).normalized();d=(target-shoulder).length
l1=rig.data.bones[un].length;l2=rig.data.bones[fn].length;a=(l1*l1-l2*l2+d*d)/(2*d);h=math.sqrt(l1*l1-a*a)
bend=Vector((-.43,-.10,1.27))-shoulder;bend=(bend-axis*bend.dot(axis)).normalized();elbow=shoulder+axis*a+bend*h
aim(un,elbow);aim(fn,target);aim('hand.R',target+Vector((0,0,.12)));bpy.context.view_layer.update()
print('IK_EXPECT',list(elbow),list(target));print('IK_RESULT',list(rig.pose.bones[fn].head),list(rig.pose.bones['hand.R'].head));print('VECTOR',list(rig.data.bones[fn].vector),list(rig.data.bones[fn].tail_local-rig.data.bones[fn].head_local))
assert (rig.pose.bones['hand.R'].head-target).length<.001