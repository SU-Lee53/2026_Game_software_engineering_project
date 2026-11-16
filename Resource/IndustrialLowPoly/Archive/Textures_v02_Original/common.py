import bpy, math, json, os, random
from pathlib import Path
from mathutils import Vector, Quaternion, Euler
import numpy as np
ROOT = Path(__file__).resolve().parents[1]
FPS = 30
CATALOG = []
M = {}

def reset():
    bpy.ops.object.mode_set(mode='OBJECT') if bpy.context.object and bpy.context.object.mode != 'OBJECT' else None
    bpy.ops.object.select_all(action='SELECT')
    bpy.ops.object.delete(use_global=False)
    for a in list(bpy.data.actions): bpy.data.actions.remove(a)
    s = bpy.context.scene
    s.unit_settings.system = 'METRIC'
    s.unit_settings.scale_length = 1.0
    s.render.fps = FPS
    s.frame_start = 1
    s.frame_end = 60
    s['asset_pack'] = 'Ash District / Industrial Low Poly'
    s['units'] = 'metres; Blender Z up, -Y forward; glTF Y up, +Z forward'

def texture_image(name, array, data=False):
    path = ROOT / 'Textures' / (name + '.png')
    n = array.shape[0]
    img = bpy.data.images.new(name, width=n, height=n, alpha=True)
    img.colorspace_settings.name = 'Non-Color' if data else 'sRGB'
    rgba = np.ones((n,n,4), dtype=np.float32)
    if array.ndim == 2: rgba[:,:,:3] = array[:,:,None]
    else: rgba[:,:,:3] = array[:,:,:3]
    img.pixels.foreach_set(rgba.ravel())
    img.filepath_raw = str(path)
    img.file_format = 'PNG'
    img.save()
    return img

def materials():
    global M
    palette = {
        'concrete':('#696e6c',.88), 'plaster':('#99958a',.9),
        'rust':('#774638',.87), 'steel':('#353f43',.56),
        'wood':('#655341',.86), 'canvas':('#5c6250',.94),
        'asphalt':('#363d40',.97), 'soil':('#50483b',.98),
        'grass':('#62694a',.95), 'bark':('#54493b',.96),
        'leaf':('#59634c',.92), 'water':('#3c6669',.24),
        'brick':('#815b49',.91), 'mud':('#49473b',.93)
    }
    n=256
    yy,xx=np.mgrid[0:n,0:n]/float(n)
    noise=(np.sin(2*math.pi*(7*xx+11*yy))*.28 + np.cos(2*math.pi*(17*xx-13*yy))*.18 + np.sin(2*math.pi*(37*xx+41*yy))*.1 + np.cos(2*math.pi*(3*xx+2*yy))*.3)
    for key,(hx,rough) in palette.items():
        rgb=np.array([int(hx[i:i+2],16)/255 for i in (1,3,5)])
        field=noise.copy()
        if key in ('wood','bark'): field=.55*np.sin(2*math.pi*(15*xx+.16*np.sin(2*math.pi*yy)))+.25*noise
        if key=='brick':
            row=np.floor(yy*8)
            seam=(np.mod(xx*4+np.mod(row,2)*.5,1)<.045)|(np.mod(yy*8,1)<.07)
            field=np.where(seam,-.7,noise*.4)
        if key=='rust': field=noise*.8+.32*np.sin(2*math.pi*(4*xx-3*yy))
        if key=='canvas': field=.17*np.sin(2*math.pi*64*xx)*np.cos(2*math.pi*64*yy)+noise*.15
        if key=='water': field=.4*np.sin(2*math.pi*(4*xx+3*yy))+.17*np.sin(2*math.pi*(11*xx-7*yy))
        if key in ('grass','leaf'): field=noise*.65+.22*np.sin(2*math.pi*(21*xx+3*yy))
        col=np.clip(rgb[None,None,:]*(1+field[:,:,None]*.25),0,1)
        albedo=texture_image(key+'_BaseColor',col)
        roughimg=texture_image(key+'_Roughness',np.clip(rough+field*.07,.06,1),True)
        dy,dx=np.gradient(field)
        normal=np.dstack((-dx*.4,-dy*.4,np.ones_like(field)))
        normal/=np.linalg.norm(normal,axis=2)[:,:,None]
        normalimg=texture_image(key+'_Normal',normal*.5+.5,True)
        mat=bpy.data.materials.new('MAT_'+key)
        mat.use_nodes=True
        bs=mat.node_tree.nodes.get('Principled BSDF')
        bs.inputs['Roughness'].default_value=rough
        mat.diffuse_color=(*rgb,1)
        tex=mat.node_tree.nodes.new('ShaderNodeTexImage'); tex.image=albedo
        mat.node_tree.links.new(tex.outputs['Color'],bs.inputs['Base Color'])
        tex=mat.node_tree.nodes.new('ShaderNodeTexImage'); tex.image=roughimg
        mat.node_tree.links.new(tex.outputs['Color'],bs.inputs['Roughness'])
        tex=mat.node_tree.nodes.new('ShaderNodeTexImage'); tex.image=normalimg
        normalnode=mat.node_tree.nodes.new('ShaderNodeNormalMap'); normalnode.inputs['Strength'].default_value=.28
        mat.node_tree.links.new(tex.outputs['Color'],normalnode.inputs['Color'])
        mat.node_tree.links.new(normalnode.outputs['Normal'],bs.inputs['Normal'])
        if key in ('steel','rust'): bs.inputs['Metallic'].default_value=.7 if key=='steel' else .25
        if key=='water':
            bs.inputs['Alpha'].default_value=.84
            mat.surface_render_method='DITHERED'
        M[key]=mat
    simple={
        'skin':('#b3947b',.85),'skin_dark':('#735342',.86),'skin_pale':('#c0ad98',.85),
        'cloth_dark':('#30383c',.95),'cloth_blue':('#465761',.93),'cloth_rust':('#72554b',.96),
        'leather':('#403a31',.88),'rubber':('#222a2c',.94),'black':('#171f23',.86),
        'fur_black':('#292a27',.94),'fur_tan':('#99784b',.96),'fur_sable':('#756e54',.94),
        'eye':('#c6ae72',.5),'white':('#d3c8ae',.78),'glass':('#658087',.28),
        'scar':('#845c53',.9),'orange':('#a4773b',.87),'lamp':('#d7bc77',.44),
        'leaf_dark':('#3e5144',.94),'moss':('#68704b',.96),'rope':('#807354',.94)
    }
    for key,(hx,rough) in simple.items():
        rgb=tuple(int(hx[i:i+2],16)/255 for i in (1,3,5))
        mat=bpy.data.materials.new('MAT_'+key); mat.use_nodes=True
        bs=mat.node_tree.nodes.get('Principled BSDF')
        bs.inputs['Base Color'].default_value=(*rgb,1); bs.inputs['Roughness'].default_value=rough
        if key=='lamp':
            bs.inputs['Emission Color'].default_value=(*rgb,1); bs.inputs['Emission Strength'].default_value=2
        mat.diffuse_color=(*rgb,1); M[key]=mat

def uv_project(o):
    if o.type!='MESH': return
    uv=o.data.uv_layers.active or o.data.uv_layers.new(name='UVMap')
    for poly in o.data.polygons:
        a=max(range(3),key=lambda i:abs(poly.normal[i]))
        axes=[i for i in range(3) if i!=a]
        for li in poly.loop_indices:
            p=o.data.vertices[o.data.loops[li].vertex_index].co
            uv.data[li].uv=(p[axes[0]],p[axes[1]])

def mesh(name,verts,faces,mat='steel',ids=None):
    me=bpy.data.meshes.new(name+'_Mesh'); me.from_pydata(verts,[],faces); me.update()
    o=bpy.data.objects.new(name,me); bpy.context.collection.objects.link(o)
    mats=mat if isinstance(mat,list) else [mat]
    for m in mats: me.materials.append(M[m])
    if ids:
        for p,i in zip(me.polygons,ids): p.material_index=i
    uv_project(o)
    return o

def box(name,loc,size,mat='steel',bevel=0):
    x,y,z=[v/2 for v in size]
    verts=[(loc[0]+a*x,loc[1]+b*y,loc[2]+c*z) for a,b,c in [(-1,-1,-1),(1,-1,-1),(1,1,-1),(-1,1,-1),(-1,-1,1),(1,-1,1),(1,1,1),(-1,1,1)]]
    o=mesh(name,verts,[(3,2,1,0),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7),(4,5,6,7)],mat)
    if bevel:
        bpy.context.view_layer.objects.active=o; o.select_set(True)
        mod=o.modifiers.new('Edge wear','BEVEL'); mod.width=bevel; mod.segments=1
        bpy.ops.object.modifier_apply(modifier=mod.name)
        uv_project(o); o.select_set(False)
    return o

def ringmesh(name,rings,mat='steel',n=8):
    vs=[]
    for center,rx,ry in rings:
        vs.extend([(center[0]+rx*math.cos(2*math.pi*i/n),center[1]+ry*math.sin(2*math.pi*i/n),center[2]) for i in range(n)])
    fs=[tuple(reversed(range(n)))]
    for j in range(len(rings)-1):
        for i in range(n): fs.append((j*n+i,j*n+(i+1)%n,(j+1)*n+(i+1)%n,(j+1)*n+i))
    fs.append(tuple((len(rings)-1)*n+i for i in range(n)))
    return mesh(name,vs,fs,mat)

def limb(name,a,b,r1,r2,mat='steel',n=8):
    av,bv=Vector(a),Vector(b); axis=(bv-av).normalized()
    u=axis.cross(Vector((0,1,0)))
    if u.length<.01: u=axis.cross(Vector((1,0,0)))
    u.normalize(); v=axis.cross(u).normalized()
    def rr(r): return (r,r) if isinstance(r,(int,float)) else r
    vs=[]
    for c,r in ((av,rr(r1)),(bv,rr(r2))):
        vs.extend([tuple(c+u*r[0]*math.cos(i*2*math.pi/n)+v*r[1]*math.sin(i*2*math.pi/n)) for i in range(n)])
    fs=[tuple(reversed(range(n))),tuple(n+i for i in range(n))]
    for i in range(n): fs.append((i,(i+1)%n,n+(i+1)%n,n+i))
    return mesh(name,vs,fs,mat)

def ico(name,loc,scale,mat='steel',sub=1):
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=sub,radius=1,location=loc)
    o=bpy.context.object; o.name=name
    o.scale=scale
    bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
    # bake object location so every swap part has the identical origin
    for v in o.data.vertices: v.co+=o.location
    o.location=(0,0,0); o.data.materials.append(M[mat]); uv_project(o)
    return o

def join(name,objects):
    bpy.ops.object.select_all(action='DESELECT')
    for o in objects: o.select_set(True)
    bpy.context.view_layer.objects.active=objects[0]
    bpy.ops.object.join(); o=bpy.context.object; o.name=name
    bpy.ops.object.select_all(action='DESELECT')
    return o

def weights(o,bone):
    g=o.vertex_groups.get(bone) or o.vertex_groups.new(name=bone)
    g.add(list(range(len(o.data.vertices))),1,'REPLACE')
    return o

def bind(o,rig):
    o.parent=rig
    mod=o.modifiers.new('Shared skeleton','ARMATURE'); mod.object=rig
    o['skeleton_id']=rig['skeleton_id']; o['origin_contract']='shared rest-space; never centre individual part'
    return o

def rig(name,spec,ident):
    data=bpy.data.armatures.new(name+'_Data'); ob=bpy.data.objects.new(name,data)
    bpy.context.collection.objects.link(ob); bpy.context.view_layer.objects.active=ob
    ob.select_set(True); bpy.ops.object.mode_set(mode='EDIT')
    for bn,h,t,parent in spec:
        b=data.edit_bones.new(bn); b.head=h; b.tail=t
        if parent: b.parent=data.edit_bones[parent]
    bpy.ops.object.mode_set(mode='OBJECT'); ob.select_set(False)
    ob['skeleton_id']=ident; ob.show_in_front=True
    for pb in ob.pose.bones: pb.rotation_mode='QUATERNION'
    return ob

def rotate(pb,xyz):
    q=pb.bone.matrix_local.to_quaternion()
    pb.rotation_quaternion=q.inverted() @ Euler(xyz,'XYZ').to_quaternion() @ q

def translate(pb,xyz):
    pb.location=pb.bone.matrix_local.to_3x3().inverted() @ Vector(xyz)

def action(rig,name,frames,pose,loop=False):
    rig.animation_data_create(); rig.animation_data.action=None
    act=bpy.data.actions.new(name); act.use_fake_user=True
    rig.animation_data.action=act
    for frame in range(1,frames+1):
        for pb in rig.pose.bones:
            pb.rotation_quaternion=(1,0,0,0); pb.location=(0,0,0); pb.scale=(1,1,1)
        pose((frame-1)/max(1,frames-1),frame)
        for pb in rig.pose.bones:
            pb.keyframe_insert('rotation_quaternion',frame=frame,group=pb.name)
            pb.keyframe_insert('location',frame=frame,group=pb.name)
    act['loop']=loop; act['fps']=FPS
    act['duration_seconds']=(frames-1)/FPS
    # Runtime interpolation is explicitly linear for predictable cycles.
    for slot in act.slots:
        for layer in act.layers:
            for strip in layer.strips:
                bag=strip.channelbag(slot)
                if bag:
                    for fc in bag.fcurves:
                        for k in fc.keyframe_points: k.interpolation='LINEAR'
    return act

def export(name,objs,folder,animations=False,extra=None):
    bpy.ops.object.select_all(action='DESELECT')
    for o in objs:
        o.hide_set(False); o.hide_viewport=False; o.hide_render=False; o.select_set(True)
    if objs: bpy.context.view_layer.objects.active=objs[0]
    path=ROOT/'Exports'/folder/(name+'.glb'); path.parent.mkdir(parents=True,exist_ok=True)
    bpy.ops.export_scene.gltf(filepath=str(path),export_format='GLB',use_selection=True,
        export_yup=True,export_animations=animations,export_animation_mode='ACTIONS',
        export_anim_single_armature=any(o.type=='ARMATURE' and o.get('skeleton_id') in ('AD_HUMAN_V1','AD_DOG_V1') for o in objs),
        export_optimize_animation_size=False,export_anim_slide_to_zero=True,export_frame_range=False,
        export_skins=True,export_all_influences=False,export_extras=True,
        export_materials='EXPORT',export_texcoords=True,export_normals=True)
    record={'id':name,'file':str(path.relative_to(ROOT)).replace('\\','/'),
        'meshes':len([o for o in objs if o.type=='MESH']),
        'triangles':sum(sum(len(p.vertices)-2 for p in o.data.polygons) for o in objs if o.type=='MESH'),
        'skeletal':any(o.type=='ARMATURE' for o in objs)}
    if extra: record.update(extra)
    CATALOG.append(record)
    return path

def save(name):
    bpy.context.scene.frame_set(1)
    for o in list(bpy.context.scene.objects):
        if o.type=='ARMATURE': label='00_Skeletons'
        elif o.get('slot'): label='Parts__'+o['slot']
        elif o.get('prefab'): label='Prefab__'+o['prefab']
        elif o.name.startswith('A_'): label='Architecture_Modules'
        elif o.name.startswith('P_'): label='Household_Props'
        elif o.name.startswith('N_'): label='Nature'
        else: label='Mechanism_Components'
        col=bpy.data.collections.get(label)
        if not col:
            col=bpy.data.collections.new(label); bpy.context.scene.collection.children.link(col)
        for old in list(o.users_collection): old.objects.unlink(o)
        col.objects.link(o)
    for area in bpy.context.screen.areas:
        if area.type=='VIEW_3D':
            area.spaces.active.clip_end=300
            area.spaces.active.region_3d.view_distance=4
            area.spaces.active.shading.type='MATERIAL'
    bpy.ops.file.pack_all()
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'Source'/(name+'.blend')))

def hide(objs):
    for o in objs: o.hide_set(True); o.hide_render=True

def preview(name,focus,scale):
    s=bpy.context.scene
    bpy.ops.object.camera_add(location=(focus[0]+scale*.8,focus[1]-scale*1.25,focus[2]+scale*.65))
    cam=bpy.context.object; cam.name='PreviewCamera'
    cam.rotation_euler=(Vector(focus)-cam.location).to_track_quat('-Z','Y').to_euler()
    cam.data.type='ORTHO'; cam.data.ortho_scale=scale
    s.camera=cam; s.render.engine='BLENDER_WORKBENCH'
    sh=s.display.shading; sh.light='STUDIO'; sh.color_type='MATERIAL'; sh.show_shadows=True
    sh.show_cavity=True; sh.cavity_type='BOTH'; sh.show_specular_highlight=True
    sh.background_type='WORLD'; sh.background_color=(.075,.09,.1)
    s.render.resolution_x=1400; s.render.resolution_y=1000; s.render.resolution_percentage=100
    s.render.image_settings.file_format='PNG'; s.render.filepath=str(ROOT/'Previews'/(name+'.png'))
    previewpath=Path(s.render.filepath)
    if previewpath.exists(): previewpath.unlink()
    bpy.ops.render.render(write_still=True)
    bpy.data.objects.remove(cam,do_unlink=True)

def write_json(path,data):
    p=ROOT/path
    p.write_text(json.dumps(data,ensure_ascii=False,indent=2)+'\n',encoding='utf-8-sig',newline='\r\n')