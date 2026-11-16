import bpy,sys,json,math,hashlib
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
import common as C
import city_geometry as G
import city_street_models as S
import produce_city as B
ROOT=C.ROOT;ENTRIES=[]
def spec(ident,fn,family='StreetModules',limit=(3,3,.2)):
    ENTRIES.append({'id':ident,'fn':fn,'priority':'P1','family':family,'max_dimensions':list(limit),'landmark':False,'recommended_position':None,'recommended_yaw':0,'replaces':None})
for ident,kind in [('C_Curb_Straight_2m','Straight'),('C_Curb_Curve_R4_22p5','CurveR4'),('C_Curb_Curve_R8_15','CurveR8'),('C_Curb_Corner_45','Corner45'),('C_Curb_Corner_90','Corner90'),('C_Curb_Diagonal_2m','Diagonal'),('C_Curb_TJunction_Left','TLeft'),('C_Curb_TJunction_Right','TRight'),('C_Curb_Driveway_2m','Driveway'),('C_Curb_Transition_Left','RampLeft'),('C_Curb_Transition_Right','RampRight'),('C_Curb_EndCap','EndCap')]:spec(ident,lambda m,k=kind:S.curb(m,k))
for ident,fn,limit in [
('C_ServiceWorkbench_A',lambda m:S.bench(m,False),(3,2,2)),('C_ServiceWorkbench_B',lambda m:S.bench(m,True),(3,2,2)),
('C_ToolChest',S.chest,(1.2,1.0,1.3)),('C_Toolbox_Closed',lambda m:S.toolbox(m,False),(1,.7,.65)),('C_Toolbox_Open',lambda m:S.toolbox(m,True),(1,.7,.65)),('C_RepairTools_Set',S.tools,(1,.7,.2)),
('C_Service_MeterBox',lambda m:S.meter(m,False),(1.2,.8,1.6)),('C_Service_DistributionPanel',lambda m:S.meter(m,True),(1.2,.8,1.6)),
('C_HandCart_A',lambda m:S.cart(m,False),(1.2,2,1.5)),('C_HandCart_B',lambda m:S.cart(m,True),(1.2,2,1.5)),('C_Cargo_HandPalletJack',S.palletjack,(1.2,2.4,1.5)),('C_Unloading_PalletStack',S.pallet,(1.2,1.2,.5)),('C_Unloading_SackPile',S.sacks,(1.3,1.2,1.0)),
('C_PedestrianGuide_A',lambda m:S.wayfinding(m,False),(2,1,2.2)),('C_PedestrianGuide_B',lambda m:S.wayfinding(m,True),(2,1,2.2)),('C_BikeRack_A',lambda m:S.bike_rack(m,False),(3,1.2,1)),('C_BikeRack_B',lambda m:S.bike_rack(m,True),(3,1.2,1))]:spec(ident,fn,'DutyProps' if not ident.startswith(('C_Pedestrian','C_Bike')) else 'StreetProps',(limit))

def load_atlas():
    image=bpy.data.images.load(str(ROOT/'Textures/City/City_SharedAtlas.png'),check_existing=True);image.name='City_SharedAtlas';image.pack()
    m=bpy.data.materials.new('MAT_city_atlas');m.use_nodes=True;m.diffuse_color=(.36,.43,.45,1);bs=m.node_tree.nodes.get('Principled BSDF');bs.inputs['Roughness'].default_value=.94;tex=m.node_tree.nodes.new('ShaderNodeTexImage');tex.image=image;m.node_tree.links.new(tex.outputs['Color'],bs.inputs['Base Color']);C.M['city_atlas']=m

def main():
    own={a['id']+suffix for a in ENTRIES for suffix in ['','_LOD1']}
    protected={p:hashlib.sha256(p.read_bytes()).hexdigest() for p in (ROOT/'Exports/City').glob('*.glb') if p.stem not in own}
    C.reset();G.init_materials();load_atlas();records=[]
    for index,entry in enumerate(ENTRIES):
        rec={k:v for k,v in entry.items() if k!='fn'};rec.update(origin=[0,0,0],units='1 world unit',front=[0,-1,0],up=[0,0,1],source='Source/City/City_StreetAndDutyLibrary.blend',lods=[],order_group='streets_and_duties_addition')
        for lod in [0,1]:
            m=S.StreetMaker(entry['id'],lod);entry['fn'](m);bb=B.bbox(m)
            assert abs(bb['min'][2])<1e-5,entry['id']+' floor '+str(bb)
            assert all(x<=lim+.0001 for x,lim in zip(bb['centred_envelope'],entry['max_dimensions'])),entry['id']+' oversize '+str(bb['centred_envelope'])
            root,obs=m.finish();tris=sum(len(f)-2 for g in m.geo.values() for f in g['f']);assert tris<=1000,entry['id']+' too many triangles '+str(tris)
            path=B.export(entry,lod,root,obs,tris);rec['lods'].append({'level':lod,'file':path,'triangles':tris,'triangle_budget':1000,'bounds':bb,'screen_coverage_hint':'Use LOD1 for small distant props; runtime switching is not installed.'})
            if lod==0:
                rec.update(doors=m.doors,collision_boxes=m.colliders,walkable_spaces=m.walkable,moving_parts=m.moving,materials=sorted({mat for g in m.geo.values() for mat in g['m']}),notes=m.meta,exterior_details=[{'component':n,'local_bounds':{'min':[min(v[i] for v in g['v']) for i in range(3)],'max':[max(v[i] for v in g['v']) for i in range(3)]}} for n,g in m.geo.items()])
                for part in rec['moving_parts']:
                    key=part['node'];part.update(component=key,node=entry['id']+'__LOD0__'+key,lod1_node=entry['id']+'__LOD1__'+key)
                rec['runtime_single_box']={'center':[(bb['min'][i]+bb['max'][i])/2 for i in range(3)],'size':bb['size'],'warning':'Do not turn curb modules into full-height NPC blockers. Curved/T-return empty areas require detailed shape handling.' if entry['family']=='StreetModules' else 'A conservative prop envelope; preserve the 3-unit sidewalk and NPC interaction space.'}
            root.location=((index%7-3)*4.5,-(index//7)*4.5,0);col=bpy.data.collections.new(entry['id']+'__LOD'+str(lod));bpy.context.scene.collection.children.link(col)
            for o in [root]+obs:
                for old in list(o.users_collection):old.objects.unlink(o)
                col.objects.link(o)
                if lod:o.hide_set(True);o.hide_render=True
        records.append(rec);print('STREET_DUTY_ASSET',entry['id'],[x['triangles'] for x in rec['lods']],flush=True)
    for path,h in protected.items():assert hashlib.sha256(path.read_bytes()).hexdigest()==h,'Previously delivered model changed: '+str(path)
    scene=bpy.context.scene;scene.unit_settings.system='NONE';scene['coordinate_contract']='Z-up, -Y front; baked transforms; local base Z=0; one world unit.'
    for area in bpy.context.screen.areas:
        if area.type=='VIEW_3D':area.spaces.active.clip_end=500;area.spaces.active.region_3d.view_distance=25;area.spaces.active.region_3d.view_location=(0,-9,.7);area.spaces.active.shading.type='MATERIAL'
    bpy.ops.object.select_all(action='DESELECT');bpy.ops.file.pack_all();bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'Source/City/City_StreetAndDutyLibrary.blend'))
    path=ROOT/'Documentation/CityAssetCatalog.json';catalog=json.loads(path.read_text(encoding='utf-8-sig'));ids={a['id'] for a in records};catalog['assets']=[a for a in catalog['assets'] if a['id'] not in ids]+records;catalog.update(version=2,asset_count=len(catalog['assets']),glb_count=sum(len(a['lods']) for a in catalog['assets']),request_documents=['Resource/CITY_ASSET_REQUESTS.md','Resource/CITY_STREETS_AND_DUTIES.md'],source_libraries=['Source/City/City_AssetLibrary.blend','Source/City/City_StreetAndDutyLibrary.blend'])
    # The changed order moves the two independent stacks beside the factory.
    for a in catalog['assets']:
        if a['id']=='C_Ironworks_Stack':
            a['recommended_position']=[222,632,0];a['notes']['placements_xy']=[[222,632],[222,646]];a['placement']={'applied':False,'mode':'two independent instances','positions':[[222,632,0],[222,646,0]],'quantity':2,'note':'Updated order coordinates; do not merge stack collision with the factory.'}
    catalog['additional_order']={'models':len(records),'glbs':len(B.FLAT),'previous_models_preserved':len(protected)//2,'previous_glb_hashes_unchanged':True,'reused_without_duplicate_models':['C_BusStop_A','C_BusStop_B','C_BusStop_C','C_StreetSign_A','C_StreetSign_B','C_StreetSign_C'],'static_models':True}
    C.write_json('Documentation/CityAssetCatalog.json',catalog);C.write_json('Documentation/Catalog_city_streets.json',B.FLAT)
    C.write_json('Documentation/CityStreetDelivery.json',{'models':len(records),'glbs':len(B.FLAT),'existing_city_glbs_preserved':len(protected),'previous_hashes':{p.relative_to(ROOT).as_posix():h for p,h in protected.items()},'static':True,'source':'Source/City/City_StreetAndDutyLibrary.blend','runtime_pack_modified':False,'city_layout_modified':False})
    print('STREET_DUTY_DELIVERY_COMPLETE',len(records),len(B.FLAT),flush=True)
if __name__=='__main__':main()