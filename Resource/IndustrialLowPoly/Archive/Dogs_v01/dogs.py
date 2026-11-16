import bpy, math
from mathutils import Vector
import common as C

def build():
    C.reset()
    spec=[('root',(0,0,0),(0,0,.12),None),('pelvis',(0,.29,.53),(0,.12,.57),'root'),
        ('spine',(0,.12,.57),(0,-.17,.60),'pelvis'),('chest',(0,-.17,.60),(0,-.34,.64),'spine'),
        ('neck',(0,-.34,.64),(0,-.53,.72),'chest'),('head',(0,-.53,.72),(0,-.76,.72),'neck'),
        ('jaw',(0,-.62,.635),(0,-.91,.615),'head'),
        ('tail_01',(0,.43,.58),(0,.66,.57),'pelvis'),('tail_02',(0,.66,.57),(0,.86,.54),'tail_01'),
        ('socket_leash',(0,-.42,.77),(0,-.42,.85),'neck')]
    joints={}
    for side,s in [('L',1),('R',-1)]:
        spec.append(('ear.'+side,(s*.13,-.55,.80),(s*.15,-.53,.95),'head'))
        for kind in ['front','hind']:
            if kind=='front':
                a=(s*.175,-.30,.56); b=(s*.175,-.32,.285); c=(s*.175,-.355,.085); d=(s*.175,-.47,.045)
                parent='chest'
            else:
                a=(s*.175,.29,.52); b=(s*.175,.13,.30); c=(s*.175,.34,.125); d=(s*.175,.24,.045)
                parent='pelvis'
            joints[(kind,side)]=(a,b,c,d)
            spec += [(kind+'_upper.'+side,a,b,parent),(kind+'_lower.'+side,b,c,kind+'_upper.'+side),(kind+'_paw.'+side,c,d,kind+'_lower.'+side)]
    rig=C.rig('SK_Dog_Shared',spec,'AD_DOG_V1')
    rig['shoulder_height_m']=.68; rig['forward']='-Y'; rig['compatible_breeds']='Rottweiler, German Shepherd'
    parts={}; slots={}
    def part(name,objs,slot,bone=None):
        if bone:
            for o in objs: C.weights(o,bone)
        o=C.join(name,objs) if len(objs)>1 else objs[0]
        o.name=name; C.bind(o,rig); o['slot']=slot
        parts[name]=o; slots.setdefault(slot,[]).append(name)
        return o
    for breed in ['Rottweiler','Shepherd']:
        rott=breed=='Rottweiler'; base='fur_black' if rott else 'fur_sable'
        verts=[]; faces=[]; ids=[]; n=10
        rings=[(.43,.14,.15,.54),(.25,.18 if rott else .155,.205,.55),(-.10,.205 if rott else .18,.22,.57),(-.34,.18,.20,.58)]
        for y,rx,rz,z in rings:
            for i in range(n):
                t=2*math.pi*i/n; verts.append((rx*math.cos(t),y,z+rz*math.sin(t)))
        faces.append(tuple(reversed(range(n)))); ids.append(0)
        for j in range(3):
            for i in range(n):
                faces.append((j*n+i,j*n+(i+1)%n,(j+1)*n+(i+1)%n,(j+1)*n+i))
                ids.append(0 if rott else (1 if math.sin(2*math.pi*(i+.5)/n)>.25 else 0))
        faces.append(tuple(3*n+i for i in range(n))); ids.append(0)
        torso=part('D_Torso_'+breed,[C.mesh('torso',verts,faces,[base,'fur_black'],ids)],'Torso')
        for v in torso.data.vertices:
            t=max(0,min(1,(.26-v.co.y)/.5))
            for bn,w in [('pelvis',1-t),('chest',t)]:
                if w>0: (torso.vertex_groups.get(bn) or torso.vertex_groups.new(name=bn)).add([v.index],w,'REPLACE')
        neck=C.limb('neck',(0,-.31,.57),(0,-.55,.70),(.17,.18),(.125,.14),base,10)
        tan=C.ico('throat',(0,-.438,.566),(.105,.08,.135),'fur_tan')
        part('D_Neck_'+breed,[neck,tan],'Neck','neck')
        objs=[C.ico('skull',(0,-.598,.735),(.177 if rott else .15,.184,.151),'fur_black' if rott else 'fur_sable',2)]
        for s in [-1,1]:
            objs += [C.ico('cheek',(s*.12,-.66,.665),(.065,.109,.088),base),
                C.ico('eye_socket',(s*.108,-.735,.779),(.044,.018,.028),'black'),
                C.ico('eye',(s*.111,-.749,.781),(.023,.008,.014),'eye'),
                C.ico('pupil',(s*.111,-.755,.782),(.008,.004,.012),'black'),
                C.limb('brow',(s*.07,-.740,.807),(s*.145,-.71,.814),.019,.022,'fur_tan',5)]
        part('D_Head_'+breed,objs,'Head','head')
        end=-.897 if rott else -.968
        muzzle=[C.limb('muzzle',(0,-.692,.688),(0,end,.674),(.112 if rott else .086,.077),(.087 if rott else .054,.056),'fur_tan',8),
            C.box('nose',(0,end-.008,.686),(.144 if rott else .103,.043,.065),'black',.012)]
        for s in [-1,1]:
            for k in range(3):
                y=-.748-k*.046
                muzzle.append(C.mesh('upper_fang',[(s*.081,y,.64),(s*.071,y-.019,.64),(s*.077,y-.009,.612)],[(0,1,2)],'white'))
        part('D_Muzzle_'+breed,muzzle,'Muzzle','head')
        lower=[C.limb('jaw',(0,-.675,.599),(0,end+.018,.602),(.091,.022),(.067,.019),'fur_black',8),C.box('tongue',(0,-.80,.624),(.045,.10,.008),'scar',.003)]
        part('D_Jaw_'+breed,lower,'Jaw','jaw')
        ears=[]
        for side,s in [('L',1),('R',-1)]:
            if rott:
                vs=[(s*.085,-.56,.844),(s*.19,-.515,.827),(s*.185,-.672,.755),(s*.09,-.585,.818)]
            else:
                vs=[(s*.079,-.59,.828),(s*.19,-.53,.826),(s*.151,-.515,1.012),(s*.118,-.565,.839)]
            ear=C.mesh('ear',vs,[(0,1,2),(2,1,3),(0,2,3)],[base,'leather'],[0,0,1]); C.weights(ear,'ear.'+side); ears.append(ear)
        part('D_Ears_'+breed,ears,'Ears')
        t1=C.limb('tail_base',(0,.40,.59),(0,.66,.57),.055 if rott else .072,.041,base)
        t2=C.limb('tail_tip',(0,.66,.57),(0,.91,.53),.043,.012,base)
        C.weights(t1,'tail_01'); C.weights(t2,'tail_02'); part('D_Tail_'+breed,[t1,t2],'Tail')
        for kind in ['front','hind']:
            for side,s in [('L',1),('R',-1)]:
                a,b,c,d=joints[(kind,side)]
                radius=(.079 if kind=='front' else .094)*(1 if rott else .88)
                part('D_'+kind.title()+'Upper_'+breed+'_'+side,[C.limb('upper',a,b,radius,.049,base)],kind.title()+'Upper.'+side,kind+'_upper.'+side)
                part('D_'+kind.title()+'Lower_'+breed+'_'+side,[C.limb('lower',b,c,.044,.030,'fur_tan')],kind.title()+'Lower.'+side,kind+'_lower.'+side)
                center=(d[0],d[1]+.02,.05)
                objs=[C.box('paw',center,(.086,.14,.083),'fur_tan',.018)]
                for k in [-1,0,1]: objs.append(C.box('claw',(d[0]+k*.023,d[1]-.052,.033),(.012,.031,.014),'black',.003))
                part('D_'+kind.title()+'Paw_'+breed+'_'+side,objs,kind.title()+'Paw.'+side,kind+'_paw.'+side)
    collar=[C.limb('collar',(0,-.405,.637),(0,-.452,.66),(.181,.185),(.173,.178),'leather',12),C.box('collar_buckle',(.16,-.43,.67),(.027,.069,.061),'steel',.005)]
    part('D_Accessory_Collar',collar,'Collar','neck')
    harness=[]
    for y,z in [(-.18,.59),(.1,.56)]:
        harness.append(C.limb('strap',(0,y-.024,z),(0,y+.024,z),(.213,.234),(.213,.234),'canvas',12))
    harness += [C.box('top_strap',(0,-.035,.803),(.071,.37,.024),'canvas',.008),C.box('handle',(0,-.05,.837),(.10,.16,.025),'leather',.007)]
    part('D_Accessory_Harness',harness,'Harness','chest')
    presets={}
    for breed in ['Rottweiler','Shepherd']:
        keys=['D_'+slot+'_'+breed for slot in ['Torso','Neck','Head','Muzzle','Jaw','Ears','Tail']]
        keys += ['D_'+kind+segment+'_'+breed+'_'+side for kind in ['Front','Hind'] for segment in ['Upper','Lower','Paw'] for side in ['L','R']]
        keys+=['D_Accessory_Collar','D_Accessory_Harness']
        presets['D_'+breed]=keys
    for name,o in parts.items(): C.export(name,[rig,o],'Dogs/Parts',extra={'slot':o['slot'],'skeleton_id':'AD_DOG_V1'})
    actions=[]
    def make(name,n,func,loop=False): actions.append(C.action(rig,name,n,func,loop))
    make('D_ReferencePose',2,lambda t,f:None)
    make('D_TurnBase',2,lambda t,f:None)
    def idle(t,f):
        C.rotate(rig.pose.bones['head'],(.018*math.sin(t*2*math.pi),0,.025*math.sin(t*2*math.pi)))
        C.rotate(rig.pose.bones['tail_01'],(0,0,.12*math.sin(t*2*math.pi)))
        C.rotate(rig.pose.bones['tail_02'],(0,0,.14*math.sin(t*2*math.pi+.4)))
        C.translate(rig.pose.bones['chest'],(0,0,.004*math.sin(t*2*math.pi)))
    make('D_Idle',61,idle,True)
    def gait(t,run=False,mix=None):
        p=t*2*math.pi; k=(1 if run else 0) if mix is None else mix
        for kind in ['front','hind']:
            for side,s in [('L',1),('R',-1)]:
                walkphase=(0 if (kind=='front')==(side=='L') else math.pi)
                runphase=(0 if kind=='front' else math.pi*.83)+(0 if side=='L' else .42)
                phase=walkphase*(1-k)+runphase*k
                w=math.sin(p+phase); amp=.35+.50*k
                C.rotate(rig.pose.bones[kind+'_upper.'+side],(amp*w,0,0))
                C.rotate(rig.pose.bones[kind+'_lower.'+side],(-(.55+.65*k)*max(0,-w),0,0))
                C.rotate(rig.pose.bones[kind+'_paw.'+side],(.20*w,0,0))
        C.rotate(rig.pose.bones['spine'],(.07*k*math.sin(p),0,0))
        C.translate(rig.pose.bones['pelvis'],(0,0,.012*(1-math.cos(2*p))+.035*k*(1+math.cos(p))))
        C.rotate(rig.pose.bones['head'],(-.035*math.sin(p),0,0))
        C.rotate(rig.pose.bones['tail_01'],(.09*k,0,.06*math.sin(p)))
    make('D_Walk',31,lambda t,f:gait(t),True)
    make('D_Run',19,lambda t,f:gait(t,True),True)
    make('D_WalkToRun',25,lambda t,f:gait(t,mix=t*t*(3-2*t)))
    make('D_RunToWalk',25,lambda t,f:gait(t,mix=1-t*t*(3-2*t)))
    for label,s in [('Left',1),('Right',-1)]:
        def turn(t,f,s=s):
            gait(t)
            C.rotate(rig.pose.bones['root'],(0,0,s*math.pi*.5*t*t*(3-2*t)))
            C.rotate(rig.pose.bones['neck'],(0,0,s*.22*math.sin(math.pi*t)))
        make('D_Turn'+label,25,turn)
    def attack(t,f):
        v=math.sin(math.pi*t)**2
        C.translate(rig.pose.bones['pelvis'],(0,-.15*v,.09*v))
        C.rotate(rig.pose.bones['chest'],(.18*v,0,0))
        C.rotate(rig.pose.bones['head'],(-.12*v,0,0))
        C.rotate(rig.pose.bones['jaw'],(.65*math.sin(math.pi*t),0,0))
        for side in ['L','R']:
            C.rotate(rig.pose.bones['front_upper.'+side],(-.75*v,0,0))
            C.rotate(rig.pose.bones['front_lower.'+side],(.45*v,0,0))
        for side,s in [('L',1),('R',-1)]: C.rotate(rig.pose.bones['ear.'+side],(.25*v,0,-s*.16*v))
    make('D_Attack',25,attack)
    def jump(t,f):
        if t<.2: z=-.065*math.sin(t/.2*math.pi)
        elif t<.75: z=.40*math.sin((t-.2)/.55*math.pi)
        else: z=-.065*math.sin((t-.75)/.25*math.pi)
        C.translate(rig.pose.bones['pelvis'],(0,0,z)); lift=max(0,z)/.40
        for kind in ['front','hind']:
            for side in ['L','R']:
                C.rotate(rig.pose.bones[kind+'_upper.'+side],(-.55*lift if kind=='front' else .55*lift,0,0))
                C.rotate(rig.pose.bones[kind+'_lower.'+side],(-.65*lift,0,0))
        C.rotate(rig.pose.bones['tail_01'],(.2*lift,0,0))
    make('D_Jump',41,jump)
    make('D_JumpStart',9,lambda t,f:jump(t*.2,f))
    make('D_JumpAir',23,lambda t,f:jump(.2+t*.55,f))
    make('D_JumpLand',11,lambda t,f:jump(.75+t*.25,f))
    rig.animation_data.action=actions[2]; bpy.context.scene.frame_set(1)
    for name,keys in presets.items(): C.export(name,[rig]+[parts[k] for k in keys],'Dogs/Presets',True,{'parts':keys,'skeleton_id':'AD_DOG_V1'})
    C.hide(list(parts.values()))
    for k in presets['D_Rottweiler']: parts[k].hide_set(False); parts[k].hide_render=False
    C.save('Dogs_Modular'); C.preview('Dog_Rottweiler',(0,-.02,.48),1.7)
    C.hide(list(parts.values()))
    for k in presets['D_Shepherd']: parts[k].hide_set(False); parts[k].hide_render=False
    C.preview('Dog_Shepherd',(0,-.02,.52),1.7)
    C.write_json('Documentation/DogAssembly.json',{'skeleton':'AD_DOG_V1','slots':slots,'presets':presets,'rules':['Head/Muzzle/Jaw/Ears should use the same breed to avoid a silhouette mismatch','Torso/limbs/tail may be cross-combined on the shared skeleton','Keep part rest transforms; rebind imported duplicate skins to shared bone names','Leash attaches to socket_leash; no rope physics is included'],'actions':[a.name for a in actions]})