import bpy,sys,os,tempfile,struct,json,hashlib,shutil,re
from pathlib import Path
import numpy as np
sys.path.insert(0,str(Path(__file__).resolve().parent))
import common as C
ROOT=C.ROOT; BACK=ROOT/'Archive/Textures_v02_Original'; BACK.mkdir(parents=True,exist_ok=True)
TMP=ROOT/'_Temp/TextureRevision03';TMP.mkdir(parents=True,exist_ok=True)
tempfile.tempdir=str(ROOT/'_Temp');os.environ['TMP']=tempfile.tempdir;os.environ['TEMP']=tempfile.tempdir
bpy.context.preferences.filepaths.temporary_directory=tempfile.tempdir;bpy.context.preferences.filepaths.save_version=0

def sha(data):return hashlib.sha256(data).hexdigest()
def write(path,obj):path.write_text(json.dumps(obj,ensure_ascii=False,indent=2)+'\n',encoding='utf-8-sig',newline='\r\n')
report={'version':'0.3','status':'pending','cause':'Directional sine-wave texture fields repeated over world surfaces.','scope':'Resource only; original PNGs, packed Blender images, embedded GLB images, runtime atlas.','glbs':[],'sources':[],'game_build_or_run':False}
for folder in ['Textures','Source']:
    out=BACK/folder;out.mkdir(exist_ok=True)
    for p in (ROOT/folder).glob('*.png' if folder=='Textures' else '*.blend'):
        if not (out/p.name).exists():shutil.copy2(p,out/p.name)
C.materials()
# Store glTF roughness in G and leave R/B white, preserving the existing
# metallicFactor and occlusion semantics rather than using a greyscale ORM.
replacement={p.stem:p.read_bytes() for p in (ROOT/'Textures').glob('*.png')}
for key,mat in C.M.items():
    base=key+'_Roughness'
    if base not in replacement:continue
    value=float(mat.node_tree.nodes.get('Principled BSDF').inputs['Roughness'].default_value)
    img=bpy.data.images.new('ORM_'+key,width=256,height=256,alpha=True);img.colorspace_settings.name='Non-Color'
    rgba=np.ones((256,256,4),dtype=np.float32);rgba[:,:,1]=value;img.pixels.foreach_set(rgba.ravel())
    img.filepath_raw=str(TMP/(base+'.png'));img.file_format='PNG';img.save()
    replacement[base]=Path(img.filepath_raw).read_bytes()

def parse(raw):
    magic,version,length=struct.unpack_from('<4sII',raw);assert magic==b'glTF' and version==2 and length==len(raw)
    off=12;doc=None;binary=None
    while off<len(raw):
        size,kind=struct.unpack_from('<II',raw,off);off+=8;chunk=raw[off:off+size];off+=size
        if kind==0x4e4f534a:doc=json.loads(chunk)
        elif kind==0x004e4942:binary=chunk
    return doc,binary

def patch_glb(path):
    raw=path.read_bytes();doc,binary=parse(raw)
    viewmap={im['bufferView']:replacement[im['name']] for im in doc.get('images',[]) if im.get('name') in replacement}
    if not viewmap:return False
    # Keep every geometry, index, joint, inverse-bind and animation byte exact.
    before=sha(json.dumps({k:doc.get(k) for k in ['nodes','meshes','skins','animations','accessors']},sort_keys=True).encode())
    payload_before={i:sha(binary[v.get('byteOffset',0):v.get('byteOffset',0)+v['byteLength']]) for i,v in enumerate(doc['bufferViews']) if i not in viewmap}
    chunks=[];out=bytearray()
    for i,view in enumerate(doc['bufferViews']):
        old=binary[view.get('byteOffset',0):view.get('byteOffset',0)+view['byteLength']]
        data=viewmap.get(i,old);out.extend(b'\0'*((-len(out))%4));view['byteOffset']=len(out);view['byteLength']=len(data);out.extend(data)
    doc['buffers'][0]['byteLength']=len(out)
    for mat in doc.get('materials',[]):
        if 'normalTexture' in mat:mat['normalTexture']['scale']=0.0
    js=json.dumps(doc,ensure_ascii=False,separators=(',',':')).encode('utf-8');js+=b' '*((-len(js))%4)
    out.extend(b'\0'*((-len(out))%4));result=struct.pack('<4sII',b'glTF',2,12+8+len(js)+8+len(out))+struct.pack('<II',len(js),0x4e4f534a)+js+struct.pack('<II',len(out),0x004e4942)+out
    check,data=parse(result)
    after=sha(json.dumps({k:check.get(k) for k in ['nodes','meshes','skins','animations','accessors']},sort_keys=True).encode());assert before==after
    for i,h in payload_before.items():
        v=check['bufferViews'][i];assert sha(data[v['byteOffset']:v['byteOffset']+v['byteLength']])==h
    for im in check.get('images',[]):
        if im.get('name') in replacement:
            v=check['bufferViews'][im['bufferView']];assert data[v['byteOffset']:v['byteOffset']+v['byteLength']]==replacement[im['name']]
    temp=path.with_suffix('.glb.tmp');temp.write_bytes(result);temp.replace(path)
    report['glbs'].append({'file':path.relative_to(ROOT).as_posix(),'images_replaced':len(viewmap),'geometry_skin_animation_bytes_unchanged':True,'sha256':sha(result)})
    return True

for path in sorted((ROOT/'Exports').rglob('*.glb')):patch_glb(path)
print('GLB_TEXTURES_PATCHED',len(report['glbs']),flush=True)
# Repack the new images in existing authoring scenes without regenerating models.
for path in sorted((ROOT/'Source').glob('*.blend')):
    bpy.ops.wm.open_mainfile(filepath=str(path),load_ui=False,use_scripts=False)
    bpy.context.preferences.filepaths.temporary_directory=tempfile.tempdir;bpy.context.preferences.filepaths.save_version=0
    count=0
    for img in bpy.data.images:
        key=img.name if img.name in replacement else Path(img.filepath).stem
        target=ROOT/'Textures'/(key+'.png')
        if not target.exists():continue
        if img.packed_file:img.unpack(method='REMOVE')
        img.filepath=str(target);img.reload();img.pack();count+=1
    for mat in bpy.data.materials:
        if mat.use_nodes:
            for node in mat.node_tree.nodes:
                if node.type=='NORMAL_MAP':node.inputs['Strength'].default_value=0.0
    bpy.ops.file.pack_all();bpy.ops.wm.save_as_mainfile(filepath=str(path))
    report['sources'].append({'file':path.relative_to(ROOT).as_posix(),'packed_textures_replaced':count})
    print('BLEND_TEXTURES_REPACKED',path.name,count,flush=True)
report['status']='authoring_and_exports_complete'
write(ROOT/'Documentation/TextureRevision03.json',report)
print('TEXTURE_REVISION03_BLENDER_COMPLETE',flush=True)