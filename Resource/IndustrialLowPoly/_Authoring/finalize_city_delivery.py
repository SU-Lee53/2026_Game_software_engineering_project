from pathlib import Path
import json, math, hashlib
from collections import Counter
import numpy as np

ROOT=Path(__file__).resolve().parents[1]
DOC=ROOT/'Documentation'
def read(p):return json.loads(p.read_text(encoding='utf-8-sig'))
def write(p,d):p.write_text(json.dumps(d,ensure_ascii=False,indent=2)+'\n',encoding='utf-8-sig',newline='\r\n')
catalog=read(DOC/'CityAssetCatalog.json');assets={a['id']:a for a in catalog['assets']}
assets['C_ServiceWorkbench_B']['collision_boxes'][0]['center'][2]=.495
def rotation(yaw):
    r=math.radians(yaw);return np.array([[math.cos(r),-math.sin(r),0],[math.sin(r),math.cos(r),0],[0,0,1]])
def point(instance,socket):
    s=next(s for s in assets[instance['asset']]['notes']['sockets'] if s['name']==socket)
    r=rotation(instance['yaw']);return r@np.array(s['position'])+instance['position'],r@np.array(s['outward_tangent']),s['top_z']+instance['position'][2]
def anchored(ident,socket,target,yaw=0):
    s=next(s for s in assets[ident]['notes']['sockets'] if s['name']==socket)
    return {'asset':ident,'position':(np.array(target)-rotation(yaw)@s['position']).tolist(),'yaw':yaw}
def attach(a,sa,ident,sb='start'):
    p,t,z=point(a,sa);s=next(s for s in assets[ident]['notes']['sockets'] if s['name']==sb)
    v=np.array(s['outward_tangent']);yaw=math.degrees(math.atan2(-t[1],-t[0])-math.atan2(v[1],v[0]))
    b=anchored(ident,sb,p,yaw);q,u,w=point(b,sb)
    assert np.linalg.norm(p-q)<1e-7 and np.linalg.norm(t+u)<1e-7 and abs(z-w)<1e-7
    return b
def join_check(a,sa,b,sb):
    p,t,z=point(a,sa);q,u,w=point(b,sb)
    assert np.linalg.norm(p-q)<1e-7 and np.linalg.norm(t+u)<1e-7 and abs(z-w)<1e-7

examples=[]
for ident,count,name in [('C_Curb_Curve_R4_22p5',4,'Curve90_R4'),('C_Curb_Curve_R8_15',6,'Curve90_R8')]:
    chain=[anchored(ident,'start',[0,0,0])]
    for i in range(count-1):chain.append(attach(chain[-1],'end',ident))
    radius=assets[ident]['notes']['curve_radius'];end=point(chain[-1],'end')[0]
    assert np.linalg.norm(end-[radius,radius,0])<1e-7
    examples.append({'id':name,'instances':chain,'note':f'{count} short modules form a 90 degree curb; this is a curb edge, not a road slab.','socket_checks':count-1})
drive=[anchored('C_Curb_Transition_Left','start',[0,0,0])]
drive.append(attach(drive[-1],'end','C_Curb_Driveway_2m'))
drive.append(attach(drive[-1],'end','C_Curb_Transition_Right'))
assert np.linalg.norm(point(drive[-1],'end')[0]-[4,0,0])<1e-7
examples.append({'id':'Driveway_4m','instances':drive,'note':'1m transition .16 to .055 + 2m lowered curb + 1m transition .055 to .16; road surface stays independent.','socket_checks':2})
left=anchored('C_Curb_TJunction_Left','end',[-4,1.2,0]);right=anchored('C_Curb_TJunction_Right','end',[4,1.2,0])
tparts=[left,right,attach(left,'start','C_Curb_Straight_2m','end'),attach(right,'start','C_Curb_Straight_2m','start'),attach(left,'end','C_Curb_Straight_2m','start'),attach(right,'end','C_Curb_Straight_2m','end')]
examples.append({'id':'T_Branch_8m','instances':tparts,'branch_width_between_socket_centrelines':8,'note':'Mirrored returns surround the branch. Leave the centre open. Place right upright by its END socket so its bevel stays on the road side. The complete junction is not a mesh.','socket_checks':4})
examples.append({'id':'ServiceBay','instances':[{'asset':'C_ServiceWorkbench_A','position':[0,0,0],'yaw':0},{'asset':'C_RepairTools_Set','position':[.35,-.11,.99],'yaw':0},{'asset':'C_Toolbox_Open','position':[-.78,-.05,.99],'yaw':0},{'asset':'C_ToolChest','position':[-1.82,.1,0],'yaw':0},{'asset':'C_HandCart_B','position':[1.85,-.30,0],'yaw':0},{'asset':'C_Unloading_SackPile','position':[3.0,1.3,0],'yaw':0}], 'note':'Preview-only local arrangement. Worktop contact at .99; world placement and actor wrists remain integration work.'})
modules=[{'id':a['id'],'sockets':a['notes']['sockets'],'walk_side':a['notes']['walk_side'],'bounds':a['lods'][0]['bounds'],'lod1_bounds':a['lods'][1]['bounds']} for a in catalog['assets'] if a['family']=='StreetModules']
assembly={'version':1,'coordinates':'raw Z-up, local ground Z=0, rotations around +Z in degrees','placement_applied_to_game':False,'connection_rule':['Choose the two sockets being joined; end-to-start is usual, but the mirrored T return can need end-to-end.','Rotate B until its outward tangent is the negative of A socket outward tangent.','Translate B so both socket positions coincide; require equal socket world top Z.','Keep the bevel facing the carriageway. Build on either road edge with rotation and socket choice; do not mirror transforms.'],'modules':modules,'examples':examples,'numeric_check':{'status':'pass','socket_pair_tests':sum(e.get('socket_checks',0) for e in examples),'position_tolerance':1e-7,'top_height_tolerance':1e-7},'navigation':'Curbs are .16 high, driveway centre .055. Use step-height or detailed low collision; no full-height 2D impassable rectangle around curves/T empty corners. Preserve 3-unit clear pedestrian strip.'}
write(DOC/'CityStreetModuleConnections.json',assembly)

layout_path=ROOT.parent/'City/city-layout.json';raw=layout_path.read_bytes();city=json.loads(raw.decode('utf-8-sig'));snapshot=hashlib.sha256(raw).hexdigest()
for a in catalog['assets']:
    if a.get('order_group')!='streets_and_duties_addition':continue
    ident=a['id'];placement={'applied':False,'layout_sha256':snapshot,'world_transform_assigned':False}
    if a['family']=='StreetModules':
        placement.update(mode='road-edge socket module',reference='Documentation/CityStreetModuleConnections.json',note='Follow actual street capsule edges; align successive sockets, not an axis-aligned road bounding box. Determine the ground and side on the final road path.')
    elif ident.startswith(('C_PedestrianGuide','C_BikeRack')):
        placement.update(mode='street or park frontage accessory',district_candidates=[0,2,3,4],note='Outside the 3-unit walking strip, door approaches and duty points. Choose final position after sidewalk binding.')
    elif ident.startswith(('C_HandCart','C_Cargo','C_Unloading')):
        anchors=[{'district':d['district'],'slot':d['slot'],'point':d['supply'],'kind':'existing supply interaction, not prop origin'} for d in city['duties'] if d['kind']==3 and d['district'] in [1,3]][:6]
        placement.update(mode='supply-yard dressing or carried accessory',reference_interactions=anchors,note='Existing actor coordinates are reference markers only. Offset the prop by its grip/actor marker; never place a solid at the occupied actor location. Check road and quest clearance.')
    else:
        anchors=[{'district':d['district'],'slot':d['slot'],'point':d['work'],'kind':'existing work interaction, not prop origin'} for d in city['duties'] if d['kind']==2 and d['district'] in [1,3]][:6]
        placement.update(mode='service-work accessory',reference_interactions=anchors,note='Align workbench actor marker or mount cabinet to a building side. Use local work-surface and mount heights. Existing actor coordinates are not approved prop origins.')
    a['placement']=placement
catalog['license_and_source']['authoring']=list(dict.fromkeys(catalog['license_and_source']['authoring']+['Resource/IndustrialLowPoly/_Authoring/city_street_models.py','Resource/IndustrialLowPoly/_Authoring/produce_city_streets.py','Resource/IndustrialLowPoly/_Authoring/common.py']))
catalog['additional_order'].update(connection_spec='Documentation/CityStreetModuleConnections.json',preview_directory='Previews/City',npc_animation_policy='Reuse existing H_WorkIdle and H_CarryWalk as integration references; wrist/grip pose needs alignment. No new NPC skeleton or animation delivered for static props.')
catalog['integration']['numeric_test_report']='Documentation/CityIntegrationChecks.json'
catalog['integration']['runtime_manifest_refresh_required']=True
write(DOC/'CityAssetCatalog.json',catalog)
write(DOC/'CityPlacementCandidates.json',{'layout_snapshot':catalog['placement_snapshot'],'additional_order_snapshot_sha256':snapshot,'assets':[{'id':a['id'],'position':a['recommended_position'],'yaw':a['recommended_yaw'],'replaces':a['replaces'],'placement':a['placement']} for a in catalog['assets']]})
validation=read(DOC/'ValidationReport.json');city_validation=read(DOC/'CityAssetValidation.json')
pack=read(DOC/'PackInfo.json');pack.update(version='0.4',glb_count=validation['asset_count'],source_blend_count=len(list((ROOT/'Source').rglob('*.blend'))),texture_map_count=len(list((ROOT/'Textures').rglob('*.png'))),preview_count=len(list((ROOT/'Previews').rglob('*.png'))),validation_status=validation['status'])
pack['categories']['City']=catalog['glb_count'];pack['city_models']=catalog['asset_count'];pack['city_delivery_status']='Authored and structurally validated; not runtime-bound.'
pack['integration_validation_status']='Pending runtime manifest inventory and source hash regeneration; see CityIntegrationChecks.json.'
write(DOC/'PackInfo.json',pack)
checks=read(DOC/'CityIntegrationChecks.json')
checks['note']='The current 58 added GLBs and changed AssetCatalog are not reflected in the existing runtime manifest audit inventory/source hash. Both are generated-data checks. City layout tests pass. Runtime regeneration/binding is a separate integration task; no runtime files were edited here.'
checks['summary']={'resource_pack_tests':13,'resource_pack_passed':11,'resource_pack_generated_metadata_failures':2,'city_layout_tests':14,'city_layout_passed':14,'build_or_game_execution':False}
write(DOC/'CityIntegrationChecks.json',checks)
write(DOC/'CityDeliverySummary.json',{'version':'0.4','models':69,'glbs_with_lods':138,'original_city_order':{'models':40,'glbs':80,'complete':True},'additional_streets_and_duties_order':{'models':29,'glbs':58,'coverage':{'curbs_and_driveway':12,'service_and_delivery_and_wayfinding_props':17},'reused_models':['C_BusStop_A','C_BusStop_B','C_BusStop_C','C_StreetSign_A','C_StreetSign_B','C_StreetSign_C']},'sources':catalog['source_libraries'],'catalog':'Documentation/CityAssetCatalog.json','connections':'Documentation/CityStreetModuleConnections.json','validation':{'all_pack_glbs':validation['asset_count'],'all_pack_status':validation['status'],'city_glbs':city_validation.get('glb_count',138),'city_status':city_validation['status'],'city_report':'Documentation/CityAssetValidation.json','integration_report':'Documentation/CityIntegrationChecks.json'},'limits':'Triangle budgets and all exterior extents checked for both LODs. No skins/actions on static City assets.','runtime_binding_complete':False,'modified_game_code':False,'game_build_or_execution':False})
print('CITY_DELIVERY_FINALIZED',len(assets),'models',pack['glb_count'],'pack GLBs',assembly['numeric_check'])
