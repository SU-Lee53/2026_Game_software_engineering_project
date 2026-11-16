import bpy, struct, json, math, sys
from pathlib import Path
import numpy as np
ROOT=Path(__file__).resolve().parents[1]
report={'status':'pending','scope':'file and numeric structural validation only; no screen or visual evaluation','errors':[],'warnings':[],'files':[],'sources':[],'imports':[]}
DT={5120:'i1',5121:'u1',5122:'<i2',5123:'<u2',5125:'<u4',5126:'<f4'}
SIZE={'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4,'MAT4':16,'MAT3':9,'MAT2':4}

def glb(path):
    raw=path.read_bytes(); magic,ver,length=struct.unpack_from('<4sII',raw)
    assert magic==b'glTF' and ver==2 and length==len(raw),'invalid GLB header'
    off=12; doc=None; binary=b''
    while off<len(raw):
        size,kind=struct.unpack_from('<II',raw,off); off+=8
        if kind==0x4e4f534a: doc=json.loads(raw[off:off+size])
        if kind==0x004e4942: binary=raw[off:off+size]
        off+=size
    assert doc is not None,'missing JSON chunk'
    def acc(index):
        a=doc['accessors'][index]; v=doc['bufferViews'][a['bufferView']]
        dtype=np.dtype(DT[a['componentType']]); count=a['count']; width=SIZE[a['type']]
        stride=v.get('byteStride',dtype.itemsize*width)
        start=v.get('byteOffset',0)+a.get('byteOffset',0)
        out=np.ndarray((count,width),dtype=dtype,buffer=binary,offset=start,strides=(stride,dtype.itemsize)).copy()
        if a.get('normalized') and a['componentType']!=5126:
            maximum=np.iinfo(dtype).max; out=out.astype(float)/maximum
        return out
    return doc,acc

def error(file,msg): report['errors'].append({'file':file,'message':msg})

def validate():
    catalogs=[]
    for p in sorted((ROOT/'Documentation').glob('Catalog_*.json')): catalogs+=json.loads(p.read_text(encoding='utf-8-sig'))
    records={r['file']:r for r in catalogs}
    human=json.loads((ROOT/'Documentation/HumanAssembly.json').read_text(encoding='utf-8-sig'))
    dog=json.loads((ROOT/'Documentation/DogAssembly.json').read_text(encoding='utf-8-sig'))
    skeletons={}
    for path in sorted((ROOT/'Exports').rglob('*.glb')):
        rel=path.relative_to(ROOT).as_posix(); item={'file':rel,'bytes':path.stat().st_size}
        try:
            doc,acc=glb(path); item['nodes']=len(doc.get('nodes',[])); item['skins']=len(doc.get('skins',[]))
            assert all('uri' not in b for b in doc.get('buffers',[])),'external buffer reference'
            assert all('uri' not in im for im in doc.get('images',[])),'external image reference'
            triangles=0; skinned=0; degenerate=0
            skinnodes={n['mesh']:doc['skins'][n['skin']] for n in doc.get('nodes',[]) if 'mesh' in n and 'skin' in n}
            for mi,me in enumerate(doc.get('meshes',[])):
                for p in me['primitives']:
                    attrs=p['attributes']; pos=acc(attrs['POSITION'])
                    assert np.isfinite(pos).all(),'non-finite positions'
                    assert p.get('mode',4)==4,'non-triangle primitive'
                    idx=acc(p['indices']).ravel().astype(int) if 'indices' in p else np.arange(len(pos))
                    assert len(idx)%3==0 and idx.min()>=0 and idx.max()<len(pos),'invalid triangle indices'
                    tris=pos[idx.reshape(-1,3)]; area=np.linalg.norm(np.cross(tris[:,1]-tris[:,0],tris[:,2]-tris[:,0]),axis=1)
                    degenerate+=int((area<1e-10).sum()); triangles+=len(idx)//3
                    if 'NORMAL' in attrs:
                        norms=acc(attrs['NORMAL']); assert np.isfinite(norms).all(),'non-finite normals'
                    if mi in skinnodes:
                        assert 'JOINTS_0' in attrs and 'WEIGHTS_0' in attrs,'missing skeletal attributes'
                        js=acc(attrs['JOINTS_0']); ws=acc(attrs['WEIGHTS_0'])
                        assert np.isfinite(ws).all() and np.max(np.abs(ws.sum(axis=1)-1))<.001,'unnormalised skin weights'
                        assert js.max()<len(skinnodes[mi]['joints']),'joint index outside skeleton'
                        skinned+=1
            assert degenerate==0,'zero-area exported triangles: '+str(degenerate)
            item['triangles']=triangles; item['skinned_primitives']=skinned
            record=records.get(rel,{})
            assert bool(item['skins'])==record.get('skeletal',False),'catalog skin flag mismatch'
            if record.get('skeletal'): assert skinned>0,'skeleton without skinned geometry'
            ident=record.get('skeleton_id')
            if ident in ('AD_HUMAN_V1','AD_DOG_V1'):
                skin=doc['skins'][0]
                names=[doc['nodes'][i]['name'] for i in skin['joints']]
                binds=acc(skin['inverseBindMatrices'])
                signature={n:b for n,b in zip(names,binds)}
                if ident not in skeletons: skeletons[ident]=signature
                else:
                    ref=skeletons[ident]
                    assert set(ref)==set(signature),'incompatible modular bone names'
                    assert all(np.allclose(ref[n],signature[n],atol=1e-5) for n in ref),'incompatible modular bind pose'
            anims=doc.get('animations',[]); item['animations']=[]
            expected=[]
            if '/Presets/' in rel: expected=record.get('actions',human['actions'] if ('/Humans/' in rel or '/NPCs/' in rel) else dog['actions'])
            elif record.get('mechanism'): expected=[record['mechanism']]
            elif record.get('action'): expected=[record['action']]
            assert set(a['name'] for a in anims)==set(expected),'animation set mismatch: '+str([a['name'] for a in anims])
            for a in anims:
                end=max(float(acc(s['input'])[-1,0]) for s in a['samplers'])
                item['animations'].append({'name':a['name'],'seconds':round(end,6),'channels':len(a['channels'])})
                isloop=a['name'].endswith(('_Idle','_Walk','_Run','_Wind','_Ripple')) or a['name'] in ['H_WorkIdle','H_Talk','H_PhoneCall','H_GuardIdle','H_Shelter','H_CarryWalk']
                for channel in a['channels']:
                    sm=a['samplers'][channel['sampler']]; values=acc(sm['output'])
                    assert np.isfinite(values).all(),'non-finite animation data'
                    assert abs(float(acc(sm['input'])[0,0]))<1e-6,'animation does not start at time zero'
                    if isloop:
                        delta=np.max(np.abs(values[0]-values[-1]))
                        if channel['target']['path']=='rotation': delta=min(delta,np.max(np.abs(values[0]+values[-1])))
                        assert delta<.0001,'non-matching loop endpoints: '+a['name']
            if '/Presets/' in rel:
                prefix='H_' if ('/Humans/' in rel or '/NPCs/' in rel) else 'D_'
                byname={a['name']:a for a in anims}
                def endpoint(name,last):
                    a=byname[prefix+name]; out={}
                    for ch in a['channels']:
                        values=acc(a['samplers'][ch['sampler']]['output'])
                        out[(ch['target']['node'],ch['target']['path'])]=values[-1 if last else 0]
                    return out
                for first,last in [('JumpStart','JumpAir'),('JumpAir','JumpLand')]:
                    ea,eb=endpoint(first,True),endpoint(last,False)
                    assert set(ea)==set(eb),'split clip channels mismatch'
                    for key in ea:
                        d=np.max(np.abs(ea[key]-eb[key]))
                        if key[1]=='rotation': d=min(d,np.max(np.abs(ea[key]+eb[key])))
                        assert d<.0001,'split jump pose mismatch: '+first+' to '+last
            item['result']='pass'
        except Exception as ex:
            item['result']='fail'; error(rel,str(ex))
        report['files'].append(item)
    for path in sorted((ROOT/'Source').rglob('*.blend')):
        rel=path.relative_to(ROOT).as_posix()
        try:
            bpy.ops.wm.open_mainfile(filepath=str(path),load_ui=False,use_scripts=False)
            entry={'file':rel,'objects':len(bpy.context.scene.objects),'meshes':0,'armatures':0,'actions':len(bpy.data.actions),'packed_images':0}
            for img in bpy.data.images:
                if img.source=='FILE' or img.source=='GENERATED':
                    assert img.packed_file is not None,'unpacked texture '+img.name
                    entry['packed_images']+=1
            for o in bpy.context.scene.objects:
                if o.type=='ARMATURE':
                    entry['armatures']+=1
                    assert o.get('skeleton_id'),'unnamed skeleton contract'
                if o.type!='MESH': continue
                entry['meshes']+=1
                assert o.data.uv_layers.active is not None,'missing UV '+o.name
                for v in o.data.vertices: assert all(math.isfinite(c) for c in v.co),'non-finite vertex '+o.name
                modifiers=[m for m in o.modifiers if m.type=='ARMATURE']
                for mod in modifiers:
                    assert mod.object is not None,'broken armature modifier '+o.name
                    for v in o.data.vertices:
                        total=sum(g.weight for g in v.groups if o.vertex_groups[g.group].name in mod.object.data.bones)
                        assert abs(total-1)<1e-5,'unweighted vertex '+o.name
            if path.stem=='Humans_Modular':
                head=bpy.data.objects['H_Head_Standard']; z=[v.co.z for v in head.data.vertices]
                assert abs(max(z)-1.75)<1e-5 and abs(min(z)-1.5)<1e-5,'human seven-head dimensions'
                entry['human_height_m']=1.75; entry['head_height_m']=max(z)-min(z); entry['head_units']=7
            entry['result']='pass'; report['sources'].append(entry)
        except Exception as ex: error(rel,str(ex)); report['sources'].append({'file':rel,'result':'fail','message':str(ex)})
    # Re-import representative full rigs and each animation mechanism family with Blender's importer.
    sample=['Humans/Presets/H_Civilian','Humans/Presets/H_Security','Dogs/Presets/D_Rottweiler','Dogs/Presets/D_Shepherd','Architecture/A_Door_Steel','Props/P_Cabinet','Nature/N_AshTree','Nature/N_Water_2x2','NPCs/Presets/NPC_Sinhang_Courier','NPCs/Presets/NPC_Rangers_Field','Villages/Props/V_Checkpoint_Barrier','Villages/Props/V_PhoneRelay']
    for name in sample:
        try:
            bpy.ops.wm.read_factory_settings(use_empty=True)
            bpy.ops.import_scene.gltf(filepath=str(ROOT/'Exports'/(name+'.glb')))
            arms=[o for o in bpy.context.scene.objects if o.type=='ARMATURE']
            assert len(arms)==1,'expected exactly one imported armature'
            assert len(bpy.data.actions)>0,'no imported clips'
            report['imports'].append({'file':name+'.glb','bones':len(arms[0].data.bones),'actions':len(bpy.data.actions),'result':'pass'})
        except Exception as ex: error(name,str(ex))
    report['asset_count']=len(report['files']); report['total_exported_triangles']=sum(r.get('triangles',0) for r in report['files'])
    report['unique_animation_names']=sorted({a['name'] for f in report['files'] for a in f.get('animations',[])})
    report['status']='pass' if not report['errors'] else 'fail'
    (ROOT/'Documentation/ValidationReport.json').write_text(json.dumps(report,ensure_ascii=False,indent=2)+'\n',encoding='utf-8-sig',newline='\r\n')
    (ROOT/'Documentation/AssetCatalog.json').write_text(json.dumps(catalogs,ensure_ascii=False,indent=2)+'\n',encoding='utf-8-sig',newline='\r\n')
    print('VALIDATION_RESULT',report['status'],'assets',report['asset_count'],'errors',len(report['errors']),flush=True)
    for e in report['errors']: print('VALIDATION_ERROR',e,flush=True)
    if report['errors']: raise RuntimeError('Resource structural validation failed')
validate()