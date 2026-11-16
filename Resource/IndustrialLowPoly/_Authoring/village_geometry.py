import bpy, math
from mathutils import Vector
import common as C
CACHE={}

def colour(key,rgb,rough=.88):
    m=bpy.data.materials.new('MAT_'+key); m.use_nodes=True
    m.diffuse_color=(*rgb,1); bs=m.node_tree.nodes.get('Principled BSDF')
    bs.inputs['Base Color'].default_value=(*rgb,1); bs.inputs['Roughness'].default_value=rough
    C.M[key]=m

def init():
    colour('district_blue',(.24,.34,.39)); colour('district_ochre',(.53,.41,.25))
    colour('district_sage',(.38,.44,.33)); colour('district_burgundy',(.37,.24,.23))
    colour('medical_teal',(.25,.47,.47)); colour('sign_cream',(.75,.73,.65))
    colour('washed_white',(.68,.69,.64)); colour('produce_green',(.31,.40,.22))

THEMES={
    'Sinhang':('plaster','concrete','district_blue','rust'),
    'Ironworks':('brick','concrete','rust','steel'),
    'Market':('plaster','concrete','district_ochre','steel'),
    'Harbor':('concrete','steel','district_blue','rust'),
    'Highland':('plaster','wood','district_sage','wood')}

def wall(kind,base,accent,height=2.8):
    key=(kind,base,accent,height)
    if key in CACHE: return CACHE[key]
    obs=[]
    if kind=='solid': obs=[C.box('panel',(0,0,height/2),(2,.20,height),base,.01)]
    elif kind=='door':
        obs=[C.box('jamb',(x,0,height/2),(.50,.2,height),base,.005) for x in [-.75,.75]]
        obs += [C.box('header',(0,0,(2.18+height)/2),(1,.2,height-2.18),base),C.box('leaf',(0,-.04,1.05),(.90,.06,2.10),accent,.012),C.box('handle',(.30,-.09,1.05),(.11,.045,.022),'steel',.004)]
        for x in [-.477,.477]: obs.append(C.box('door_frame',(x,-.05,1.08),(.035,.13,2.16),'steel'))
    elif kind=='garage':
        obs=[C.box('edge',(x,0,height/2),(.12,.22,height),'steel') for x in [-.94,.94]]
        obs += [C.box('header',(0,0,(height+2.42)/2),(1.76,.2,height-2.42),base),C.box('roller',(0,-.055,1.20),(1.75,.06,2.38),accent)]
        obs += [C.box('rib',(0,-.092,z),(1.76,.016,.018),'steel') for z in [.28,.56,.84,1.12,1.4,1.68,1.96,2.24]]
    else:
        bottom=.48 if kind=='shop' else .96; top=2.29 if kind=='shop' else min(height-.44,2.14)
        width=1.62 if kind=='shop' else 1.23
        obs += [C.box('pier',(x,0,height/2),((2-width)/2,.20,height),base) for x in [-(2+width)/4,(2+width)/4]]
        obs += [C.box('lower',(0,0,bottom/2),(width,.20,bottom),base),C.box('upper',(0,0,(height+top)/2),(width,.20,height-top),base),C.box('glass',(0,-.025,(bottom+top)/2),(width-.06,.025,top-bottom-.06),'glass')]
        obs += [C.box('frame',(x,-.073,(bottom+top)/2),(.036,.09,top-bottom+.04),accent) for x in [-width/2,0,width/2]]
        obs += [C.box('frame',(0,-.073,z),(width+.06,.09,.045),accent) for z in [bottom,top]]
        obs.append(C.box('sill',(0,-.08,bottom-.025),(width+.13,.29,.07),'concrete',.009))
    obs += [C.box('base_trim',(0,0,.10),(2,.24,.20),'concrete',.008),C.box('eave_trim',(0,0,height-.06),(2,.23,.12),accent,.006)]
    obj=C.join('TMP_Wall_'+str(len(CACHE)),obs); C.hide([obj]); CACHE[key]=obj
    return obj

def copy(src,name,root,loc=(0,0,0),rz=0):
    o=src.copy(); o.data=src.data; bpy.context.collection.objects.link(o); o.name=name
    o.parent=root; o.location=loc; o.rotation_euler=(0,0,rz); o.hide_set(False); o.hide_render=False
    return o

def sign(text,loc,width):
    board=C.box('sign_board',(loc[0],loc[1]+.065,loc[2]),(width,.085,.38),'steel',.018)
    curve=bpy.data.curves.new('Sign_'+text,'FONT'); curve.body=text; curve.align_x='CENTER'; curve.align_y='CENTER'; curve.size=.25; curve.extrude=.001
    o=bpy.data.objects.new('Sign_'+text,curve); bpy.context.collection.objects.link(o)
    o.location=loc; o.rotation_euler=(math.pi/2,0,0)
    bpy.context.view_layer.update(); scale=min(1,(width-.16)/max(o.dimensions.x,.01)); o.scale=(scale,scale,scale)
    bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); bpy.context.view_layer.objects.active=o
    bpy.ops.object.convert(target='MESH'); o=bpy.context.object; o.data.materials.append(C.M['sign_cream']); C.uv_project(o)
    return [board,o]

def canopy(w,d,z,accent):
    obs=[]; strips=max(2,int(w/.5))
    for i in range(strips):
        x=-w/2+i*w/strips
        obs.append(C.mesh('awning',[(x,-d/2-.1,z),(x+w/strips,-d/2-.1,z),(x+w/strips,-d/2-1.25,z-.28),(x,-d/2-1.25,z-.28)],[(0,1,2,3)],accent if i%2 else 'canvas'))
    for x in [-w/2+.08,w/2-.08]: obs.append(C.limb('awning_post',(x,-d/2-1.21,0),(x,-d/2-1.21,z-.28),.025,.025,'steel',8))
    return obs

def cross(x,y,z,mat='medical_teal'):
    return [C.box('medical_cross',(x,y,z),(.16,.07,.57),mat,.008),C.box('medical_cross',(x,y,z),(.57,.07,.16),mat,.008)]

def torus(name,center,major,minor,mat,vertical=False):
    verts=[]; faces=[]
    for i in range(16):
        a=i*math.tau/16
        for j in range(6):
            b=j*math.tau/6; r=major+minor*math.cos(b)
            p=(r*math.cos(a),r*math.sin(a),minor*math.sin(b))
            if vertical: p=(p[0],p[2],p[1])
            verts.append(tuple(Vector(p)+Vector(center)))
    for i in range(16):
        for j in range(6): faces.append((i*6+j,((i+1)%16)*6+j,((i+1)%16)*6+(j+1)%6,i*6+(j+1)%6))
    return C.mesh(name,verts,faces,mat)

def create(name,label,theme,w=10,d=8,floors=1,feature='plain',roof='flat'):
    base,trim,accent,roofmat=THEMES[theme]; h=2.8*floors
    root=bpy.data.objects.new(name,None); bpy.context.collection.objects.link(root)
    root['prefab']=name; root['district']=theme; root['game_building_label']=label; root['grid_m']=2.0
    obs=[]
    obs.append(C.box('foundation',(0,0,-.11),(w,d,.22),'concrete',.025))
    obs.append(C.box('floor',(0,0,.01),(w-.15,d-.15,.035),'concrete'))
    for storey in range(floors):
        for i in range(int(w/2)):
            x=-w/2+1+i*2
            ground=storey==0; door=i==int(w/2)//2 and ground
            garage=ground and feature in ('foundry','machine','warehouse','repair','cold','cargo') and abs(x)<=2
            kind='door' if door and not garage else ('garage' if garage else ('shop' if ground and theme=='Market' else 'window'))
            obs.append(copy(wall(kind,base,accent),name+'_Front_'+str(storey)+'_'+str(i),root,(x,-d/2,storey*2.8)))
            obs.append(copy(wall('window',base,accent),name+'_Rear_'+str(storey)+'_'+str(i),root,(x,d/2,storey*2.8),math.pi))
        for j in range(int(d/2)):
            y=-d/2+1+j*2
            for side in [-1,1]: obs.append(copy(wall('window' if j%2 else 'solid',base,accent),name+'_Side',root,(side*w/2,y,storey*2.8),side*math.pi/2))
    for x in [-w/2,w/2]:
        for y in [-d/2,d/2]: obs.append(C.box('corner',(x,y,h/2),(.22,.22,h),trim,.008))
    if roof=='gable':
        rise=1.1 if theme=='Highland' else .8; ex=w/2+.18; ey=d/2+.18
        obs.append(C.mesh('gable_roof',[(-ex,-ey,h),(0,-ey,h+rise),(ex,-ey,h),(-ex,ey,h),(0,ey,h+rise),(ex,ey,h)],[(0,3,4,1),(1,4,5,2),(0,1,2),(5,4,3)],roofmat))
        obs += [C.limb('ridge',(0,-ey,h+rise+.025),(0,ey,h+rise+.025),.035,.035,'steel',6)]
        for y in [-d/2,d/2]: obs.append(C.mesh('gable_end',[(-w/2,y,h),(w/2,y,h),(0,y,h+rise)],[(0,1,2)],base))
    else:
        obs.append(C.box('roof',(0,0,h+.035),(w+.2,d+.2,.07),roofmat))
        for y in [-d/2,d/2]: obs.append(C.box('parapet',(0,y,h+.20),(w+.2,.18,.36),trim,.009))
        for x in [-w/2,w/2]: obs.append(C.box('parapet',(x,0,h+.20),(.18,d,.36),trim,.009))
    obs+=sign(label,(0,-d/2-.155,2.48),min(w-1,6.2))
    # Building-specific silhouettes and street furniture make roles readable at distance.
    if feature in ('foundry','mill','bakery'):
        x=w*.31; y=d*.2; height=2.6 if feature!='bakery' else 1.3
        obs += [C.limb('chimney',(x,y,h),(x,y,h+height),.31,.27,'brick',10),C.limb('chimney_cap',(x,y,h+height),(x,y,h+height+.09),.35,.35,'concrete',10)]
        if feature=='foundry': obs += [C.limb('exhaust',(x+.8,y,h),(x+.8,y,h+1.9),.16,.16,'steel',10)]
    if feature in ('machine','repair','workshop','mill'):
        obs += [C.box('workbench',(-w/2-1,0,.83),(1.3,2.2,.12),'wood',.01),C.box('tool_cabinet',(-w/2-1,1.2,.75),(1.2,.8,1.5),'steel',.02)]
        for x in [-w/2-.85,-w/2-1.2]: obs.append(C.box('bench_leg',(x,-.6,.4),(.08,.08,.8),'steel'))
        if feature=='repair':
            for y in [-1.4,1.4]: obs.append(C.box('gantry_post',(-w/2-2.0,y,1.9),(.16,.16,3.8),'steel'))
            obs += [C.box('gantry',(-w/2-2,0,3.83),(.24,3.2,.24),'rust'),C.limb('chain',(-w/2-2,0,3.7),(-w/2-2,0,2.2),.017,.017,'steel')]
    if feature in ('canteen','market','grocer','cafe','pharmacy','tailor','fish','cooperative','chandler','shop','laundry','library'):
        obs+=canopy(w-.35,d,2.3,accent)
    if feature in ('market','grocer','fish','cooperative'):
        for i in range(3):
            x=-w/2+1+i*1.6; y=-d/2-1.9
            obs.append(C.box('stall',(x,y,.37),(1.32,.67,.74),'wood',.014))
            obs.append(C.box('crate',(x,y,.82),(1.25,.6,.16),'wood'))
            for j in range(5): obs.append(C.ico('produce',(x-.44+j*.22,y,.98),(.10,.15,.10),'produce_green' if feature!='fish' else 'glass',1))
    if feature in ('clinic','pharmacy'):
        obs+=cross(w/2-.7,-d/2-.14,1.82)
        obs.append(C.box('medical_sign',(w/2-.7,-d/2-.09,1.82),(.78,.055,.78),'washed_white',.015))
    if feature=='tailor':
        for i in range(3): obs.append(C.limb('cloth_roll',(-w/2-0.4,-1+i*.55,.2),(-w/2-.4,-1+i*.55,1.5),.16,.16,['canvas','cloth_blue','cloth_rust'][i],10))
    if feature in ('post','dispatch','relay','water'):
        obs.append(C.box('cabinet',(w/2+.36,-d/2+.5,.84),(.6,.55,1.68),'district_burgundy' if feature=='post' else 'steel',.025))
        obs += [C.box('slot',(w/2+.36,-d/2+.208,1.14),(.37,.018,.045),'black')]
    if feature in ('warehouse','cargo','cold','fish','chandler'):
        for i in range(3):
            x=w/2+.85; y=-d/2+1.1+i*1.15
            obs += [C.box('pallet',(x,y,.13),(1.2,.9,.26),'wood'),C.box('cargo_crate',(x,y,.68),(1.08,.84,.84),'wood',.02)]
        obs.append(C.box('loading_dock',(w/2-1.7,-d/2-.6,.15),(2.2,1.2,.3),'concrete',.02))
    if feature=='cold':
        for i in range(2): obs += [C.box('chiller',(w*.28,-d*.16+i*1.5,h+.6),(1.25,1.1,1.05),'washed_white',.04),C.ico('fan',(w*.28+.64,-d*.16+i*1.5,h+.6),(.018,.32,.32),'steel',2)]
    if feature in ('dispatch','dockoffice','union','post'):
        obs += [C.limb('antenna',(w/2-.7,d/2-.7,h),(w/2-.7,d/2-.7,h+2.1),.025,.01,'steel'),C.limb('aerial',(w/2-1.3,d/2-.7,h+1.6),(w/2-.1,d/2-.7,h+1.6),.013,.013,'steel')]
    if feature=='chandler':
        obs += [torus('rope',(w/2+.6,-d/2+.5,.10),.37,.04,'rope'),torus('life_ring',(-w/2+.55,-d/2-.16,1.4),.29,.065,'orange',True)]
    if feature in ('apartment','housing','family','trading','library') and floors>1:
        for level in range(1,floors):
            for x in [-2,2]:
                z=level*2.8
                obs += [C.box('balcony',(x,-d/2-.48,z),(2.0,.95,.12),'concrete',.01),C.box('rail',(x,-d/2-.93,z+.90),(2.0,.035,.035),'steel')]
                for k in range(6): obs.append(C.box('baluster',(x-.9+k*.36,-d/2-.93,z+.47),(.025,.025,.86),'steel'))
        if feature in ('housing','family'):
            for i in range(14): obs.append(C.box('outer_stair',(w/2+.65,-d/2+.11+i*.22,(i+1)*.1),(1.15,.22,(i+1)*.2),'concrete',.004))
    if feature in ('cooperative','family','school','hall'):
        for x in [-w/2-1.0,w/2+1.0]:
            obs += [C.box('planter',(x,1,.23),(1.2,2,.46),'wood',.015),C.box('soil',(x,1,.47),(1.12,1.92,.05),'soil')]
            for j in range(4): obs.append(C.ico('garden',(x,.35+j*.42,.65),(.27,.24,.24),'leaf',1))
    if feature in ('canteen','cafe','hall','school','library'):
        obs += [C.box('bench',(-w/2-1,-d/2,.49),(1.6,.48,.09),'wood',.014),C.box('bench_back',(-w/2-1,-d/2+.20,.8),(1.6,.06,.56),'wood',.012)]
    if feature in ('canteen','cafe','hall','school','library'):
        for x in [-w/2-1.6,-w/2-.4]:
            for y in [-d/2-.15,-d/2+.15]:obs.append(C.box('bench_leg',(x,y,.23),(.06,.06,.46),'steel'))
    if feature=='laundry':
        for x in [-w/2-1,w/2+1]: obs.append(C.limb('line_post',(x,d/2+1,0),(x,d/2+1,2.1),.03,.03,'steel'))
        obs.append(C.limb('washing_line',(-w/2-1,d/2+1,2),(w/2+1,d/2+1,2),.008,.008,'rope'))
        for i in range(5): obs.append(C.box('hanging_cloth',(-2+i,d/2+1,1.63),(.55,.012,.7),'canvas' if i%2 else 'cloth_blue'))
    if feature=='water':
        obs += [C.ringmesh('water_tank',[((0,0,h+.2),.7,.7),((0,0,h+1.9),.7,.7)],'steel',16),C.limb('water_pipe',(1,1,.2),(1,1,h+1.4),.06,.06,'rust')]
    # Parent non-instanced detail objects without altering their rest transforms.
    for o in obs:
        if o.parent is None: o.parent=root
        o['prefab']=name
    root['entrance']=[0,-d/2-.25,0]
    return root,obs