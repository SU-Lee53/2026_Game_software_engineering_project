import bpy,sys,json,math,os,tempfile
from pathlib import Path
from mathutils import Vector
sys.path.insert(0,str(Path(__file__).resolve().parent))
import common as C
import capture_preview as P
ROOT=C.ROOT;OUT=ROOT/'Previews/City';OUT.mkdir(parents=True,exist_ok=True)

def make_mat(name,rgb):
    m=bpy.data.materials.new(name);m.use_nodes=True;m.diffuse_color=(*rgb,1);bs=m.node_tree.nodes.get('Principled BSDF');bs.inputs['Base Color'].default_value=(*rgb,1);bs.inputs['Roughness'].default_value=.94;C.M[name]=m;return m

def reference(x,y):
    obs=[]
    for side in [-1,1]:
        obs.append(C.box('REFERENCE_leg',(x+side*.08,y,.39),(.11,.12,.78),'REF_MAN'))
        obs.append(C.box('REFERENCE_arm',(x+side*.25,y,1.14),(.10,.12,.52),'REF_MAN'))
    obs.append(C.box('REFERENCE_torso',(x,y,1.15),(.38,.18,.60),'REF_MAN'))
    obs.append(C.ico('REFERENCE_head',(x,y,1.625),(.105,.10,.125),'REF_MAN',2));return obs

def main():
    bpy.ops.wm.open_mainfile(filepath=str(ROOT/('Source/City/City_StreetAndDutyLibrary.blend' if '--streets' in sys.argv else 'Source/City/City_AssetLibrary.blend')),load_ui=False,use_scripts=False)
    originals=list(bpy.context.scene.objects)
    for o in originals:o.hide_set(True);o.hide_render=True
    s=bpy.context.scene;s.render.engine='CYCLES';s.cycles.device='CPU';s.cycles.samples=12;s.cycles.use_denoising=True;s.render.image_settings.file_format='PNG';s.render.image_settings.color_mode='RGBA';s.render.film_transparent=False
    s.view_settings.view_transform='Standard';s.view_settings.look='None'
    world=bpy.data.worlds.new('CityPreviewWorld');world.use_nodes=True;world.node_tree.nodes['Background'].inputs['Color'].default_value=(.43,.47,.48,1);world.node_tree.nodes['Background'].inputs['Strength'].default_value=.80;s.world=world
    bpy.ops.object.light_add(type='SUN',location=(0,-12,28));sun=bpy.context.object;sun.rotation_euler=(math.radians(28),math.radians(-24),math.radians(-28));sun.data.energy=2.0;sun.data.angle=.35
    bpy.ops.object.camera_add();cam=bpy.context.object;cam.data.type='ORTHO';s.camera=cam
    make_mat('REF_MAN',(.12,.15,.16));make_mat('REF_GROUND',(.62,.65,.62))
    catalog=json.loads((ROOT/'Documentation/CityAssetCatalog.json').read_text(encoding='utf-8-sig'))
    hero_ids=['C_CentralExchange','C_Ironworks_Foundry','C_Harbor_QuayCrane','C_Highland_CivicSchool','C_Sinhang_GardenPavilion']
    ids={o.get('asset_id') for o in originals if o.get('asset_id')}
    entries=[a for a in catalog['assets'] if a['id'] in ids]
    for i,entry in enumerate(entries):
        root=next(o for o in originals if o.get('asset_id')==entry['id'] and o.get('lod')==0)
        objs=[o for o in originals if o==root or o.parent==root];oldpos=root.location.copy();root.location=(0,0,0)
        for o in objs:o.hide_set(False);o.hide_render=False
        bb=entry['lods'][0]['bounds'];ref=[] if entry['family']=='StreetModules' else reference(bb['max'][0]+.55,bb['min'][1]+.35)
        s.render.resolution_x=520;s.render.resolution_y=520;s.render.resolution_percentage=100
        pts=P.bounds();P.fit(cam,pts,(.62,-1.3,.65),1.16)
        # Ground is added after fitting so it cannot enlarge the camera frame.
        ground=C.box('PREVIEW_Ground',(0,0,-.07),(400,400,.1),'REF_GROUND')
        P.render(OUT/(entry['id']+'.png'))
        if entry['id'] in hero_ids:
            s.render.resolution_x=1400;s.render.resolution_y=1100;s.cycles.samples=20;P.fit(cam,pts,(.58,-1.3,.53),1.12);P.render(OUT/(entry['id']+'_Large.png'));s.cycles.samples=12
        for o in ref+[ground]:bpy.data.objects.remove(o,do_unlink=True)
        for o in objs:o.hide_set(True);o.hide_render=True
        root.location=oldpos
        print('CITY_PREVIEW',i+1,len(entries),entry['id'],flush=True)
    print('CITY_PREVIEWS_COMPLETE',flush=True)
if __name__=='__main__':main()