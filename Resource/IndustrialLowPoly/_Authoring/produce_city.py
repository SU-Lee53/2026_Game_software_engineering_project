import bpy,sys,os,tempfile,math,json,struct,hashlib
from pathlib import Path
from mathutils import Vector
sys.path.insert(0,str(Path(__file__).resolve().parent))
import common as C
import city_geometry as G
import city_models as M
ROOT=C.ROOT;OUT=ROOT/'Exports/City';SOURCE=ROOT/'Source/City';OUT.mkdir(parents=True,exist_ok=True);SOURCE.mkdir(parents=True,exist_ok=True)
tempfile.tempdir=str(ROOT/'_Temp');os.environ['TMP']=tempfile.tempdir;os.environ['TEMP']=tempfile.tempdir
bpy.context.preferences.filepaths.temporary_directory=tempfile.tempdir;bpy.context.preferences.filepaths.save_version=0
if 'NONE' in bpy.context.preferences.filepaths.bl_rna.properties['file_preview_type'].enum_items.keys():bpy.context.preferences.filepaths.file_preview_type='NONE'
ENTRIES=[];FLAT=[];ROOTS=[]

def spec(ident,fn,priority='P1',family='Street',limit=(22,22,18),position=None,yaw=0,replaces=None,landmark=False):
    ENTRIES.append({'id':ident,'fn':fn,'priority':priority,'family':family,'max_dimensions':list(limit),'recommended_position':position,'recommended_yaw':yaw,'replaces':replaces,'landmark':landmark})

spec('C_CentralExchange',M.exchange,'P0','Landmarks',(22,22,28),[682,418,0],180,'V_Market_MarketHall',True)
spec('C_Exchange_ClockTower',M.clocktower,'P0','Modules',(5,5,20),None,0,None,True)
for label in ['Corner_A','Corner_B','Shop_A','Shop_B']:spec('C_MixedUse_'+label,lambda m,v=label:M.mixed(m,v),'P0','Buildings',(22,22,18))
for i,suffix in enumerate(['A','B']):spec('C_Market_Office_'+suffix,lambda m,b=bool(i):M.office(m,b),'P0','Buildings',(22,22,26))
spec('C_Ironworks_Foundry',M.foundry,'P0','Landmarks',(28,22,16),[242,638,0],0,'V_Ironworks_Foundry',True)
spec('C_Ironworks_Stack',M.stack,'P0','Modules',(2,2,34),[222,632,0],0,None,True)
spec('C_Harbor_QuayCrane',M.crane,'P0','Landmarks',(22,24,36),[1298,242,0],0,None,True)
spec('C_Highland_CivicSchool',M.school,'P1','Landmarks',(28,22,22),[1078,726,0],0,'V_Highland_School',True)
spec('C_Sinhang_GardenPavilion',M.pavilion,'P1','Landmarks',(8,8,7),[32,238,0],0,None,True)
for converted,prefix in [(False,'C_WorkshopResidence'),(True,'C_ConvertedWarehouse')]:
    for i,suffix in enumerate(['A','B']):spec(prefix+'_'+suffix,lambda m,c=converted,b=bool(i):M.transition(m,c,b),'P1','Buildings',(22,22,13))
for fun,prefix,lim in [(M.busstop,'C_BusStop',(6,3,4)),(M.streetsign,'C_StreetSign',(4,1,4)),(M.signal,'C_CrossingSignal',(4,1,5))]:
    for i,suffix in enumerate(['A','B','C']):spec(prefix+'_'+suffix,lambda m,f=fun,v=i:f(m,v),'P1','StreetProps',lim)
for kind,postfix,lim in [('QuayEdge','4m',(4.1,4.1,2)),('Railing','4m',(4.1,4.1,1.2)),('Promenade','4x4',(4.1,4.1,.2))]:
    for corner in [False,True]:spec('C_'+kind+'_'+postfix+('_Corner' if corner else ''),lambda m,k=kind,c=corner:M.waterfront(m,k,c),'P1','Waterfront',lim)
for i,suffix in enumerate(['A','B','C']):spec('C_RowHouse_'+suffix,lambda m,v=i:M.rowhouse(m,v),'P2','Buildings',(22,22,13))
for i,suffix in enumerate(['A','B']):spec('C_MarketStall_'+suffix,lambda m,b=bool(i):M.stall(m,b),'P2','StreetProps',(4.1,3,3.1))
for i,suffix in enumerate(['A','B','C']):spec('C_ServiceYard_Dressing_'+suffix,lambda m,v=i:M.yard(m,v),'P2','StreetProps',(6,4,3))

def export(entry,lod,root,obs,triangles):
    ident=entry['id'];filename=ident+('_LOD1' if lod else '')+'.glb';path=OUT/filename
    if path.exists() and '--resume' not in sys.argv:raise RuntimeError('Refusing to overwrite an existing delivery: '+str(path))
    bpy.ops.object.select_all(action='DESELECT')
    for o in [root]+obs:o.hide_set(False);o.hide_render=False;o.select_set(True)
    bpy.context.view_layer.objects.active=root
    bpy.ops.export_scene.gltf(filepath=str(path),export_format='GLB',use_selection=True,export_yup=False,export_animations=False,export_skins=False,export_extras=True,export_texcoords=True,export_normals=True,export_materials='EXPORT',export_cameras=False,export_lights=False)
    # Explicit basis metadata: unlike the older Y-up exports, these follow the
    # new request's raw Z-up / -Y-forward contract, with baked mesh transforms.
    raw=path.read_bytes();jlen,jtype=struct.unpack_from('<II',raw,12);doc=json.loads(raw[20:20+jlen]);tail=raw[20+jlen:]
    doc['asset']['extras']={'coordinate_system':'Z_UP','front':'-Y','units':'world units','unit_scale':1,'lod':lod,'city_request':'Resource/CITY_ASSET_REQUESTS.md'}
    doc['extras']={'asset_id':ident,'lod':lod,'basis':'Z_UP_NEGATIVE_Y_FRONT'}
    js=json.dumps(doc,ensure_ascii=False,separators=(',',':')).encode('utf-8');js+=b' '*((-len(js))%4)
    path.write_bytes(struct.pack('<4sII',b'glTF',2,20+len(js)+len(tail))+struct.pack('<II',len(js),jtype)+js+tail)
    FLAT.append({'id':ident+('_LOD1' if lod else ''),'base_id':ident,'file':path.relative_to(ROOT).as_posix(),'meshes':len(obs),'triangles':triangles,'skeletal':False,'lod':lod,'axis_up':'Z','front':'-Y','priority':entry['priority']})
    return path.relative_to(ROOT).as_posix()

def bbox(m):
    vs=[v for g in m.geo.values() for v in g['v']];low=[min(v[i] for v in vs) for i in range(3)];high=[max(v[i] for v in vs) for i in range(3)]
    return {'min':low,'max':high,'size':[high[i]-low[i] for i in range(3)],'centred_envelope':[2*max(abs(low[0]),abs(high[0])),2*max(abs(low[1]),abs(high[1])),high[2]]}

def main():
    assert '--resume' in sys.argv or not list(OUT.glob('*.glb')),'City delivery already exists; preserve it and use a new revision directory.'
    C.reset();G.init_materials();G.atlas();records=[]
    for index,entry in enumerate(ENTRIES):
        rec={k:v for k,v in entry.items() if k!='fn'};rec['lods']=[];rec['origin']=[0,0,0];rec['units']='1 world unit';rec['front']=[0,-1,0];rec['up']=[0,0,1];rec['source']='Source/City/City_AssetLibrary.blend'
        for lod in [0,1]:
            m=G.Maker(entry['id'],lod);entry['fn'](m);bb=bbox(m)
            assert abs(bb['min'][2])<1e-5,'Model floor must be Z=0: '+entry['id']+str(bb)
            assert all(x<=lim+.0001 for x,lim in zip(bb['centred_envelope'],entry['max_dimensions'])),'Oversize '+entry['id']+str(bb['centred_envelope'])
            root,obs=m.finish();triangles=sum(len(f)-2 for g in m.geo.values() for f in g['f'])
            limit=(8000 if entry['landmark'] else 3000 if entry['family']=='Buildings' else 1000) if lod==0 else (2000 if entry['landmark'] else 1000)
            assert triangles<=limit,entry['id']+' exceeded triangle budget: '+str(triangles)+' > '+str(limit)
            path=export(entry,lod,root,obs,triangles)
            rec['lods'].append({'level':lod,'file':path,'triangles':triangles,'triangle_budget':limit,'bounds':bb,'screen_coverage_hint':'>4% of screen height' if lod==0 else '<4%; tune after runtime integration'})
            if lod==0:
                rec.update({'doors':m.doors,'collision_boxes':m.colliders,'walkable_spaces':m.walkable,'exterior_details':[{'component':name,'local_bounds':{'min':[min(v[i] for v in g['v']) for i in range(3)],'max':[max(v[i] for v in g['v']) for i in range(3)]},'materials':g['m']} for name,g in m.geo.items() if name!='Structure'],'moving_parts':m.moving,'materials':sorted({mat for g in m.geo.values() for mat in g['m']}),'notes':m.meta})
                rec['runtime_single_box']={'center':[(bb['min'][i]+bb['max'][i])/2 for i in range(3)],'size':bb['size'],'warning':'Conservative full extent; disables all internal walkable spaces.' if m.walkable else 'No interior navigation in this delivery.'}
            root.location=((index%8-3.5)*38,-(index//8)*42,0)
            col=bpy.data.collections.new(entry['id']+'__LOD'+str(lod));bpy.context.scene.collection.children.link(col)
            for o in [root]+obs:
                for old in list(o.users_collection):old.objects.unlink(o)
                col.objects.link(o)
                if lod:o.hide_set(True);o.hide_render=True
            ROOTS.append((root,obs,lod,entry['id']))
        records.append(rec);print('CITY_ASSET_COMPLETE',entry['id'],[x['triangles'] for x in rec['lods']],flush=True)
    scene=bpy.context.scene;scene.unit_settings.system='NONE';scene.render.fps=30;scene['coordinate_contract']='All native and raw GLB meshes: Z up, -Y front, ground Z=0, unit scale 1.'
    for area in bpy.context.screen.areas:
        if area.type=='VIEW_3D':
            area.spaces.active.clip_end=1000;area.spaces.active.region_3d.view_distance=180;area.spaces.active.region_3d.view_location=(0,-84,8);area.spaces.active.shading.type='MATERIAL'
    bpy.ops.object.select_all(action='DESELECT');bpy.ops.file.pack_all();bpy.ops.wm.save_as_mainfile(filepath=str(SOURCE/'City_AssetLibrary.blend'))
    C.write_json('Documentation/CityAssetCatalog.json',{'version':1,'request':'Resource/CITY_ASSET_REQUESTS.md','status':'authored; pending runtime binding and city placement integration','asset_count':len(records),'glb_count':len(FLAT),'coordinate_contract':{'up':'Z','front':'-Y','ground':0,'origin':'horizontal placement centre; local base Z=0','units':'1 world unit','export_yup':False,'existing_glb_difference':'Older pack exports use Y-up. These new files intentionally follow the order Z-up. Do not apply the old AXIS conversion a second time.'},'atlas':{'file':'Textures/City/City_SharedAtlas.png','size':[256,256],'tiles':G.ATLAS_TILES,'materials':'City shared windows/signs + existing muted base materials; no directional sine texture fields.'},'source':'Source/City/City_AssetLibrary.blend','assets':records,'integration':{'automatic_runtime_display':False,'next_steps':['Add City paths and Z-up basis handling to tools/prepare_resources.py in the integration task.','Bind new IDs and choose uniform scale=1 for their authored world dimensions.','Regenerate prepare_resources.py then prepare_city.py; do not hand-edit CityLayout.h or the runtime pack.','Check actual rotated envelopes, doors, 3-unit sidewalks and quest approaches before placement.'],'runtime_modified_by_this_delivery':False},'license_and_source':{'geometry':'Original procedural geometry authored in Blender for this project.','textures':'Existing project palette and materials plus a new Blender-rendered shared atlas; no external mesh or texture downloads.','lettering':'Blender built-in Bfont rendered to the atlas; no font binary redistributed.','public_license':'No new public distribution licence assigned; use the project owner policy.','authoring':['Resource/IndustrialLowPoly/_Authoring/city_geometry.py','Resource/IndustrialLowPoly/_Authoring/city_models.py','Resource/IndustrialLowPoly/_Authoring/produce_city.py']}})
    C.write_json('Documentation/Catalog_city.json',FLAT)
    print('CITY_DELIVERY_COMPLETE',len(records),len(FLAT),flush=True)
if __name__=='__main__':main()