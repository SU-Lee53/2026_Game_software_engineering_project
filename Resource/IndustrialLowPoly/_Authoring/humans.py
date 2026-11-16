import bpy, math
import common as C
from mathutils import Vector

def build():
    C.reset()
    specs=[('root',(0,0,0),(0,0,.18),None),('pelvis',(0,0,.86),(0,0,1.02),'root'),
        ('spine',(0,0,1.02),(0,0,1.22),'pelvis'),('chest',(0,0,1.22),(0,0,1.43),'spine'),
        ('neck',(0,0,1.43),(0,0,1.53),'chest'),('head',(0,0,1.53),(0,0,1.75),'neck'),
        ('socket_head',(0,0,1.75),(0,0,1.80),'head'),
        ('socket_back',(0,.135,1.31),(0,.135,1.4),'chest')]
    joints={}
    for side,s in [('L',1),('R',-1)]:
        sh=(s*.19,0,1.40); el=(s*.43,0,1.21); wr=(s*.62,-.015,1.05); ha=(s*.69,-.015,1.00)
        hip=(s*.095,0,.9); knee=(s*.105,0,.48); ankle=(s*.105,.005,.105); toe=(s*.105,-.19,.055)
        joints[side]=(sh,el,wr,ha,hip,knee,ankle,toe)
        specs += [('clavicle.'+side,(s*.03,0,1.4),sh,'chest'),('upperarm.'+side,sh,el,'clavicle.'+side),
            ('forearm.'+side,el,wr,'upperarm.'+side),('hand.'+side,wr,ha,'forearm.'+side),
            ('socket_hand.'+side,ha,(s*.72,-.015,.98),'hand.'+side),
            ('thigh.'+side,hip,knee,'pelvis'),('shin.'+side,knee,ankle,'thigh.'+side),
            ('foot.'+side,ankle,toe,'shin.'+side)]
    rig=C.rig('SK_Human_SevenHeads',specs,'AD_HUMAN_V1')
    rig['rest_height_m']=1.75; rig['head_height_m']=.25; rig['head_units']=7
    parts={}; slots={}
    def part(name,objects,slot,bone=None):
        if bone:
            for o in objects: C.weights(o,bone)
        o=C.join(name,objects) if len(objects)>1 else objects[0]
        o.name=name; C.bind(o,rig); o['slot']=slot; o['attachment']='AD_HUMAN_V1'
        parts[name]=o; slots.setdefault(slot,[]).append(name)
        return o
    for label,width in [('Standard',1),('Gaunt',.90),('Broad',1.09)]:
        rings=[((0,0,1.5),.062*width,.062),((0,-.009,1.535),.087*width,.077),
            ((0,0,1.62),.102*width,.095),((0,.003,1.70),.102*width,.095),((0,.009,1.75),.072*width,.068)]
        objs=[C.ringmesh('skull',rings,'skin',12)]
        for s in [-1,1]: objs.append(C.ico('ear',(s*.104*width,0,1.626),(.018,.026,.037),'skin'))
        part('H_Head_'+label,objs,'Head','head')
    for label,scar in [('Neutral',False),('Stern',True),('Scarred',True)]:
        objs=[]
        for s in [-1,1]:
            objs += [C.box('eye_socket',(s*.039,-.100,1.649),(.040,.019,.024),'leather',.003),
                C.box('eye_white',(s*.039,-.112,1.649),(.030,.006,.012),'white'),
                C.box('iris',(s*.039,-.117,1.649),(.011,.004,.012),'black')]
            brow=C.box('brow',(s*.04,-.116,1.666),(.045,.009,.009),'leather')
            if label!='Neutral':
                # bake an inward tilted brow into the mesh
                center=Vector((s*.04,-.116,1.666))
                for v in brow.data.vertices:
                    p=v.co-center; v.co.z+=s*p.x*.25
            objs.append(brow)
        objs.append(C.mesh('nose',[(-.016,-.103,1.636),(.016,-.103,1.636),(0,-.146,1.603),(-.018,-.115,1.6),(.018,-.115,1.6)],[(0,1,2),(0,2,3),(1,4,2),(3,2,4)],'skin'))
        objs.append(C.box('mouth',(0,-.091,1.572),(.052,.009,.008),'scar'))
        if label=='Scarred': objs.append(C.limb('scar',(.057,-.11,1.66),(.071,-.099,1.606),.003,.002,'scar',4))
        if label=='Stern': objs.append(C.box('stubble',(0,-.083,1.55),(.105,.009,.022),'leather',.004))
        part('H_Face_'+label,objs,'Face','head')
    part('H_Hair_Cropped',[C.ringmesh('hair',[((0,.008,1.69),.103,.096),((0,.01,1.752),.075,.07),((0,.01,1.763),.045,.047)],'leather',10)],'Hair','head')
    part('H_Hair_Swept',[C.ringmesh('hair',[((0,.01,1.69),.102,.097),((-.018,.015,1.767),.08,.065),((-.035,.014,1.778),.04,.04)],'cloth_dark',10)],'Hair','head')
    part('H_Headwear_Beanie',[C.ringmesh('knit',[((0,.006,1.684),.113,.105),((0,.012,1.75),.108,.095),((0,.015,1.799),.047,.046)],'canvas',10),C.ringmesh('cuff',[((0,.006,1.685),.117,.109),((0,.006,1.713),.117,.109)],'cloth_dark',10)],'Headwear','head')
    part('H_Headwear_Hardhat',[C.ringmesh('helmet',[((0,.006,1.706),.128,.126),((0,.01,1.78),.099,.098),((0,.01,1.816),.035,.06)],'orange',10),C.box('brim',(0,-.042,1.706),(.268,.29,.017),'orange',.008),C.box('ridge',(0,.01,1.79),(.027,.19,.036),'orange',.007)],'Headwear','head')
    part('H_Headwear_SecurityHelmet',[C.ringmesh('helmet',[((0,.007,1.691),.120,.113),((0,.01,1.76),.114,.106),((0,.015,1.8),.05,.06)],'steel',10),C.box('visor',(0,-.124,1.693),(.226,.049,.014),'steel',.008)],'Headwear','head')
    part('H_Neck',[C.ringmesh('neck',[((0,0,1.42),.052,.05),((0,0,1.535),.047,.047)],'skin',8)],'Neck','neck')
    for style,mat in [('Body','skin'),('CivilianJacket','cloth_blue'),('WorkerCoat','canvas'),('SecurityVest','cloth_dark')]:
        add=.0 if style=='Body' else .013
        objs=[C.ringmesh('torso',[((0,0,.955),.128+add,.081+add),((0,0,1.09),.137+add,.086+add),((0,0,1.31),.184+add,.104+add),((0,0,1.407),.179+add,.089+add),((0,0,1.44),.071,.055)],mat,10)]
        if style!='Body':
            objs += [C.box('zip',(0,-.108,1.18),(.014,.012,.42),'steel'),
                C.box('collar_L',(.048,-.066,1.408),(.048,.10,.075),mat,.008),
                C.box('collar_R',(-.048,-.066,1.408),(.048,.10,.075),mat,.008)]
            for s in [-1,1]:
                objs.append(C.box('pocket',(s*.085,-.114,1.092),(.088,.024,.10),mat,.008))
                objs.append(C.box('pocket_flap',(s*.085,-.132,1.136),(.092,.012,.018),'leather',.003))
            if style=='WorkerCoat':
                for s in [-1,1]: objs.append(C.box('reflective_strip',(s*.113,-.101,1.285),(.028,.012,.15),'white'))
            if style=='SecurityVest':
                objs += [C.box('armour_front',(0,-.126,1.257),(.264,.046,.26),'steel',.014),C.box('badge',(-.074,-.153,1.32),(.043,.009,.05),'orange',.003)]
        o=part('H_Torso_'+style,objs,'Torso')
        for v in o.data.vertices:
            t=max(0,min(1,(v.co.z-1.08)/.22))
            for bn,w in [('spine',1-t),('chest',t)]:
                if w>0: (o.vertex_groups.get(bn) or o.vertex_groups.new(name=bn)).add([v.index],w,'REPLACE')
    for style,mat in [('Bare','skin'),('Jacket','cloth_blue'),('Worker','canvas'),('Security','cloth_dark')]:
        for side,s in [('L',1),('R',-1)]:
            sh,el,wr,ha,*_=joints[side]
            radius=.057 if style=='Bare' else .069
            part('H_UpperArm_'+style+'_'+side,[C.limb('upperarm',sh,el,(radius,radius*.95),(.046 if style=='Bare' else .057,.047),mat)],'UpperArm.'+side,'upperarm.'+side)
            objs=[C.limb('forearm',el,wr,(.047 if style=='Bare' else .057,.047),(.032 if style=='Bare' else .043,.034),mat)]
            if style!='Bare': objs.append(C.limb('cuff',tuple(Vector(wr)*.93+Vector(el)*.07),wr,.046,.045,'leather'))
            part('H_Forearm_'+style+'_'+side,objs,'Forearm.'+side,'forearm.'+side)
    for style,mat in [('Skin','skin'),('Glove','leather')]:
        for side,s in [('L',1),('R',-1)]:
            sh,el,wr,ha,*_=joints[side]
            objs=[C.limb('palm',wr,ha,(.035,.025),(.037,.024),mat),C.ico('thumb',(s*.644,-.048,1.027),(.027,.021,.029),mat)]
            part('H_Hand_'+style+'_'+side,objs,'Hand.'+side,'hand.'+side)
    for style,mat in [('Work','canvas'),('Dark','cloth_dark')]:
        part('H_Pelvis_'+style,[C.ringmesh('hips',[((0,0,.865),.151,.096),((0,0,.982),.137,.092)],mat,10),C.ringmesh('belt',[((0,0,.955),.145,.100),((0,0,.988),.145,.100)],'leather',10),C.box('buckle',(0,-.104,.972),(.043,.014,.032),'steel',.003)],'Pelvis','pelvis')
        for side,s in [('L',1),('R',-1)]:
            *_,hip,knee,ankle,toe=joints[side]
            part('H_Thigh_'+style+'_'+side,[C.limb('trouser_thigh',hip,knee,(.088,.087),(.057,.058),mat)],'Thigh.'+side,'thigh.'+side)
            part('H_Shin_'+style+'_'+side,[C.limb('trouser_shin',knee,ankle,(.059,.060),(.042,.044),mat)],'Shin.'+side,'shin.'+side)
    for side,s in [('L',1),('R',-1)]:
        *_,hip,knee,ankle,toe=joints[side]
        for style,mat in [('Boot','leather'),('HeavyBoot','black')]:
            objs=[C.box('sole',(s*.105,-.065,.027),(.11,.25,.05),'rubber',.014),C.box('toe',(s*.105,-.087,.073),(.105,.21,.085),mat,.02),C.limb('ankle',(s*.105,.008,.065),(s*.105,.008,.218),.052,.047,mat)]
            for z in [.11,.14,.17]: objs.append(C.box('lace',(s*.105,-.046,z),(.064,.012,.009),'rope'))
            part('H_Foot_'+style+'_'+side,objs,'Foot.'+side,'foot.'+side)
    objs=[C.box('bag',(0,.164,1.214),(.235,.14,.31),'canvas',.025),C.box('flap',(0,.184,1.383),(.25,.16,.06),'leather',.012)]
    for s in [-1,1]: objs.append(C.box('strap',(s*.111,.112,1.30),(.028,.029,.32),'leather',.006))
    part('H_Accessory_Backpack',objs,'Back','chest')
    part('H_Accessory_UtilityPouch',[C.box('pouch',(.155,0,.94),(.08,.13,.11),'leather',.01)],'Waist','pelvis')
    def preset(head,face,hair,hat,torso,sleeve,pants,glove,boot,bag=False):
        keys=['H_Head_'+head,'H_Face_'+face,'H_Neck','H_Torso_'+torso,'H_Pelvis_'+pants]
        if hair: keys.append('H_Hair_'+hair)
        if hat: keys.append('H_Headwear_'+hat)
        for side in ['L','R']:
            keys += ['H_UpperArm_'+sleeve+'_'+side,'H_Forearm_'+sleeve+'_'+side,'H_Hand_'+glove+'_'+side,'H_Thigh_'+pants+'_'+side,'H_Shin_'+pants+'_'+side,'H_Foot_'+boot+'_'+side]
        if bag: keys.append('H_Accessory_Backpack')
        return keys
    presets={
        'H_Civilian':preset('Gaunt','Neutral','Swept',None,'CivilianJacket','Jacket','Dark','Skin','Boot',True),
        'H_Worker':preset('Standard','Scarred',None,'Hardhat','WorkerCoat','Worker','Work','Glove','Boot'),
        'H_Security':preset('Broad','Stern',None,'SecurityHelmet','SecurityVest','Security','Dark','Glove','HeavyBoot'),
        'H_Survivor':preset('Standard','Scarred',None,'Beanie','CivilianJacket','Jacket','Work','Glove','Boot',True)}
    for name,o in parts.items(): C.export(name,[rig,o],'Humans/Parts',extra={'slot':o['slot'],'skeleton_id':'AD_HUMAN_V1'})
    def base():
        for side,s in [('L',1),('R',-1)]:
            C.rotate(rig.pose.bones['upperarm.'+side],(0,s*.65,0))
            C.rotate(rig.pose.bones['forearm.'+side],(-.12,0,0))
    actions=[]
    def make(name,frames,func,loop=False): actions.append(C.action(rig,name,frames,func,loop))
    make('H_ReferencePose',2,lambda t,f:None)
    make('H_TurnBase',2,lambda t,f:base())
    def idle(t,f):
        base(); C.rotate(rig.pose.bones['chest'],(.015*math.sin(2*math.pi*t),0,.01*math.sin(2*math.pi*t)))
        C.translate(rig.pose.bones['pelvis'],(0,0,.003*math.sin(2*math.pi*t)))
    make('H_Idle',61,idle,True)
    def gait(t,run=False,mix=None):
        base(); p=t*2*math.pi; k=(1 if run else 0) if mix is None else mix
        amp=.39+.32*k; kneeamp=.46+.75*k
        for side,s in [('L',1),('R',-1)]:
            w=p+(0 if s==1 else math.pi)
            swing=math.sin(w)
            C.rotate(rig.pose.bones['thigh.'+side],(-amp*swing,0,0))
            C.rotate(rig.pose.bones['shin.'+side],(max(0,-swing)*kneeamp+.045,0,0))
            C.rotate(rig.pose.bones['foot.'+side],(.12*swing-max(0,-swing)*.22,0,0))
            C.rotate(rig.pose.bones['upperarm.'+side],((.36+.44*k)*swing,s*.65,0))
            C.rotate(rig.pose.bones['forearm.'+side],(-.14-.84*k,0,0))
        C.translate(rig.pose.bones['pelvis'],(0,0,.011*(1-math.cos(2*p))+.016*k*(1+math.cos(2*p))))
        C.rotate(rig.pose.bones['spine'],(-.05-.11*k,0,.035*math.sin(p)))
        C.rotate(rig.pose.bones['chest'],(0,0,-.045*math.sin(p)))
    make('H_Walk',31,lambda t,f:gait(t),True)
    make('H_Run',21,lambda t,f:gait(t,True),True)
    make('H_WalkToRun',25,lambda t,f:gait(t,mix=t*t*(3-2*t)))
    make('H_RunToWalk',25,lambda t,f:gait(t,mix=1-t*t*(3-2*t)))
    for direction,sign in [('Left',1),('Right',-1)]:
        def turn(t,f,sign=sign):
            base(); ease=t*t*(3-2*t)
            C.rotate(rig.pose.bones['root'],(0,0,sign*math.pi*.5*ease))
            C.rotate(rig.pose.bones['head'],(0,0,sign*.2*math.sin(math.pi*t)))
            for side,s in [('L',1),('R',-1)]:
                w=math.sin(t*4*math.pi+(0 if s==1 else math.pi))
                C.rotate(rig.pose.bones['thigh.'+side],(-.18*w,0,0))
                C.rotate(rig.pose.bones['shin.'+side],(.25*max(0,-w),0,0))
        make('H_Turn'+direction,25,turn)
    def attack(t,f):
        base(); hit=max(0,math.sin(math.pi*min(1,max(0,(t-.18)/.58))))
        C.rotate(rig.pose.bones['upperarm.R'],(-1.6*hit,-.65+.35*hit,-.15*hit))
        C.rotate(rig.pose.bones['forearm.R'],(-.6*(1-hit),0,0))
        C.rotate(rig.pose.bones['chest'],(-.12*hit,0,-.28*hit))
        C.rotate(rig.pose.bones['upperarm.L'],(-.45*hit,.65,0))
        C.translate(rig.pose.bones['pelvis'],(0,-.055*hit,-.025*hit))
    make('H_Attack',31,attack)
    def jump(t,f):
        base()
        if t<.2: z=-.11*math.sin(t/.2*math.pi)
        elif t<.75: z=.48*math.sin((t-.2)/.55*math.pi)
        else: z=-.11*math.sin((t-.75)/.25*math.pi)
        C.translate(rig.pose.bones['pelvis'],(0,0,z))
        bend=.5*max(0,-z)/.11+.35*max(0,z)/.48
        for side,s in [('L',1),('R',-1)]:
            C.rotate(rig.pose.bones['thigh.'+side],(-bend,0,0)); C.rotate(rig.pose.bones['shin.'+side],(bend*1.6,0,0))
            C.rotate(rig.pose.bones['upperarm.'+side],(-max(0,z)*1.4,s*.65,0))
    make('H_Jump',41,jump)
    make('H_JumpStart',9,lambda t,f:jump(t*.2,f))
    make('H_JumpAir',23,lambda t,f:jump(.2+t*.55,f))
    make('H_JumpLand',11,lambda t,f:jump(.75+t*.25,f))
    rig.animation_data.action=actions[2]; bpy.context.scene.frame_set(1)
    for name,keys in presets.items():
        C.export(name,[rig]+[parts[k] for k in keys],'Humans/Presets',True,{'parts':keys,'skeleton_id':'AD_HUMAN_V1'})
    C.hide(list(parts.values()))
    for k in presets['H_Civilian']: parts[k].hide_set(False); parts[k].hide_render=False
    bpy.context.scene.frame_end=61
    C.save('Humans_Modular')
    C.preview('Human_Civilian',(0,0,.92),2.2)
    # Native .blend keeps all alternatives in place, hidden until explicitly selected.
    C.write_json('Documentation/HumanAssembly.json',{'skeleton':'AD_HUMAN_V1','height_m':1.75,'head_units':7,'slots':slots,'presets':presets,'replace_rules':['Headwear replaces Hair by default','Select exactly one mesh per body slot','Face, Neck and accessories are optional additive slots','Keep armature and part transforms unchanged; rebind duplicate imported skins to the shared skeleton by bone name'],'actions':[a.name for a in actions]})
    return parts,presets