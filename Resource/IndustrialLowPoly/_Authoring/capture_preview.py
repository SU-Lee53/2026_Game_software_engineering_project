import bpy, math, json, os, sys, tempfile
from pathlib import Path
from mathutils import Vector
import numpy as np
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'PreviewDocument'
tempfile.tempdir=str(ROOT/'_Temp'); os.environ['TMP']=tempfile.tempdir; os.environ['TEMP']=tempfile.tempdir
CAT=json.loads((ROOT/'Documentation/AssetCatalog.json').read_text(encoding='utf-8-sig'))
records=[]; motions=[]

def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.preferences.filepaths.temporary_directory=tempfile.tempdir
    bpy.context.scene.render.fps=30

def setup(width=640,height=640):
    s=bpy.context.scene; s.render.engine='BLENDER_WORKBENCH'
    s.render.resolution_x=width; s.render.resolution_y=height; s.render.resolution_percentage=100
    s.render.image_settings.file_format='PNG'; s.render.film_transparent=False
    sh=s.display.shading; sh.light='STUDIO'; sh.color_type='MATERIAL'; sh.show_shadows=True
    sh.show_cavity=True; sh.cavity_type='BOTH'; sh.show_specular_highlight=True
    sh.background_type='VIEWPORT'; sh.background_color=(.79,.825,.815)
    s.view_settings.view_transform='Standard'; s.view_settings.look='Medium High Contrast' if 'Medium High Contrast' in [i.name for i in s.bl_rna.properties] else 'None'
    s.render.fps=30
    for mat in bpy.data.materials:
        if not mat.use_nodes: continue
        bs=next((n for n in mat.node_tree.nodes if n.type=='BSDF_PRINCIPLED'),None)
        if bs is None: continue
        base=bs.inputs['Base Color']; colour=list(base.default_value)
        if base.is_linked:
            node=base.links[0].from_node
            if node.type=='TEX_IMAGE' and node.image:
                pix=np.array(node.image.pixels[:],dtype=np.float32).reshape(-1,4)
                if len(pix): colour[:3]=pix[::max(1,len(pix)//1024),:3].mean(axis=0).tolist()
        mat.diffuse_color=(*colour[:3],bs.inputs['Alpha'].default_value)
    bpy.ops.object.camera_add()
    cam=bpy.context.object; cam.name='CAPTURE_Camera'; cam.data.type='ORTHO'; s.camera=cam
    return cam

def meshobjects(): return [o for o in bpy.context.scene.objects if o.type=='MESH' and not o.hide_render and o.visible_get()]

def bounds():
    dg=bpy.context.evaluated_depsgraph_get(); bpy.context.view_layer.update(); pts=[]
    for o in meshobjects():
        ob=o.evaluated_get(dg)
        evaluated=ob.to_mesh()
        pts += [ob.matrix_world@v.co for v in evaluated.vertices]
        ob.to_mesh_clear()
    if not pts: raise RuntimeError('No visible mesh to capture')
    return pts

def fit(cam,pts,view=(.62,-1.3,.63),pad=1.2):
    arr=np.array(pts); centre=Vector((arr.min(axis=0)+arr.max(axis=0))*.5)
    direction=Vector(view).normalized(); cam.location=centre+direction*max(3,float(np.linalg.norm(np.ptp(arr,axis=0)))*3)
    cam.rotation_euler=(centre-cam.location).to_track_quat('-Z','Y').to_euler()
    q=cam.rotation_euler.to_quaternion(); right=q@Vector((1,0,0)); up=q@Vector((0,1,0))
    w=max(p.dot(right) for p in pts)-min(p.dot(right) for p in pts)
    h=max(p.dot(up) for p in pts)-min(p.dot(up) for p in pts)
    centre+=right*((max(p.dot(right) for p in pts)+min(p.dot(right) for p in pts))*.5-centre.dot(right))
    centre+=up*((max(p.dot(up) for p in pts)+min(p.dot(up) for p in pts))*.5-centre.dot(up))
    cam.location=centre+direction*max(3,float(np.linalg.norm(np.ptp(arr,axis=0)))*3)
    s=bpy.context.scene; aspect=s.render.resolution_x/s.render.resolution_y
    cam.data.ortho_scale=1
    camera_frame=cam.data.view_frame(scene=s)
    spanx=max(v.x for v in camera_frame)-min(v.x for v in camera_frame)
    spany=max(v.y for v in camera_frame)-min(v.y for v in camera_frame)
    cam.data.ortho_scale=max(h/spany,w/spanx,.07)*pad; cam.data.clip_end=1000
    bpy.context.view_layer.update()
    return centre

def render(path):
    path=Path(path); path.parent.mkdir(parents=True,exist_ok=True)
    if path.exists(): path.unlink()
    bpy.context.scene.render.filepath=str(path); bpy.ops.render.render(write_still=True)

def setaction(rig,act):
    rig.data.pose_position='POSE'; rig.animation_data_create()
    for tr in rig.animation_data.nla_tracks: tr.mute=True
    rig.animation_data.action=act
    if len(act.slots): rig.animation_data.action_slot=act.slots[0]

def frame(value):
    integer=int(value); bpy.context.scene.frame_set(integer,subframe=value-integer)

def thumb(entry):
    name=entry['id']; dest=OUT/'Images'/(name+'.png')
    reset(); bpy.ops.import_scene.gltf(filepath=str(ROOT/entry['file']))
    for o in bpy.context.scene.objects:
        if o.type=='ARMATURE':
            o.data.pose_position='REST'
            if '/Presets/' in entry['file']:
                act=bpy.data.actions.get('H_Idle' if name.startswith('H_') else 'D_Idle')
                if act: setaction(o,act)
    frame(1); cam=setup()
    view=(.58,-1.3,.58)
    if name.startswith('N_Ground') or 'Water_2x2' in name: view=(.5,-1,1.1)
    fit(cam,bounds(),view,1.22); render(dest)
    records.append({'id':name,'file':entry['file'],'image':'Images/'+name+'.png','category':entry['file'].split('/')[1],'slot':entry.get('slot'),'triangles':entry['triangles'],'skeletal':entry['skeletal']})
    print('CAPTURE_THUMB',name,flush=True)

def source_group(kind):
    human=kind=='Human'; src='Humans_Modular' if human else 'Dogs_Modular'
    config=json.loads((ROOT/'Documentation'/('HumanAssembly.json' if human else 'DogAssembly.json')).read_text(encoding='utf-8-sig'))
    bpy.ops.wm.open_mainfile(filepath=str(ROOT/'Source'/(src+'.blend')),load_ui=False,use_scripts=False)
    original=next(o for o in bpy.context.scene.objects if o.type=='ARMATURE')
    for o in list(bpy.context.scene.objects): o.hide_set(True); o.hide_render=True
    rigs=[]; keys=list(config['presets'])
    spacing=1.4 if human else 1.65
    for i,key in enumerate(keys):
        rig=original.copy(); rig.data=original.data.copy(); bpy.context.collection.objects.link(rig)
        rig.name='PREVIEW_'+key; rig.hide_set(False); rig.hide_render=False
        rig.location.x=(i-(len(keys)-1)*.5)*spacing; rigs.append(rig)
        for part in config['presets'][key]:
            srcobj=bpy.data.objects[part]; o=srcobj.copy(); bpy.context.collection.objects.link(o)
            o.name=key+'__'+part; o.parent=rig; o.hide_set(False); o.hide_render=False; o.hide_viewport=False
            for mod in o.modifiers:
                if mod.type=='ARMATURE': mod.object=rig
    return rigs,config['actions'],keys

def capture_clip(ident,rigs,act,width,height,view,subjects,category,relative_file=None):
    for r in rigs: setaction(r,act)
    s=bpy.context.scene; first,last=map(float,act.frame_range)
    seconds=(last-first)/30
    cam=setup(width,height); allpts=[]
    for t in [0,.25,.5,.75,1]:
        frame(first+(last-first)*t); allpts+=bounds()
    fit(cam,allpts,view,1.19)
    folder=OUT/'_Frames'/ident; folder.mkdir(parents=True,exist_ok=True)
    count=max(2,math.ceil(seconds*12)+1)
    for i in range(count):
        value=first+(last-first)*i/(count-1); frame(value); render(folder/('%04d.png'%i))
    bpy.data.objects.remove(cam,do_unlink=True)
    motions.append({'id':ident,'action':act.name,'category':category,'subjects':subjects,'source':relative_file,'seconds':seconds,'fps':12,'frame_count':count,'frames':'_Frames/'+ident,'gif':'Animations/'+ident+'.gif','strip':'MotionSheets/'+ident+'.png','loop_action':bool(act.get('loop',False))})
    print('CAPTURE_MOTION',ident,count,flush=True)

def character_motion(kind):
    rigs,actions,subjects=source_group(kind)
    human=kind=='Human'
    for name in actions:
        capture_clip(name,rigs,bpy.data.actions[name],1100 if human else 900,530 if human else 520,(.15,-1,.29) if human else (.7,-1.3,.6),subjects,'Humans' if human else 'Dogs')
    cam=setup(1500 if human else 1200,720 if human else 680)
    idle=bpy.data.actions['H_Idle' if human else 'D_Idle']
    for r in rigs: setaction(r,idle)
    frame(1); fit(cam,bounds(),(.15,-1,.32) if human else (.7,-1.3,.6),1.18)
    render(OUT/'Images'/('Overview_'+kind+'.png'))
    bpy.data.objects.remove(cam,do_unlink=True)
    # Default pose and every available swap part spread into a labelled image catalogue elsewhere.

def environment_motions():
    entries=[e for e in CAT if e.get('mechanism') or e.get('action')]
    for entry in entries:
        reset(); bpy.ops.import_scene.gltf(filepath=str(ROOT/entry['file']))
        rigs=[o for o in bpy.context.scene.objects if o.type=='ARMATURE']
        act=bpy.data.actions[entry.get('mechanism') or entry.get('action')]
        ident=act.name
        act['loop']=bool(entry.get('loop',False))
        capture_clip(ident,rigs,act,640,560,(.7,-1.3,.65),[entry['id']],entry['file'].split('/')[1],entry['file'])

def turntables():
    for entry in [e for e in CAT if '/Presets/' in e['file']]:
        reset(); bpy.ops.import_scene.gltf(filepath=str(ROOT/entry['file']))
        for rig in [o for o in bpy.context.scene.objects if o.type=='ARMATURE']:
            setaction(rig,bpy.data.actions['H_Idle' if entry['id'].startswith('H_') else 'D_Idle'])
        frame(1); cam=setup(640,640); pts=bounds(); arr=np.array(pts); centre=Vector((arr.min(axis=0)+arr.max(axis=0))*.5)
        extent=float(np.linalg.norm(np.ptp(arr,axis=0))); cam.data.ortho_scale=extent*1.18
        ident=entry['id']+'_Turntable'; folder=OUT/'_Frames'/ident; folder.mkdir(parents=True,exist_ok=True)
        for i in range(36):
            a=i*math.tau/36; cam.location=centre+Vector((math.sin(a)*extent*3,-math.cos(a)*extent*3,extent*.95))
            cam.rotation_euler=(centre-cam.location).to_track_quat('-Z','Y').to_euler(); render(folder/('%04d.png'%i))
        motions.append({'id':ident,'action':'360 Turntable','category':entry['file'].split('/')[1],'subjects':[entry['id']],'source':entry['file'],'seconds':3,'fps':12,'frame_count':36,'frames':'_Frames/'+ident,'gif':'Animations/'+ident+'.gif','strip':'MotionSheets/'+ident+'.png','loop_action':True,'turntable':True})
        print('CAPTURE_TURNTABLE',ident,flush=True)

def main():
    mode=sys.argv[-1]
    if mode=='sample':
        wanted=['H_Civilian','D_Rottweiler','A_House_Rowhouse','P_Table_Wood']
        for name in wanted: thumb(next(e for e in CAT if e['id']==name))
    elif mode=='all':
        for e in CAT: thumb(e)
        character_motion('Human'); character_motion('Dog'); environment_motions(); turntables()
    elif mode=='environment_only':
        old=json.loads((OUT/'CaptureManifest.json').read_text(encoding='utf-8-sig'))
        records.extend(old['assets'])
        motions.extend(m for m in old['motions'] if m['category'] in ('Humans','Dogs'))
        environment_motions()
    elif mode=='motion_sample':
        for kind,ident,width,height,view in [('Human','H_Walk',1100,530,(.15,-1,.29)),('Dog','D_Walk',900,520,(.7,-1.3,.6))]:
            rigs,actions,subjects=source_group(kind)
            capture_clip(ident,rigs,bpy.data.actions[ident],width,height,view,subjects,'Humans' if kind=='Human' else 'Dogs')
    elif mode=='motion':
        character_motion('Human'); character_motion('Dog'); environment_motions(); turntables()
    out={'assets':records,'motions':motions,'render_engine':'Blender Workbench studio material colours','screen_review_authorized':True}
    (OUT/('SampleManifest.json' if mode.endswith('sample') else 'CaptureManifest.json')).write_text(json.dumps(out,ensure_ascii=False,indent=2)+'\n',encoding='utf-8-sig',newline='\r\n')
    print('CAPTURE_COMPLETE',len(records),len(motions),flush=True)
if __name__ == '__main__': main()