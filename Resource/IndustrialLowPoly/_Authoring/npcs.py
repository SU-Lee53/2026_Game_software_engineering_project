import bpy, math, json
from mathutils import Vector, Matrix
import common as C

DISTRICTS=['Sinhang','Ironworks','Market','Harbor','Highland']
FACTIONS=['Security','Organization','Smugglers','Rangers','Union']
PALETTE={'Sinhang':(.28,.37,.41),'Ironworks':(.43,.31,.25),'Market':(.53,.43,.29),'Harbor':(.24,.34,.38),'Highland':(.40,.44,.32),'Medic':(.41,.53,.50),'Security':(.20,.28,.33),'Organization':(.44,.29,.23),'Smugglers':(.38,.25,.27),'Rangers':(.25,.37,.36),'Union':(.37,.42,.29),'Dark':(.45,.33,.26),'Pale':(.75,.68,.60)}

def build():
    bpy.ops.wm.open_mainfile(filepath=str(C.ROOT/'Source/Humans_Modular.blend'),load_ui=False,use_scripts=False)
    C.M.clear()
    for m in bpy.data.materials:
        if m.name.startswith('MAT_'): C.M[m.name[4:]]=m
    for key,rgb in PALETTE.items():
        m=bpy.data.materials.new('MAT_NPC_'+key); m.use_nodes=True; m.diffuse_color=(*rgb,1)
        bs=m.node_tree.nodes.get('Principled BSDF'); bs.inputs['Base Color'].default_value=(*rgb,1); bs.inputs['Roughness'].default_value=.94
        C.M['npc_'+key]=m
        if key in ['Dark','Pale']: C.M['skin_'+key.lower()]=m
    rig=next(o for o in bpy.context.scene.objects if o.type=='ARMATURE'); rig.name='SK_Human_Districts'
    parts={o.name:o for o in bpy.context.scene.objects if o.type=='MESH' and o.get('slot')}
    original_parts=set(parts); additions={}; slots={}
    for o in parts.values(): slots.setdefault(o['slot'],[]).append(o.name)
    def new(name,obs,slot,bone=None):
        if bone:
            for o in obs: C.weights(o,bone)
        o=C.join(name,obs) if len(obs)>1 else obs[0]; o.name=name; C.bind(o,rig); o['slot']=slot; o['attachment']='AD_HUMAN_V1'
        parts[name]=o; additions[name]=o; slots.setdefault(slot,[]).append(name); return o
    def recolour(name,src,key,swap):
        o=parts[src].copy(); o.data=parts[src].data.copy(); bpy.context.collection.objects.link(o); o.name=name
        for i,mat in enumerate(o.data.materials):
            if mat.name.removeprefix('MAT_') in swap: o.data.materials[i]=C.M[key]
        o.parent=rig; o.hide_set(False); o.hide_render=False
        parts[name]=o; additions[name]=o; slots.setdefault(o['slot'],[]).append(name); return o
    def weighted_detail(o,bone='chest'):
        C.weights(o,bone); return o
    for district in DISTRICTS+['Medic']+FACTIONS:
        faction=district in FACTIONS
        style='SecurityVest' if faction else ('WorkerCoat' if district in ['Ironworks','Harbor','Medic'] else 'CivilianJacket')
        t=recolour('H_Torso_'+district,'H_Torso_'+style,'npc_'+district,['cloth_blue','canvas','cloth_dark','steel'])
        sleeve='Security' if faction else ('Worker' if style=='WorkerCoat' else 'Jacket')
        for side in ['L','R']:
            recolour('H_UpperArm_'+district+'_'+side,'H_UpperArm_'+sleeve+'_'+side,'npc_'+district,['cloth_blue','canvas','cloth_dark'])
            recolour('H_Forearm_'+district+'_'+side,'H_Forearm_'+sleeve+'_'+side,'npc_'+district,['cloth_blue','canvas','cloth_dark'])
        # Compact chest identifiers, carried by the same chest joint.
        details=[]
        if faction:
            symbols={'Security':3,'Organization':2,'Smugglers':1,'Rangers':4,'Union':5}
            for k in range(symbols[district]): details.append(weighted_detail(C.box('faction_tick',(-.082+k*.012,-.154,1.326),(.006,.007,.030),'white')))
        if district=='Medic':
            details=[weighted_detail(C.box('medical_marker',(0,-.132,1.32),(.020,.012,.085),'white')),weighted_detail(C.box('medical_marker',(0,-.132,1.32),(.077,.012,.020),'white'))]
        if details:
            bpy.ops.object.select_all(action='DESELECT'); t.select_set(True)
            for o in details:o.select_set(True)
            bpy.context.view_layer.objects.active=t; bpy.ops.object.join()
    new('H_Accessory_CourierSatchel',[C.box('satchel',(.178,.03,1.04),(.14,.16,.20),'leather',.017),C.limb('strap',(-.13,-.125,1.39),(.16,-.11,1.0),.012,.012,'leather',6)],'Back','chest')
    new('H_Accessory_Apron',[C.box('bib',(0,-.145,1.21),(.23,.015,.28),'canvas',.005),C.mesh('apron',[(-.13,-.13,1.08),(.13,-.13,1.08),(.16,-.145,.80),(-.16,-.145,.80)],[(0,1,2,3)],'canvas')],'Apron','spine')
    tools=[]
    for s in [-1,1]:
        tools += [C.box('pouch',(s*.16,.015,.97),(.09,.13,.12),'leather',.008),C.limb('tool',(s*.181,-.034,.97),(s*.181,-.034,1.13),.009,.009,'steel',6)]
    new('H_Accessory_ToolBelt',tools,'Waist','pelvis')
    med=[C.box('medic_bag',(.17,0,.99),(.14,.17,.18),'white',.017),C.box('medical_cross',(.245,-.015,.99),(.01,.022,.09),'npc_Medic'),C.box('medical_cross',(.245,-.015,.99),(.01,.09,.022),'npc_Medic')]
    new('H_Accessory_MedicBag',med,'Waist','pelvis')
    new('H_Accessory_Radio',[C.box('radio',(-.13,-.14,1.28),(.05,.038,.105),'black',.006),C.limb('antenna',(-.13,-.14,1.32),(-.13,-.14,1.44),.004,.004,'black',6)],'ChestGear','chest')
    # Socket-driven item remains attached to the right hand through phone and movement clips.
    hand=rig.data.bones['hand.R']; p=hand.head_local.lerp(hand.tail_local,.72)
    hv=(hand.tail_local-hand.head_local).normalized(); hp=p+Vector((0,-.022,0))
    new('H_Accessory_Handset',[C.limb('handset',hp-hv*.05,hp+hv*.05,(.023,.013),(.023,.013),'black',4)],'HandItem.R','hand.R')
    for key in ['Sinhang','Market','Harbor','Highland']+FACTIONS:
        o=recolour('H_Headwear_'+key+'Cap','H_Headwear_Beanie','npc_'+key,['canvas','cloth_dark'])
        # Short cuff cap profile, leaves the existing head shape and face intact.
        for v in o.data.vertices: v.co.z=1.684+(v.co.z-1.684)*.72
        brim=C.box('cap_peak',(0,-.115,1.706),(.18,.12,.012),'npc_'+key,.007); C.weights(brim,'head')
        bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); brim.select_set(True); bpy.context.view_layer.objects.active=o; bpy.ops.object.join()
    for skin in ['Dark','Pale']:
        for src in ['H_Head_Standard','H_Head_Gaunt','H_Head_Broad','H_Face_Neutral','H_Face_Stern','H_Face_Scarred']:
            recolour(src+'_'+skin,src,'skin_'+skin.lower(),['skin'])
    # Export each additive or replaceable slot in the exact shared bind pose.
    rig.data.pose_position='REST'
    for name,o in additions.items(): C.export(name,[rig,o],'NPCs/Parts',extra={'slot':o['slot'],'skeleton_id':'AD_HUMAN_V1'})
    rig.data.pose_position='POSE'
    def base():
        for side,s in [('L',1),('R',-1)]:
            C.rotate(rig.pose.bones['upperarm.'+side],(0,s*.65,0)); C.rotate(rig.pose.bones['forearm.'+side],(-.12,0,0))
    def pm(name):
        pb=rig.pose.bones[name]; b=pb.bone
        basis=Matrix.Translation(pb.location) @ pb.rotation_quaternion.to_matrix().to_4x4()
        return (pm(pb.parent.name) @ pb.parent.bone.matrix_local.inverted() @ b.matrix_local @ basis) if pb.parent else b.matrix_local @ basis
    def aim(name,target):
        pb=rig.pose.bones[name]; b=pb.bone
        parent=pm(pb.parent.name) @ pb.parent.bone.matrix_local.inverted() @ b.matrix_local if pb.parent else b.matrix_local
        direction=Vector(target)-parent.translation
        targetq=(b.tail_local-b.head_local).rotation_difference(direction) @ b.matrix_local.to_quaternion()
        pb.rotation_quaternion=parent.to_quaternion().inverted() @ targetq
    def arm(side,wrist,elbow_hint,hand_direction=(0,0,1)):
        un='upperarm.'+side; fn='forearm.'+side; hn='hand.'+side
        shoulder=pm(un).translation; target=Vector(wrist); delta=target-shoulder; distance=delta.length
        axis=delta.normalized(); l1=rig.data.bones[un].length; l2=rig.data.bones[fn].length
        distance=min(l1+l2-.001,max(abs(l1-l2)+.001,distance))
        a=(l1*l1-l2*l2+distance*distance)/(2*distance); h=math.sqrt(max(0,l1*l1-a*a))
        bend=Vector(elbow_hint)-shoulder; bend=(bend-axis*bend.dot(axis)).normalized()
        elbow=shoulder+axis*a+bend*h
        aim(un,elbow);aim(fn,target);aim(hn,target+Vector(hand_direction)*.12)
    def routine(t,f,kind):
        base(); p=math.tau*t
        C.rotate(rig.pose.bones['chest'],(.012*math.sin(p),0,.012*math.sin(p)))
        if kind=='Work':
            for side,s in [('L',1),('R',-1)]:
                C.rotate(rig.pose.bones['upperarm.'+side],(-.42+.06*math.sin(p),s*.57,0)); C.rotate(rig.pose.bones['forearm.'+side],(-.85+.11*math.sin(p),0,0))
            C.rotate(rig.pose.bones['spine'],(-.11,0,0))
        elif kind=='Talk':
            C.rotate(rig.pose.bones['upperarm.R'],(-.20-.08*math.sin(p),-.65,0)); C.rotate(rig.pose.bones['forearm.R'],(-.70-.22*math.sin(p),0,0)); C.rotate(rig.pose.bones['head'],(.03*math.sin(p),0,.05*math.sin(p)))
        elif kind=='Phone':
            C.rotate(rig.pose.bones['upperarm.R'],(-.15,-1.43,-.24)); C.rotate(rig.pose.bones['forearm.R'],(-2.02,0,.18)); C.rotate(rig.pose.bones['head'],(0,-.035,0))
        elif kind=='Guard':
            C.rotate(rig.pose.bones['head'],(0,0,.17*math.sin(p))); C.rotate(rig.pose.bones['upperarm.R'],(-.1,-.65,0)); C.rotate(rig.pose.bones['forearm.R'],(-.45,0,0))
        elif kind=='Shelter':
            C.translate(rig.pose.bones['pelvis'],(0,0,-.26)); C.rotate(rig.pose.bones['spine'],(-.32,0,0))
            for side,s in [('L',1),('R',-1)]:
                C.rotate(rig.pose.bones['thigh.'+side],(-.70,0,0)); C.rotate(rig.pose.bones['shin.'+side],(1.20,0,0)); C.rotate(rig.pose.bones['upperarm.'+side],(-.65,s*.7,0)); C.rotate(rig.pose.bones['forearm.'+side],(-1.3,0,0))
        if kind=='Phone': arm('R',(-.15,-.12,1.56),(-.44,-.12,1.24),(0,0,1))
        elif kind=='Work':
            for side,s in [('L',1),('R',-1)]:arm(side,(s*.18,-.27,1.11+.015*math.sin(p)),(s*.31,-.03,1.04),(0,-1,.1))
        elif kind=='Talk':arm('R',(-.29,-.25,1.19+.035*math.sin(p)),(-.32,-.02,1.03),(-.15,-.4,.8))
        elif kind=='Shelter':
            head=pm('head').translation
            for side,s in [('L',1),('R',-1)]:arm(side,head+Vector((s*.11,-.1,.02)),(s*.30,-.17,head.z-.16),(0,0,1))
    for name,kind in [('H_WorkIdle','Work'),('H_Talk','Talk'),('H_PhoneCall','Phone'),('H_GuardIdle','Guard'),('H_Shelter','Shelter')]: C.action(rig,name,61,lambda t,f,k=kind:routine(t,f,k),True)
    def carry(t,f):
        base(); p=math.tau*t
        for side,s in [('L',1),('R',-1)]:
            w=math.sin(p+(0 if s==1 else math.pi)); C.rotate(rig.pose.bones['thigh.'+side],(-.39*w,0,0)); C.rotate(rig.pose.bones['shin.'+side],(.46*max(0,-w)+.045,0,0)); C.rotate(rig.pose.bones['foot.'+side],(.12*w-max(0,-w)*.22,0,0))
            C.rotate(rig.pose.bones['upperarm.'+side],(-.45,s*.55,0)); C.rotate(rig.pose.bones['forearm.'+side],(-1.0,0,0))
        C.translate(rig.pose.bones['pelvis'],(0,0,.011*(1-math.cos(2*p))))
        for side,s in [('L',1),('R',-1)]:arm(side,(s*.14,-.31,1.075),(s*.30,-.04,1.01),(0,-1,0))
    C.action(rig,'H_CarryWalk',31,carry,True)
    actions=sorted(a.name for a in bpy.data.actions if a.name.startswith('H_'))
    presets={}; metadata={}
    def make(name,district,role,torso,hat=None,gear=(),faction=None,field=False,head='Standard',face='Neutral'):
        keys=['H_Head_'+head,'H_Face_'+face,'H_Neck','H_Torso_'+torso,'H_Pelvis_'+('Work' if district in ['Ironworks','Highland'] else 'Dark')]
        keys.append('H_Headwear_'+hat if hat else 'H_Hair_Cropped')
        for side in ['L','R']:
            pants='Work' if district in ['Ironworks','Highland'] else 'Dark'
            keys+=['H_UpperArm_'+torso+'_'+side,'H_Forearm_'+torso+'_'+side,'H_Hand_'+('Glove' if faction or district in ['Ironworks','Harbor'] else 'Skin')+'_'+side,'H_Thigh_'+pants+'_'+side,'H_Shin_'+pants+'_'+side,'H_Foot_'+('HeavyBoot' if faction else 'Boot')+'_'+side]
        keys+=list(gear); presets[name]=keys; metadata[name]={'district':district,'role':role,'faction':faction,'field':field}
    make('NPC_Sinhang_Resident','Sinhang','resident','Sinhang',head='Gaunt')
    make('NPC_Sinhang_Courier','Sinhang','courier','Sinhang','SinhangCap',['H_Accessory_CourierSatchel'])
    make('NPC_Ironworks_Mechanic','Ironworks','mechanic','Ironworks',None,['H_Accessory_ToolBelt'],face='Scarred')
    make('NPC_Ironworks_FoundryWorker','Ironworks','foundry_worker','Ironworks','Hardhat',['H_Accessory_ToolBelt'],head='Broad')
    make('NPC_Market_Vendor','Market','vendor','Market','MarketCap',['H_Accessory_Apron'])
    make('NPC_Market_Shopkeeper','Market','shopkeeper','Market',None,['H_Accessory_UtilityPouch'],head='Gaunt')
    make('NPC_Harbor_Dockworker','Harbor','dockworker','Harbor','Hardhat',['H_Accessory_ToolBelt'],head='Broad')
    make('NPC_Harbor_Fisher','Harbor','fisher','Harbor','HarborCap',['H_Accessory_Apron'],face='Stern')
    make('NPC_Highland_Medic','Highland','medic','Medic',None,['H_Accessory_MedicBag'])
    make('NPC_Highland_CooperativeWorker','Highland','cooperative_worker','Highland','HighlandCap',['H_Accessory_Backpack'])
    for district,faction in zip(DISTRICTS,FACTIONS):
        make('NPC_'+faction+'_Garrison',district,'garrison',faction,faction+'Cap',['H_Accessory_Radio'],faction,head='Broad',face='Stern')
        make('NPC_'+faction+'_Field',district,'field',faction,'SecurityHelmet' if faction=='Security' else faction+'Cap',['H_Accessory_Radio','H_Accessory_Backpack','H_Accessory_UtilityPouch'],faction,True,face='Scarred')
    rig.animation_data.action=bpy.data.actions['H_Idle']; bpy.context.scene.frame_set(1)
    for name,keys in presets.items(): C.export(name,[rig]+[parts[k] for k in keys],'NPCs/Presets',True,dict(parts=keys,actions=actions,skeleton_id='AD_HUMAN_V1',**metadata[name]))
    C.hide(list(parts.values()))
    for k in presets['NPC_Sinhang_Courier']: parts[k].hide_set(False); parts[k].hide_render=False
    rig['default_preset']='NPC_Sinhang_Courier'; bpy.context.scene.frame_end=61
    C.save('NPC_Districts')
    C.write_json('Documentation/NPCDistrictAssembly.json',{'version':2,'skeleton':'AD_HUMAN_V1','height_m':1.75,'head_units':7,'new_parts':sorted(additions),'slots':slots,'presets':presets,'metadata':metadata,'actions':actions,'rules':['One part per body slot; accessories occupy separate named additive slots.','Face and head skin suffixes must match. Replace hair with headwear.','Presets reference both original Humans parts and new NPCs parts. Keep shared rest transforms and bone names.','All characters share original movement and combat clips plus six daily routine clips.']})