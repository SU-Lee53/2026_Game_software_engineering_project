import bpy,sys,json,math
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
import common as C
import capture_city as V
import capture_preview as P
ROOT=C.ROOT

def main():
    bpy.ops.wm.open_mainfile(filepath=str(ROOT/'Source/City/City_StreetAndDutyLibrary.blend'),load_ui=False,use_scripts=False)
    originals=list(bpy.context.scene.objects)
    for o in originals:o.hide_set(True);o.hide_render=True
    byid={o.get('asset_id'):o for o in originals if o.get('asset_id') and o.get('lod')==0}
    s=bpy.context.scene;s.render.engine='CYCLES';s.cycles.device='CPU';s.cycles.samples=20;s.cycles.use_denoising=True;s.render.image_settings.file_format='PNG';s.render.image_settings.color_mode='RGBA'
    s.render.resolution_x=1200;s.render.resolution_y=820;s.render.resolution_percentage=100
    s.view_settings.view_transform='Standard';s.view_settings.look='None'
    world=bpy.data.worlds.new('AssemblyWorld');world.use_nodes=True;world.node_tree.nodes['Background'].inputs['Color'].default_value=(.43,.47,.48,1);world.node_tree.nodes['Background'].inputs['Strength'].default_value=.8;s.world=world
    bpy.ops.object.light_add(type='SUN',location=(0,-12,28));sun=bpy.context.object;sun.rotation_euler=(math.radians(28),math.radians(-24),math.radians(-28));sun.data.energy=2;sun.data.angle=.35
    bpy.ops.object.camera_add();cam=bpy.context.object;cam.data.type='ORTHO';s.camera=cam
    V.make_mat('REF_GROUND',(.62,.65,.62));V.make_mat('REF_MAN',(.12,.15,.16))
    examples=json.loads((ROOT/'Documentation/CityStreetModuleConnections.json').read_text(encoding='utf-8-sig'))['examples']
    for ex in examples:
        copied=[]
        for instance in ex['instances']:
            original=byid[instance['asset']];newroot=original.copy();s.collection.objects.link(newroot);newroot.location=instance['position'];newroot.rotation_euler=(0,0,math.radians(instance['yaw']));newroot.hide_set(False);newroot.hide_render=False;copied.append(newroot)
            for child in originals:
                if child.parent!=original:continue
                new=child.copy();s.collection.objects.link(new);new.parent=newroot;new.hide_set(False);new.hide_render=False;copied.append(new)
        if ex['id']=='ServiceBay':copied+=V.reference(3.0,-.85)
        P.fit(cam,P.bounds(),(.40,-1.3,.80) if ex['id']!='ServiceBay' else (.60,-1.3,.75),1.16)
        ground=C.box('AssemblyGround',(0,0,-.07),(300,300,.1),'REF_GROUND');copied.append(ground)
        P.render(ROOT/'Previews/City'/('Assembly_'+ex['id']+'.png'))
        for o in reversed(copied):bpy.data.objects.remove(o,do_unlink=True)
        print('CITY_ASSEMBLY_PREVIEW',ex['id'],flush=True)
if __name__=='__main__':main()
