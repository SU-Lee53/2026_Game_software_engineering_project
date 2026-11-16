import bpy, json, struct
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def load(path): return json.loads((ROOT/path).read_text(encoding='utf-8-sig'))
def write(path,data): (ROOT/path).write_text(json.dumps(data,ensure_ascii=False,indent=2)+'\n',encoding='utf-8-sig',newline='\r\n')
validation=load('Documentation/ValidationReport.json')
assert validation['status']=='pass'
catalog=load('Documentation/AssetCatalog.json')
byfile={x['file']:x for x in validation['files']}
profiles=[]
for prefix,skeleton,example,walkspeed,runspeed,runframes in [
    ('H_','AD_HUMAN_V1','Exports/Humans/Presets/H_Civilian.glb',1.4,4.2,21),
    ('D_','AD_DOG_V1','Exports/Dogs/Presets/D_Rottweiler.glb',1.8,6.2,19)]:
    lengths={'ReferencePose':2,'TurnBase':2,'Idle':61,'Walk':31,'Run':runframes,'WalkToRun':25,'RunToWalk':25,'TurnLeft':25,'TurnRight':25,'Attack':31 if prefix=='H_' else 25,'Jump':41,'JumpStart':9,'JumpAir':23,'JumpLand':11}
    clips=[]
    for actual in byfile[example]['animations']:
        short=actual['name'][2:]; frames=lengths[short]
        assert abs(actual['seconds']-(frames-1)/30)<1e-5
        clips.append({'name':actual['name'],'frames':[1,frames],'seconds':actual['seconds'],
            'loop':short in ('Idle','Walk','Run'),'space':'absolute local bone transforms',
            'horizontal_root_translation_m':[0,0,0],
            'root_yaw_degrees':90 if short=='TurnLeft' else (-90 if short=='TurnRight' else 0),
            'vertical_motion':'pelvis animation; optional extraction/replacement for physics' if 'Jump' in short else 'minor pose/breath/bob only'})
    if prefix=='H_':
        upper=['spine','chest','neck','head']+[bn+'.'+side for side in ['L','R'] for bn in ['clavicle','upperarm','forearm','hand']]
    else: upper=['chest','neck','head','jaw','ear.L','ear.R']
    profiles.append({'skeleton_id':skeleton,'prefix':prefix,'example_glb':example,'clips':clips,
        'speed_blend':{'units':'metres_per_second','values_are_unmeasured_starting_points':True,'idle_below':.1,'walk_at':walkspeed,'run_at':runspeed,
            'between_walk_and_run':'clamp((speed-walk_at)/(run_at-walk_at),0,1)',
            'phase_sync':'sample Walk and Run at the same normalised cycle phase; do not use equal raw frame numbers'},
        'transitions':[
            {'from':'Idle','to':'Walk','blend_seconds':.18},
            {'from':'Walk','to':'Run','blend_seconds':.18,'sync_phase':True},
            {'from':'Run','to':'Walk','blend_seconds':.18,'sync_phase':True},
            {'from':'Locomotion','to':'Idle','blend_seconds':.2},
            {'from':'Idle','to':'TurnLeft|TurnRight','blend_seconds':.12,'reference_pose':prefix+'TurnBase'},
            {'from':'Locomotion','to':'Attack','blend_seconds':.08},
            {'from':'Attack','to':'Locomotion','blend_seconds':.16},
            {'from':'Locomotion','to':'JumpStart','blend_seconds':.08},
            {'from':'JumpStart','to':'JumpAir','blend_seconds':0,'matching_boundary_pose':True},
            {'from':'JumpAir','to':'JumpLand','blend_seconds':0,'matching_boundary_pose':True},
            {'from':'JumpLand','to':'Locomotion','blend_seconds':.16}],
        'turn':{'yaw_degrees':90,'seconds':.8,'use_when_speed_below':.2,'world_rotation_policy':'consume root yaw once, then preserve resulting actor world heading; alternatively remove root yaw and rotate actor in code'},
        'jump':{'total_seconds':40/30,'start_seconds':8/30,'air_seconds':22/30,'land_seconds':10/30,
            'takeoff_seconds':8/30,'landing_seconds':30/30,'peak_pelvis_height_m':.48 if prefix=='H_' else .40,
            'air_loop':False,'physics_policy':'choose animated pelvis trajectory OR remove/compensate it when physics drives height'},
        'masks':{'upper_body':upper,'full_body':'all bones','upper_body_attack_default':prefix=='H_'},
        'transition_clips':{'entry_phase':0,'exit_phase':1,'walk_to_run':prefix+'WalkToRun','run_to_walk':prefix+'RunToWalk','arbitrary_phase_transition':'prefer direct phase-synchronised blend'}})
write('Documentation/AnimationGraph.json',{'schema_version':1,'fps':30,'blending':{'rotations':'shortest-path quaternion slerp','translations':'lerp','clips_are_additive':False,'additive_conversion_reference':'TurnBase or ReferencePose; subtract base transforms before adding deltas'},'profiles':profiles,'environment_loops':load('Documentation/NatureAssembly.json')['actions'],'mechanisms':load('Documentation/EnvironmentAssembly.json')['mechanisms']})
contracts=[]
for filename,ident in [('Humans_Modular','AD_HUMAN_V1'),('Dogs_Modular','AD_DOG_V1')]:
    bpy.ops.wm.open_mainfile(filepath=str(ROOT/'Source'/(filename+'.blend')),load_ui=False,use_scripts=False)
    rig=next(o for o in bpy.context.scene.objects if o.type=='ARMATURE' and o.get('skeleton_id')==ident)
    bones=[]
    for b in rig.data.bones:
        bones.append({'name':b.name,'parent':b.parent.name if b.parent else None,
            'head_blender_metres':list(b.head_local),'tail_blender_metres':list(b.tail_local),
            'rest_matrix_blender_row_major':[list(row) for row in b.matrix_local],
            'socket':b.name.startswith('socket_')})
    contracts.append({'skeleton_id':ident,'source':'Source/'+filename+'.blend','units':'metres','up_axis':'Z','forward_axis':'-Y','part_origin':[0,0,0],'bone_count':len(bones),'bones':bones})
write('Documentation/SkeletonContracts.json',{'schema_version':1,'blender_to_gltf_position':'(x,y,z) -> (x,z,-y)','gltf_bind_matrices':'Read inverseBindMatrices accessor from GLB; values are column-major glTF matrices, not the row-major Blender matrices below','skeletons':contracts})
write('Documentation/ModuleSockets.json',{'units':'metres; Blender local coordinates','wall_2m':{'left':[-1,0,0],'right':[1,0,0],'top':[0,0,2.8],'front':[0,-.1,1.4],'thickness':.2},'floor_2x2':{'corners':[[-1,-1,0],[1,-1,0],[1,1,0],[-1,1,0]],'top_z':0},'roof_2x2':{'place_at_storey_z':2.8,'corners':[[-1,-1,0],[1,-1,0],[1,1,0],[-1,1,0]]},'door':{'opening_width':.98,'opening_height':2.15,'hinge':[-.44,0,0]},'window':{'opening_width':1.02,'bottom_z':1,'height':1,'hinge':[-.45,0,1.05]},'stairs':{'rise':2.8,'run':3.08,'width':1},'rotation_steps_degrees':90})
counts={}
for entry in catalog:
    group=entry['file'].split('/')[1]; counts[group]=counts.get(group,0)+1
write('Documentation/PackInfo.json',{'name':'Ash District / Industrial Low Poly','version':'0.1','created_local_date':'2026-10-21','blender_version':bpy.app.version_string,'art_direction':'Modern declining industrial neighbourhood; cold muted concrete, rusty metal, worn wood and fabric','categories':counts,'glb_count':len(catalog),'source_blend_count':4,'texture_map_count':len(list((ROOT/'Textures').glob('*.png'))),'preview_count':len(list((ROOT/'Previews').glob('*.png'))),'unique_animation_count':len(validation['unique_animation_names']),'source_scope':'Resource/IndustrialLowPoly only; no game code modified','validation_status':validation['status'],'visual_review_performed':False,'external_assets_used':False})
print('DOCUMENTATION_COMPLETE',counts,flush=True)