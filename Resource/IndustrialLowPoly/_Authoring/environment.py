import bpy, math
from mathutils import Matrix, Vector
import common as C

def build():
    C.reset()
    modules={}; props={}; animations=[]; records={}
    def register(name,objs,group='Architecture',snap=None):
        o=C.join(name,objs) if len(objs)>1 else objs[0]; o.name=name
        o['pivot']='ground-centre; wall endpoints x=-1,+1; local front=-Y'
        o['grid_m']=2.0 if group=='Architecture' else .1
        d=modules if group=='Architecture' else props; d[name]=o
        extra={'pivot':o['pivot']}
        if snap: extra['snap']=snap
        C.export(name,[o],group,extra=extra)
        return o
    def decorate(objs,wide=2):
        objs.append(C.box('footing',(0,0,.09),(wide,.245,.18),'concrete',.008))
        objs.append(C.box('top_band',(0,0,2.71),(wide,.225,.18),'concrete',.008))
        return objs
    register('A_Wall_Concrete_2m',decorate([C.box('wall',(0,0,1.4),(2,.2,2.8),'concrete',.012)]))
    register('A_Wall_Plaster_2m',decorate([C.box('wall',(0,0,1.4),(2,.2,2.8),'plaster',.012),C.mesh('peeling_patch',[(-.94,-.103,.2),(-.29,-.103,.2),(-.35,-.103,.74),(-.65,-.103,.85),(-.91,-.103,.61)],[(0,1,2,3,4)],'brick')]))
    register('A_Wall_Brick_2m',decorate([C.box('wall',(0,0,1.4),(2,.2,2.8),'brick',.008)]))
    objs=[]
    for x in [-.755,.755]: objs.append(C.box('pier',(x,0,1.4),(.49,.2,2.8),'plaster',.006))
    objs += [C.box('sill_wall',(0,0,.5),(1.02,.2,1),'plaster'),C.box('lintel',(0,0,2.4),(1.02,.2,.8),'plaster'),C.box('sill',(0,-.035,.99),(1.13,.31,.08),'concrete',.01)]
    register('A_Wall_Window_2m',objs,snap={'opening_m':[1.02,.2,1.0],'opening_bottom_m':1.0})
    objs=[C.box('left',(-.745,0,1.4),(.51,.2,2.8),'plaster'),C.box('right',(.745,0,1.4),(.51,.2,2.8),'plaster'),C.box('lintel',(0,0,2.475),(.98,.2,.65),'plaster')]
    register('A_Wall_Door_2m',objs,snap={'opening_m':[.98,.2,2.15]})
    register('A_Column_Corner',[C.box('column',(0,0,1.4),(.24,.24,2.8),'concrete',.012),C.box('cap',(0,0,2.75),(.30,.30,.10),'concrete',.008)])
    register('A_Floor_Concrete_2x2',[C.box('slab',(0,0,-.075),(2,2,.15),'concrete',.008)])
    register('A_Floor_Wood_2x2',[C.box('joist',(0,0,-.09),(2,2,.18),'wood')]+[C.box('plank',(-.9+i*.2,0,-.015),(.192,2,.03),'wood',.004) for i in range(10)])
    roof=[]
    for i in range(16):
        x=-.9375+i*.125
        roof.append(C.box('sheet_rib',(x,0,.025),(.125,2,.022),'rust'))
        roof.append(C.limb('corrugation',(x, -1,.04),(x,1,.04),.017,.017,'rust',4))
    register('A_Roof_Corrugated_2x2',roof)
    panel=C.mesh('slope',[(-1,-1,0),(1,-1,.65),(1,1,.65),(-1,1,0),(-1,-1,-.04),(1,-1,.61),(1,1,.61),(-1,1,-.04)],[(0,1,2,3),(7,6,5,4),(4,5,1,0),(1,5,6,2),(2,6,7,3),(3,7,4,0)],'rust')
    register('A_Roof_Slope_2x2',[panel]+[C.limb('rib',(-1,-1+i*.2,.025),(1,-1+i*.2,.675),.014,.014,'steel',4) for i in range(11)])
    register('A_Roof_GableEnd_2m',[C.mesh('gable',[(-1,0,0),(1,0,0),(0,0,.65),(-1,.16,0),(1,.16,0),(0,.16,.65)],[(0,1,2),(5,4,3),(0,3,4,1),(1,4,5,2),(2,5,3,0)],'plaster')])
    register('A_Roof_Ridge_2m',[C.limb('ridge',(0,-1,0),(0,1,0),.065,.065,'steel',4)])
    register('A_Foundation_2x2',[C.box('foundation',(0,0,-.2),(2,2,.4),'concrete',.02)])
    register('A_Fence_Metal_2m',[C.box('post',(-1,0,.8),(.065,.065,1.6),'rust'),C.box('post',(1,0,.8),(.065,.065,1.6),'rust')]+[C.box('rail',(0,0,z),(2,.04,.04),'steel') for z in [.25,1.4]]+[C.box('bar',(-.9+i*.15,0,.82),(.025,.025,1.15),'steel') for i in range(13)])
    register('A_Fence_Board_2m',[C.box('rail',(0,.06,z),(2,.08,.10),'wood') for z in [.35,1.25]]+[C.box('board',(-.9+i*.2,0,.78),(.185,.04,1.56),'wood',.008) for i in range(10)])
    register('A_Pipe_Drain_2p8m',[C.limb('pipe',(.0,-.03,.12),(0,-.03,2.8),.045,.045,'rust',8)]+[C.box('bracket',(0,.005,z),(.14,.10,.03),'steel') for z in [.3,1.5,2.6]])
    stairs=[]
    for i in range(14):
        h=(i+1)*.2; stairs.append(C.box('step',(0,i*.22+.11,h/2),(1,.22,h),'concrete',.006))
    for s in [-1,1]:
        stairs.append(C.limb('handrail',(s*.49,.1,.95),(s*.49,3.0,3.58),.023,.023,'rust'))
        for i in [0,6,13]: stairs.append(C.limb('rail_post',(s*.49,i*.22+.11,(i+1)*.2),(s*.49,i*.22+.11,(i+1)*.2+.8),.018,.018,'steel'))
    register('A_Stairs_2p8m',stairs,snap={'rise_m':2.8,'run_m':3.08,'width_m':1.0})
    register('A_Road_Asphalt_2x2',[C.box('road',(0,0,-.06),(2,2,.12),'asphalt')])
    register('A_Curb_2m',[C.box('curb',(0,0,.1),(2,.25,.2),'concrete',.02)])
    # Hinged objects have their own small skeletons; fixed surroundings remain static meshes.
    animated=[]
    def mechanism(name,static,moving,pivot,tail,action_name,degrees=0,axis=2,translation=None,group='Architecture'):
        rig=C.rig('SK_'+name,[('root',(0,0,0),(0,0,.15),None),('hinge',pivot,tail,'root')],'AD_'+name+'_V1')
        for o in static: C.weights(o,'root'); C.bind(o,rig)
        for o in moving: C.weights(o,'hinge'); C.bind(o,rig)
        def pose(t,f):
            if translation: C.translate(rig.pose.bones['hinge'],tuple(v*t*t*(3-2*t) for v in translation))
            else:
                xyz=[0,0,0]; xyz[axis]=math.radians(degrees)*t*t*(3-2*t); C.rotate(rig.pose.bones['hinge'],xyz)
        act=C.action(rig,action_name,31,pose); rig.animation_data.action=act; bpy.context.scene.frame_set(1)
        obs=[rig]+static+moving
        C.export(name,obs,group,True,{'mechanism':action_name,'reverse_action_for_close':True,'skeleton_id':rig['skeleton_id']})
        animated.extend(obs); animations.append({'id':name,'action':action_name,'close':'play action backwards','seconds':1.0})
        return obs
    door_static=[C.box('jamb_L',(-.465,0,1.075),(.05,.18,2.15),'steel'),C.box('jamb_R',(.465,0,1.075),(.05,.18,2.15),'steel'),C.box('header',(0,0,2.125),(.98,.18,.05),'steel')]
    door_moving=[C.box('door',(0,0,1.055),(.88,.07,2.08),'rust',.012),C.box('handle',(.31,-.066,1.05),(.10,.055,.025),'steel',.004),C.box('view_slot',(0,-.038,1.62),(.30,.015,.12),'black')]
    doorobs=mechanism('A_Door_Steel',door_static,door_moving,(-.44,0,0),(-.44,0,.20),'A_Door_Open',100)
    win_static=[C.box('frame',(x,0,1.5),(.045,.15,1),'steel') for x in [-.485,.485]]+[C.box('frame',(0,0,z),(1,.15,.045),'steel') for z in [1.02,1.98]]
    win_moving=[C.box('glass',(0,0,1.5),(.90,.018,.90),'glass'),C.box('mullion',(0,-.015,1.5),(.03,.04,.94),'steel')]
    winobs=mechanism('A_Window_Hinged',win_static,win_moving,(-.45,0,1.05),(-.45,0,1.25),'A_Window_Open',65)
    gateobs=mechanism('A_Gate_Sliding',[C.box('post',(-1.08,0,1),(.12,.16,2),'concrete'),C.box('post',(1.08,0,1),(.12,.16,2),'concrete')],[C.box('gate',(0,0,.9),(2,.08,1.8),'rust',.01)],(0,0,0),(0,0,.2),'A_Gate_Open',translation=(2,0,0))
    C.hide(animated)
    # Props: scales are real metres; static origins stay on the floor.
    register('P_Table_Wood',[C.box('top',(0,0,.76),(1.25,.75,.07),'wood',.015)]+[C.box('leg',(x,y,.36),(.07,.07,.72),'wood',.005) for x in [-.53,.53] for y in [-.28,.28]],'Props')
    register('P_Chair_Metal',[C.box('seat',(0,0,.46),(.43,.43,.055),'wood',.01),C.box('back',(0,.18,.74),(.43,.045,.44),'wood',.012)]+[C.box('leg',(x,y,.23),(.035,.035,.46),'steel') for x in [-.17,.17] for y in [-.17,.17]],'Props')
    register('P_Bed_Industrial',[C.box('frame',(0,0,.29),(.9,2,.10),'steel',.01),C.box('mattress',(0,0,.43),(.88,1.96,.20),'canvas',.04),C.box('pillow',(0,.66,.565),(.53,.37,.10),'plaster',.035),C.box('blanket',(0,-.27,.545),(.90,1.20,.032),'cloth_blue',.012)]+[C.box('leg',(x,y,.15),(.045,.045,.3),'steel') for x in [-.4,.4] for y in [-.88,.88]],'Props')
    register('P_Shelf_Open',[C.box('shelf',(0,0,z),(.9,.38,.045),'wood',.006) for z in [.12,.65,1.18,1.71]]+[C.box('upright',(x,y,.87),(.04,.04,1.74),'steel') for x in [-.43,.43] for y in [-.16,.16]],'Props')
    register('P_Crate_Wood',[C.box('core',(0,0,.30),(.59,.47,.59),'wood',.008)]+[C.box('band',(x,0,.30),(.05,.49,.60),'steel') for x in [-.21,.21]],'Props')
    register('P_Pallet',[C.box('runner',(x,0,.06),(.12,.80,.12),'wood') for x in [-.44,0,.44]]+[C.box('board',(0,-.35+i*.175,.145),(1,.14,.05),'wood',.003) for i in range(5)],'Props')
    register('P_Barrel_Rusted',[C.ringmesh('barrel',[((0,0,0),.27,.27),((0,0,.12),.30,.30),((0,0,.73),.30,.30),((0,0,.85),.27,.27)],'rust',12)]+[C.ringmesh('hoop',[((0,0,z),.307,.307),((0,0,z+.025),.307,.307)],'steel',12) for z in [.17,.63]],'Props')
    register('P_Bucket',[C.ringmesh('bucket',[((0,0,0),.115,.115),((0,0,.28),.16,.16),((0,0,.285),.145,.145),((0,0,.025),.105,.105)],'steel',10),C.limb('handle_L',(-.15,0,.23),(-.11,0,.42),.009,.009,'rust'),C.limb('handle_R',(.15,0,.23),(.11,0,.42),.009,.009,'rust'),C.limb('handle_top',(-.11,0,.42),(.11,0,.42),.009,.009,'rust')],'Props')
    register('P_Shared_Bowl',[C.ringmesh('bowl',[((0,0,0),.1,.1),((0,0,.07),.18,.18),((0,0,.075),.17,.17),((0,0,.015),.09,.09)],'steel',12)],'Props')
    register('P_Pot_Cooking',[C.ringmesh('pot',[((0,0,0),.15,.15),((0,0,.20),.17,.17),((0,0,.205),.15,.15),((0,0,.025),.13,.13)],'steel',12),C.box('handle_L',(-.2,0,.16),(.11,.055,.045),'black',.01),C.box('handle_R',(.2,0,.16),(.11,.055,.045),'black',.01)],'Props')
    register('P_Cup',[C.ringmesh('cup',[((0,0,0),.038,.038),((0,0,.10),.046,.046),((0,0,.104),.041,.041),((0,0,.01),.033,.033)],'plaster',10),C.limb('handle',(.04,0,.027),(.067,0,.07),.014,.014,'plaster')],'Props')
    register('P_Bottle',[C.ringmesh('bottle',[((0,0,0),.035,.035),((0,0,.18),.035,.035),((0,0,.22),.015,.015),((0,0,.28),.015,.015)],'glass',10),C.ringmesh('cap',[((0,0,.275),.017,.017),((0,0,.291),.017,.017)],'steel')],'Props')
    register('P_Lantern',[C.box('base',(0,0,.035),(.18,.15,.07),'steel',.01),C.box('glass',(0,0,.18),(.145,.115,.23),'lamp',.01),C.box('top',(0,0,.315),(.20,.17,.05),'steel',.01)]+[C.limb('guard',(x,y,.05),(x,y,.32),.008,.008,'steel') for x in [-.075,.075] for y in [-.06,.06]],'Props')
    register('P_Streetlight',[C.limb('pole',(0,0,0),(0,0,3.4),.055,.04,'steel'),C.limb('arm',(0,0,3.4),(0,-.55,3.4),.035,.035,'steel'),C.box('lamp',(0,-.58,3.36),(.28,.40,.12),'steel',.03),C.box('light',(0,-.58,3.29),(.22,.33,.02),'lamp')],'Props')
    register('P_Shovel',[C.limb('shaft',(0,0,.18),(0,0,1.15),.018,.018,'wood'),C.mesh('blade',[(-.12,0,.0),(.12,0,0),(.14,0,.24),(-.14,0,.24),(0,-.045,.1)],[(0,1,4),(1,2,4),(2,3,4),(3,0,4)],'steel'),C.box('grip',(0,0,1.17),(.20,.035,.035),'wood',.008)],'Props')
    register('P_Hammer',[C.limb('handle',(0,0,0),(0,0,.36),.017,.024,'wood'),C.box('head',(0,0,.37),(.18,.055,.065),'steel',.008)],'Props')
    register('P_Broom',[C.limb('handle',(0,0,.10),(0,0,1.25),.015,.015,'wood'),C.box('brush',(0,0,.065),(.32,.09,.13),'rope',.012)],'Props')
    register('P_Sandbag',[C.ico('sack',(0,0,.12),(.42,.22,.16),'canvas',2)],'Props')
    register('P_TrashBag',[C.ico('bag',(0,0,.24),(.23,.21,.31),'black',1),C.limb('tie',(0,0,.48),(0,0,.57),.05,.018,'black')],'Props')
    register('P_ConcreteBarrier',[C.mesh('barrier',[(-1,-.3,0),(1,-.3,0),(1,.3,0),(-1,.3,0),(-1,-.12,.8),(1,-.12,.8),(1,.12,.8),(-1,.12,.8)],[(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7),(4,5,6,7),(3,2,1,0)],'concrete')],'Props')
    # Openable household assets.
    cabstatic=[C.box('body',(0,.03,.48),(.7,.45,.96),'wood',.015)]
    cabmoving=[C.box('door',(0,-.21,.49),(.67,.035,.89),'wood',.008),C.box('knob',(.24,-.247,.56),(.028,.03,.028),'steel')]
    # Replace solid cabinet centre with a genuinely open interior.
    bpy.data.objects.remove(cabstatic[0],do_unlink=True)
    cabstatic=[C.box('side',(x,0,.48),(.04,.45,.96),'wood') for x in [-.33,.33]]+[C.box('panel',(0,0,z),(.66,.45,.04),'wood') for z in [.02,.48,.94]]+[C.box('back',(0,.21,.48),(.66,.03,.92),'wood')]
    cabobs=mechanism('P_Cabinet',cabstatic,cabmoving,(-.32,-.21,0),(-.32,-.21,.2),'P_Cabinet_Open',110,group='Props')
    lockerstatic=[C.box('side',(x,0,.9),(.035,.44,1.8),'steel') for x in [-.29,.29]]+[C.box('panel',(0,0,z),(.58,.44,.035),'steel') for z in [.02,.90,1.78]]+[C.box('back',(0,.205,.9),(.58,.03,1.76),'steel')]
    lockermoving=[C.box('door',(0,-.217,.9),(.55,.035,1.74),'rust',.008),C.box('handle',(.18,-.25,.94),(.035,.03,.11),'steel',.004)]+[C.box('vent',(0,-.239,1.45+i*.035),(.26,.005,.01),'black') for i in range(4)]
    lockerobs=mechanism('P_Locker',lockerstatic,lockermoving,(-.27,-.217,0),(-.27,-.217,.2),'P_Locker_Open',105,group='Props')
    C.hide(animated)
    C.hide(list(modules.values())+list(props.values()))
    # The assembly examples are composed of unmerged module instances with local origins preserved.
    prefabs=[]
    def instance(src,name,loc,rz=0):
        o=src.copy(); o.data=src.data; bpy.context.collection.objects.link(o); o.name=name
        o.hide_set(False); o.hide_render=False; o.location=loc; o.rotation_euler.z=rz
        return o
    for name,nx,ny,offset in [('A_House_Rowhouse',2,2,(-5,0,0)),('A_House_GuardBooth',1,1,(0,0,0)),('A_House_WorkerShack',1,2,(4,0,0))]:
        obs=[]
        for ix in range(nx):
            for iy in range(ny):
                x=(ix-(nx-1)/2)*2; y=(iy-(ny-1)/2)*2
                obs.append(instance(modules['A_Floor_Concrete_2x2'],'floor',(x,y,0)))
                obs.append(instance(modules['A_Roof_Corrugated_2x2'],'roof',(x,y,2.8)))
        for ix in range(nx):
            x=(ix-(nx-1)/2)*2
            obs.append(instance(modules['A_Wall_Door_2m' if ix==0 else 'A_Wall_Window_2m'],'front',(x,-ny,0)))
            obs.append(instance(modules['A_Wall_Window_2m'],'rear',(x,ny,0),math.pi))
        for iy in range(ny):
            y=(iy-(ny-1)/2)*2
            obs.append(instance(modules['A_Wall_Plaster_2m'],'left',(-nx,y,0),-math.pi/2))
            obs.append(instance(modules['A_Wall_Window_2m'],'right',(nx,y,0),math.pi/2))
        for s in [-1,1]:
            for t in [-1,1]: obs.append(instance(modules['A_Column_Corner'],'corner',(s*nx,t*ny,0)))
        # Static closed infills in the example; animated standalone doors/windows are separately supplied.
        for o in door_static+door_moving:
            ob=instance(o,'closed_door',(-(nx-1),-ny,0)); ob.parent=None; ob.modifiers.clear(); obs.append(ob)
        window_positions=[]
        for ix in range(nx):
            x=(ix-(nx-1)/2)*2
            window_positions.append(((x,ny,0),math.pi))
            if ix>0: window_positions.append(((x,-ny,0),0))
        for iy in range(ny):
            y=(iy-(ny-1)/2)*2
            window_positions.append(((nx,y,0),math.pi/2))
        for pos,angle in window_positions:
            for o in win_static+win_moving:
                ob=instance(o,'closed_window',pos,angle); ob.parent=None; ob.modifiers.clear(); obs.append(ob)
        for o in obs: o['prefab']=name
        C.export(name,obs,'Architecture',extra={'footprint_m':[nx*2,ny*2],'module_instances':len(obs),'door_in_prefab':'static closed example; use A_Door_Steel for animation'})
        for o in obs: o.location+=Vector(offset)
        prefabs.extend(obs)
    bpy.context.scene.frame_set(1)
    C.save('Architecture_And_Props')
    C.preview('Modular_Housing',(-1,0,1.2),14)
    C.hide(prefabs)
    # A labelled catalogue grid in native file is convenient for browsing props.
    for i,o in enumerate(props.values()):
        o.hide_set(False); o.hide_render=False; o.location=((i%5)*1.7,(i//5)*2.3,0)
    C.preview('Household_Props',(3.2,3.5,.7),11)
    C.write_json('Documentation/EnvironmentAssembly.json',{'grid_m':2.0,'storey_height_m':2.8,'wall_thickness_m':.2,'wall_origin':'ground centre; endpoints x +-1; front -Y','floor_origin':'top at z=0; slab below ground','roof_origin':'panel eave at z=0; place at z=2.8','snap':'translate wall endpoints by exact 2m; rotate around Z in multiples of 90 degrees; add corner columns; use native object transforms for prefab parts','mechanisms':animations,'modules':list(modules),'props':list(props),'prefabs':['A_House_Rowhouse','A_House_GuardBooth','A_House_WorkerShack'],'note':'Static objects intentionally have no locomotion skeleton. Door/window/gate/cabinet/locker supply hinge skeletons. Prefabs preserve module nodes; standalone animated infills may replace closed examples.'})
