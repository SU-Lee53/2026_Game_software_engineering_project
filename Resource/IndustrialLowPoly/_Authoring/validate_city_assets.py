from pathlib import Path
import struct,json,hashlib,sys
import numpy as np
ROOT=Path(__file__).resolve().parents[1]
D={5120:'i1',5121:'u1',5122:'<i2',5123:'<u2',5125:'<u4',5126:'<f4'}
W={'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4,'MAT4':16}
def read(p):
    raw=p.read_bytes();magic,ver,length=struct.unpack_from('<4sII',raw);assert (magic,ver,length)==(b'glTF',2,len(raw));off=12;doc=None;binary=None
    while off<len(raw):
        size,kind=struct.unpack_from('<II',raw,off);off+=8
        if kind==0x4e4f534a:doc=json.loads(raw[off:off+size])
        if kind==0x004e4942:binary=raw[off:off+size]
        off+=size
    def acc(index):
        a=doc['accessors'][index];v=doc['bufferViews'][a['bufferView']];dtype=np.dtype(D[a['componentType']]);width=W[a['type']];stride=v.get('byteStride',dtype.itemsize*width)
        return np.ndarray((a['count'],width),dtype=dtype,buffer=binary,offset=v.get('byteOffset',0)+a.get('byteOffset',0),strides=(stride,dtype.itemsize)).copy()
    return doc,binary,acc

def main():
    catalog=json.loads((ROOT/'Documentation/CityAssetCatalog.json').read_text(encoding='utf-8-sig'));report={'status':'pending','scope':'numeric asset validation only; no game build, launch or screen analysis','errors':[],'files':[]}
    expected={r['file'] for asset in catalog['assets'] for r in asset['lods']};actual={p.relative_to(ROOT).as_posix() for p in (ROOT/'Exports/City').glob('*.glb')}
    assert expected==actual and len(actual)==catalog['glb_count']
    for asset in catalog['assets']:
        for level in asset['lods']:
            path=ROOT/level['file'];item={'id':asset['id'],'lod':level['level'],'file':level['file']}
            try:
                doc,binary,acc=read(path);assert not doc.get('skins') and not doc.get('animations'),'static props must not contain armatures or animation'
                assert doc['asset']['extras']['coordinate_system']=='Z_UP';assert doc['extras']['basis']=='Z_UP_NEGATIVE_Y_FRONT'
                for node in doc['nodes']:
                    assert np.allclose(node.get('translation',[0,0,0]),[0,0,0]);assert np.allclose(node.get('scale',[1,1,1]),[1,1,1]);assert np.allclose(node.get('rotation',[0,0,0,1]),[0,0,0,1]);assert 'matrix' not in node or np.allclose(node['matrix'],np.eye(4).ravel())
                positions=[];tris=0
                for mesh in doc['meshes']:
                    for p in mesh['primitives']:
                        assert p.get('mode',4)==4;pos=acc(p['attributes']['POSITION']);assert np.isfinite(pos).all();positions.append(pos)
                        idx=acc(p['indices']).ravel().astype(int);assert len(idx)%3==0 and idx.min()>=0 and idx.max()<len(pos)
                        triangles=pos[idx.reshape(-1,3)];area=np.linalg.norm(np.cross(triangles[:,1]-triangles[:,0],triangles[:,2]-triangles[:,0]),axis=1);assert float(area.min())>1e-10,'degenerate triangles'
                        normals=acc(p['attributes']['NORMAL']);assert np.isfinite(normals).all();assert np.allclose(np.linalg.norm(normals,axis=1),1,atol=1e-5)
                        assert 'TEXCOORD_0' in p['attributes'];assert np.isfinite(acc(p['attributes']['TEXCOORD_0'])).all();tris+=len(idx)//3
                pos=np.concatenate(positions);low,high=pos.min(axis=0),pos.max(axis=0);envelope=np.array([2*max(abs(low[0]),abs(high[0])),2*max(abs(low[1]),abs(high[1])),high[2]])
                assert abs(float(low[2]))<1e-5;assert np.all(envelope<=np.array(asset['max_dimensions'])+.0001);assert np.allclose(low,level['bounds']['min'],atol=.0001) and np.allclose(high,level['bounds']['max'],atol=.0001)
                assert tris==level['triangles'] and tris<=level['triangle_budget'];assert not any('uri' in b for b in doc.get('buffers',[]))
                for image in doc.get('images',[]):
                    assert image['mimeType']=='image/png' and 'uri' not in image;view=doc['bufferViews'][image['bufferView']];chunk=binary[view.get('byteOffset',0):view.get('byteOffset',0)+view['byteLength']];assert chunk[:8]==b'\x89PNG\r\n\x1a\n';assert struct.unpack_from('>II',chunk,16)==(256,256)
                item.update(result='pass',triangles=tris,envelope=envelope.tolist(),bytes=path.stat().st_size,sha256=hashlib.sha256(path.read_bytes()).hexdigest())
            except Exception as ex:item['result']='fail';report['errors'].append({'file':level['file'],'reason':str(ex)})
            report['files'].append(item)
        assert asset['lods'][1]['triangles']<=asset['lods'][0]['triangles']
        for door in asset['doors']:
            p=np.array(door['approach']);assert door['clear_width']>=1 and door['clear_height']>=2
            for box in asset['collision_boxes']:
                c=np.array(box['center']);s=np.array(box['size']);assert not np.all(np.abs(p-c)<s/2-1e-4),'door approach inside own collision: '+asset['id']
        if asset['id']=='C_Harbor_QuayCrane':
            corridor=asset['walkable_spaces'][0];lo=np.array(corridor['bounds'][:3]);hi=np.array(corridor['bounds'][3:]);assert corridor['minimum_height']>=2.2
            for box in asset['collision_boxes']:
                c=np.array(box['center']);s=np.array(box['size']);assert not np.all((c+s/2>lo+1e-4)&(c-s/2<hi-1e-4)),'crane pass-through intersects collision'
    report['asset_count']=len(catalog['assets']);report['glb_count']=len(actual);report['status']='pass' if not report['errors'] else 'fail';report['max_lod0_triangles']=max(r.get('triangles',0) for r in report['files'] if r['lod']==0);report['max_lod1_triangles']=max(r.get('triangles',0) for r in report['files'] if r['lod']==1)
    (ROOT/'Documentation/CityAssetValidation.json').write_text(json.dumps(report,ensure_ascii=False,indent=2)+'\n',encoding='utf-8-sig',newline='\r\n')
    print('CITY_VALIDATION',report['status'],report['asset_count'],'models',report['glb_count'],'GLBs',len(report['errors']),'errors')
    for e in report['errors']:print(e)
    assert report['status']=='pass'
if __name__=='__main__':main()