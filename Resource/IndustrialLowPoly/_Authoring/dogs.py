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
    rig['shoulder_height_m']=.77; rig['forward']='-Y'; rig['compatible_breeds']='Rottweiler, German Shepherd'
    parts={}; slots={}
    def part(name,objs,slot,bone=None):
        if bone:
            for o in objs: C.weights(o,bone)
        o=C.join(name,objs) if len(objs)>1 else objs[0]
        o.name=name; C.bind(o,rig); o['slot']=slot
        parts[name]=o; slots.setdefault(slot,[]).append(name)
        return o
    import dog_shapes
    presets=dog_shapes.build(part,rig,joints)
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
                w=math.sin(p+phase); amp=.29+.36*k
                C.rotate(rig.pose.bones[kind+'_upper.'+side],(amp*w,0,0))
                C.rotate(rig.pose.bones[kind+'_lower.'+side],(-(.40+.45*k)*max(0,-w),0,0))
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
        C.rotate(rig.pose.bones['jaw'],(.38*math.sin(math.pi*t),0,0))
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