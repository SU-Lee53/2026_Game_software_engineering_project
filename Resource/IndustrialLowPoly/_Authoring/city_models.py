import math
from mathutils import Vector
from city_geometry import facade,arch,clock


def tower(m,x=0,y=0,z=0):
    m.box((x,y,z+6.6),(3.7,3.7,13.2),'brick')
    for h in [0.2,3.8,9.4,13.2]:m.box((x,y,z+h),(4.0,4.0,.25),'city_stone')
    m.box((x,y,z+14.5),(4.4,4.4,2.5),'city_stone')
    for normal in [(0,-1,0),(1,0,0),(0,1,0),(-1,0,0)]:
        n=Vector(normal);clock(m,(x+n.x*2.215,y+n.y*2.215,z+14.55),.97,normal)
    m.box((x,y,z+16),(4.7,4.7,.28),'steel')
    m.add([(x-2.4,y-2.4,z+16.14),(x+2.4,y-2.4,z+16.14),(x+2.4,y+2.4,z+16.14),(x-2.4,y+2.4,z+16.14),(x,y,z+18.5)],[(0,1,4),(1,2,4),(2,3,4),(3,0,4),(3,2,1,0)],'rust')
    m.beam((x,y,z+18.4),(x,y,z+19),.07,'steel',4)

def exchange(m):
    # Open front arcade, independent columns, central recessed doorway.
    m.box((0,.85,2),(20,16.3,4),'brick');m.box((0,0,7.0),(21.2,19.4,6),'brick')
    m.box((0,0,.09),(21.7,20.4,.18),'city_stone');m.box((0,0,4),(21.6,20.0,.24),'city_stone')
    for x in [-9,-3,3,9]:
        m.box((x,-9.35,1.75),(.60,.70,3.5),'city_stone');m.box((x,-9.35,.2),(.86,.90,.4),'city_stone');m.box((x,-9.35,3.45),(.82,.9,.24),'city_stone');m.collision((x,-9.35,1.75),(.86,.9,3.5),'arcade column')
    for x in [-6,0,6]:arch(m,x,-9.35,5.4,2.30,1.04,3.9,.55)
    m.door((0,-7.34,.18),width=1.6,height=2.5)
    m.walkable.append({'name':'front arcade','bounds':[-8.5,-9.95,.18,8.5,-7.34,2.48],'subtract_colliders':'arcade column','minimum_height':2.30,'interior':False})
    m.collision((0,.85,2),(20,16.3,4),'enclosed ground-floor hall')
    m.collision((0,0,7),(21.2,19.4,6),'upper hall; overhead')
    m.group='Facade'
    for z in [5.5,8.3]:
        for x in [-8,-4,0,4,8]:
            m.panel((x,-9.72,z),1.55,1.8);m.panel((x,9.72,z),1.55,1.8,(0,1,0))
    for s in [-1,1]:
        for y in [-6,-2,2,6]:m.panel((s*10.62,y,6.6),1.6,2.1,(s,0,0),'OfficeWindow')
    m.group='Structure';m.box((0,0,10.12),(21.6,19.8,.24),'steel')
    for y in [-9.6,9.6]:m.box((0,y,10.48),(21.7,.25,.55),'city_stone')
    m.group='ClockTower';tower(m,0,3,8)
    m.group='Signs';m.panel((0,-9.76,4.45),4.0,.55,tile='EXCHANGE')
    m.meta={'storeys':3,'storey_heights':[4,3,3],'tower_module':'C_Exchange_ClockTower','tower_module_offset':[0,3,8],'entrance_note':'Main door is recessed behind the open arcade. Approach from -Y; four arcade columns have separate colliders.'}

def clocktower(m):
    tower(m);m.collision((0,0,9.5),(4.8,4.8,19),'independent tower');m.meta={'standalone_module':True,'embedded_in':'C_CentralExchange','embedded_offset':[0,3,8]}

def mixed(m,variant):
    corner='Corner' in variant;b=variant.endswith('B');floors=5 if variant=='Corner_A' else 4 if variant in ['Shop_A','Corner_B'] else 3
    w,d=(19.6,19.6) if corner else ((19,17) if not b else (16.8,18))
    h=facade(m,w,d,floors,3.5,3.0,'plaster' if b else 'brick','cloth_blue' if b else 'city_stone',2.8 if corner else 0,True)
    m.group='Signs';m.panel((-3.6,-d/2-.045,2.95),3.5,.42,tile='CAFE' if b else 'SHOP')
    if corner:m.panel((w/2+.035,3.2,2.95),3.4,.42,(1,0,0),'OFFICE')
    m.group='Structure'
    if not m.lod:
        for x in [-w/2+.65,w/2-.65]:m.box((x,-d/2-.12,1.7),(.22,.24,3.4),'city_stone')
        m.box((-w*.2,0,h+.7),(2.6,1.5,.65),'steel')
    m.meta={'storeys':floors,'storey_heights':[3.5]+[3.0]*(floors-1),'programme':'ground-floor shop; upper-floor apartments and small offices','corner_chamfer_m':2.8 if corner else 0}

def office(m,b=False):
    floors=8 if b else 6;w,d=(19.6,19.6) if b else (20,18)
    h=facade(m,w,d,floors,3.6,3.0,'plaster' if b else 'brick','steel',0,True)
    if not m.lod:
        for x in [-w/2+1,w/2-1]:m.box((x,-d/2-.12,h/2),(.36,.22,h),'city_stone')
        m.box((w*.24,0,h+.7),(3.0,2.0,.7),'steel')
    m.group='Signs';m.panel((0,-d/2-.06,3.0),3.2,.45,tile='OFFICE')
    m.meta={'storeys':floors,'storey_heights':[3.6]+[3.0]*(floors-1),'programme':'offices; individual storeys authored at human scale'}

def foundry(m):
    w,d=26,19.6;h=10.8;m.box((0,0,h/2),(w,d,h),'brick');m.collision((0,0,h/2),(w,d,h),'factory hall')
    m.box((0,0,.28),(26.4,20,.56),'concrete')
    for i in range(3):
        y0=-9.9+i*6.6;y1=y0+6.6
        m.add([(-13.25,y0,10.85),(13.25,y0,10.85),(13.25,y1,14.15),(-13.25,y1,14.15)],[(0,1,2,3)],'rust')
        m.add([(-13.25,y1,10.85),(13.25,y1,10.85),(13.25,y1,14.15),(-13.25,y1,14.15)],[(0,1,2,3)],'glass')
        for x in [-13.25,13.25]:m.add([(x,y0,10.8),(x,y1,14.15),(x,y1,10.8)],[(0,1,2)],'brick')
        if not m.lod:
            for x in [-9,-4.5,0,4.5,9]:m.box((x,y1,12.5),(.10,.10,3.3),'steel')
    m.group='Facade'
    for x in [-10,-6,-2,2,6,10]:m.panel((x,-9.815,7.8),2.0,1.6,tile='OfficeWindow')
    m.panel((6,-9.83,2.8),6.3,5.6,tile='Shutter');m.door((0,-9.83,0),width=1.35)
    m.group='Pipework'
    for x in [-12.4,12.4]:
        m.beam((x,-7.5,.25),(x,-7.5,7.0),.13,'steel');m.beam((x,-7.5,7),(x,6.8,7),.13,'steel')
        if not m.lod:
            for y in [-6,0,6]:m.box((x,y,7),(.38,.16,.38),'rust')
    m.group='Signs';m.panel((-6,-9.85,4.0),4.8,.6,tile='IRONWORKS')
    m.meta={'storeys':1,'hall_height':10.8,'sawtooth_roof_height':14.15,'chimneys_included':False,'separate_chimney_asset':'C_Ironworks_Stack','note':'Two stacks are separately placed behind the factory; they are not merged into its parcel.'}

def stack(m):
    m.box((0,0,.3),(1.96,1.96,.6),'concrete');m.beam((0,0,.6),(0,0,32.8),.85,'brick',12 if not m.lod else 8,r2=.64)
    m.beam((0,0,32.8),(0,0,33.5),.77,'city_stone',12 if not m.lod else 8)
    # Dark inset top, not an exposed row of sharp triangles.
    n=12 if not m.lod else 8;vs=[(.59*math.cos(i*math.tau/n),.59*math.sin(i*math.tau/n),33.505) for i in range(n)];m.add(vs,[tuple(range(n))],'city_ink')
    if not m.lod:
        for z in [7,15,23,30]:m.beam((0,0,z),(0,0,z+.13),.86-(z/33)*.20,'steel',12)
    m.collision((0,0,16.75),(1.96,1.96,33.5),'chimney exclusion');m.meta={'placement_quantity':2,'placements_xy':[[230,652],[254,652]],'factory_separate':True}

def crane(m):
    for sx in [-1,1]:
        for sy in [-1,1]:
            x=sx*8.5;y=sy*7.7;m.box((x,y,.45),(1.8,2.2,.9),'steel');m.beam((x,y,.85),(sx*6.7,sy*7.3,24.5),.58,'orange',4,r2=.50)
            m.collision((sx*7.6,sy*7.5,12.25),(2.7,3.0,24.5),'individual crane pillar')
            if not m.lod:
                for yy in [-.62,.62]:m.beam((x-.61,y+yy,.28),(x+.61,y+yy,.28),.25,'black',8)
    for sy in [-1,1]:
        m.box((0,sy*7.3,24.7),(20.8,1.1,1.8),'orange')
        if not m.lod:
            for i in range(6):
                x=-9+i*3;m.beam((x,sy*7.3,24.2),(x+2.8,sy*7.3,25.4),.09,'steel',4)
        for sx in [-1,1]:m.beam((sx*8.4,sy*7.65,4),(sx*6.7,-sy*7.3,22),.15,'steel',4)
    for sx in [-1,1]:m.box((sx*1.55,0,26.4),(.45,23.6,.65),'orange')
    m.box((0,0,27.0),(4.8,3.2,.5),'steel');m.beam((0,0,27),(0,0,35.3),.28,'orange',4)
    for y in [-11.7,11.7]:
        m.beam((0,0,35.1),(0,y,26.8),.065,'steel',4)
        if not m.lod:m.box((0,y,26.4),(3.6,.18,.4),'steel')
    m.group='Trolley';m.box((0,0,26.1),(2.4,2.1,.7),'steel')
    m.box((2.6,-5.7,26.15),(2.3,2.0,.30),'steel');m.box((3.3,-5.7,27.6),(2.7,2.4,2.8),'orange');m.panel((3.3,-6.915,27.9),2.25,1.45,tile='OfficeWindow')
    m.group='Hoist'
    for x in [-.7,.7]:m.beam((x,0,25.8),(x,0,17.3),.035,'steel',4)
    m.box((0,0,17.1),(3.8,1.3,.5),'orange');m.box((0,0,16.7),(.6,.4,.35),'steel')
    m.group='Structure';m.collision((0,0,25.6),(21,23.8,3.4),'overhead gantry')
    m.walkable.append({'name':'under-gantry corridor','bounds':[-5.6,-6.0,0,5.6,6.0,12.0],'minimum_height':12,'conditional':'Use separate pillar colliders; unavailable when using one full-extent runtime collider.'})
    m.moving=[{'node':'Trolley','pivot':[0,0,26.1],'axis':[0,1,0],'motion':'optional translation along Y; static in this delivery'},{'node':'Hoist','pivot':[0,0,25.8],'axis':[0,0,1],'motion':'optional vertical translation; rest spreader at Z=17.1; static in this delivery'}]
    m.meta={'runtime_single_box_policy':'Block the entire crane parcel and do not route NPCs beneath it until per-pillar collisions are supported.','rest_pose':'Trolley centred, cables vertical, spreader raised; no skeletal mesh and no animation.'}

def school(m):
    h=facade(m,26,19.4,3,3.8,3.2,'plaster','city_teal',0,False)
    m.box((0,-9.95,2),(6.2,.7,4),'city_stone');m.door((0,-10.32,0),width=1.8,height=2.5)
    m.box((0,-10.05,4.15),(7,1.6,.3),'steel')
    m.box((0,1.6,14.0),(4.6,4.6,8.0),'brick');m.box((0,1.6,18.0),(5.1,5.1,.3),'city_stone')
    for n in [(0,-1,0),(0,1,0)]:clock(m,(0,1.6+n[1]*2.315,15.9),1.06,n)
    m.add([(-2.6,-1,18.15),(2.6,-1,18.15),(2.6,4.2,18.15),(-2.6,4.2,18.15),(0,1.6,21.2)],[(0,1,4),(1,2,4),(2,3,4),(3,0,4),(3,2,1,0)],'steel')
    m.group='Signs';m.panel((0,-10.322,3.1),3.7,.5,tile='SCHOOL')
    # The projecting entrance replaces the generic front-door approach marker.
    m.doors=m.doors[-1:];m.collision((0,-9.95,2),(6.2,.7,4),'entrance volume')
    m.meta={'storeys':3,'storey_heights':[3.8,3.2,3.2],'main_entrance_faces':'south toward Civic Green','bell_clock_tower':True}

def pavilion(m):
    m.beam((0,0,0),(0,0,.15),3.7,'city_stone',8);m.beam((0,0,.15),(0,0,.30),3.5,'city_stone',8);m.beam((0,0,.30),(0,0,.45),3.3,'wood',8)
    for i in range(8):
        a=(i+.5)*math.tau/8;x=2.8*math.cos(a);y=2.8*math.sin(a);m.box((x,y,2.2),(.18,.18,3.5),'wood');m.collision((x,y,2.2),(.22,.22,3.5),'pavilion post')
    vs=[(3.9*math.cos((i+.5)*math.tau/8),3.9*math.sin((i+.5)*math.tau/8),4.2) for i in range(8)]+[(0,0,6.45)]
    m.add(vs,[(i,(i+1)%8,8) for i in range(8)]+[tuple(reversed(range(8)))],'rust')
    m.beam((0,0,6.35),(0,0,6.85),.08,'steel',4)
    for s in [-1,1]:
        m.box((s*1.9,.7,.92),(.52,2.2,.12),'wood');m.box((s*1.9,.7,.66),(.20,1.8,.43),'wood')
    m.walkable.append({'name':'open pavilion deck','bounds':[-1.5,-2.6,.45,1.5,.5,3.8],'minimum_height':3.35})
    m.doors=[{'role':'open south entrance','threshold':[0,-3.0,.45],'outward_normal':[0,-1,0],'clear_width':2.0,'clear_height':3.35,'approach':[0,-4.2,0],'interior':False}]
    m.meta={'ground_z':0,'walkable_deck_z':.45,'site_caution':'Place at (32,238) only after checking the reservoir and pump quest clearance.','stairs':'three 0.15m risers via octagonal base steps and deck; no new navigation height generated.'}

def transition(m,converted=False,b=False):
    w,d=(20,18) if converted else ((19,16) if b else (17.6,17.6))
    h=facade(m,w,d,3,4.0,3.0,'brick' if not b else 'plaster','steel' if converted else 'city_stone',0,True,'gable' if b else 'flat')
    m.group='Facade';m.panel((w*.26,-d/2-.04,1.65),3.4,3.3,tile='Shutter')
    m.group='Signs';m.panel((-w*.24,-d/2-.07,3.48),3.6,.44,tile='HARBOR' if converted else 'WORKSHOP')
    if not m.lod:
        m.group='RoofServices';m.box((-w*.25,1,h+.6),(2.0,1.6,.8),'steel');m.beam((-w*.25,1,h+.8),(-w*.25,1,h+1.9),.12,'steel')
    m.meta={'storeys':3,'storey_heights':[4.0,3.0,3.0],'programme':'former warehouse with upper offices' if converted else 'ground workshop with upper residences','edge_use':'Harbor / Ironworks / residential transition; no external stock blocking sidewalks.'}

def rowhouse(m,v):
    w,d=[(6.8,10.8),(7.8,11.4),(8.8,10.4)][v];floors=2 if v==0 else 3
    h=facade(m,w,d,floors,3.15,2.9,'brick' if v!=1 else 'plaster',['city_stone','cloth_blue','canvas'][v],0,False,'gable' if v!=1 else 'flat')
    if not m.lod:
        m.box((w*.3,d*.22,h+.6),(.5,.5,1.2),'brick');m.box((0,-d/2-.45,2.6),(2.0,.9,.15),'steel')
    m.meta={'storeys':floors,'storey_heights':[3.15]+[2.9]*(floors-1),'programme':'narrow terraced house; variant facade and roof, human-scale door'}

def busstop(m,v):
    if v==2:
        m.beam((0,0,0),(0,0,3.1),.06,'steel',6);m.box((0,0,2.67),(.7,.12,.65),'cloth_blue');m.panel((0,-.065,2.67),.62,.56,tile='BUS');m.box((0,0,1.43),(.4,.09,.65),'steel');m.collision((0,0,1.55),(.72,.18,3.1),'bus-stop pole');return
    w=5.4 if v==0 else 4.6;d=2.2;roofz=3.0
    for x in [-w/2+.15,w/2-.15]:m.box((x,.83,1.45),(.12,.12,2.9),'steel');m.collision((x,.83,1.45),(.18,.18,2.9),'shelter post')
    m.box((0,0,roofz),(w,d,.18),'steel' if v==0 else 'rust');m.box((0,.88,1.5),(w-.30,.045,2.30),'glass')
    for x in [-1.2,1.2]:m.box((x,.40,.25),(.12,.42,.50),'steel')
    m.box((0,.40,.49),(3.0,.48,.10),'wood');m.box((0,.62,.85),(3.0,.06,.65),'wood');m.collision((0,.4,.55),(3,.55,1.1),'bench')
    m.panel((w/2-.65,-.04,2.52),.72,.56,tile='BUS');m.walkable.append({'name':'waiting area','bounds':[-w/2+.4,-.9,0,w/2-.4,.06,2.8],'minimum_height':2.8})
    m.meta={'bench_seat_z':.54,'shelter_clear_height':2.85,'clear_front':'-Y; no full-footprint collider recommended'}

def streetsign(m,v):
    if v==1:
        for x in [-1.18,1.18]:m.box((x,0,1.3),(.08,.08,2.6),'steel')
        m.box((0,0,1.94),(2.6,.12,1.15),'cloth_blue');m.panel((0,-.065,1.95),2.48,1.04,tile='HARBOR');m.collision((0,0,1.3),(2.7,.18,2.6),'place off the pedestrian corridor')
    else:
        m.beam((0,0,0),(0,0,3.35),.055,'steel',6)
        labels=['SINHANG','MARKET'] if v==0 else ['GARDENS','IRONWORKS']
        for i,label in enumerate(labels):
            x=.55 if i==0 else -.55;z=3.08-i*.40;m.box((x,0,z),(2.25,.10,.33),'steel');m.panel((x,-.055,z),2.15,.29,tile=label)
        m.collision((0,0,1.68),(.16,.16,3.36),'signpost');m.meta={'minimum_sign_clearance_z':2.50}

def signal(m,v):
    h=3.15 if v!=1 else 4.7;m.beam((0,0,0),(0,0,h),.065,'steel',6)
    x=0 if v!=1 else 1.5
    if v==1:m.box((.8,0,4.6),(1.7,.12,.14),'steel')
    z=h-.40;m.box((x,0,z),(.38,.28,.80),'city_ink')
    for k,(zz,key) in enumerate([(z+.20,'city_red'),(z-.20,'city_green')]):
        m.box((x,-.152,zz),(.22,.025,.22),key if (k==0 or v==2) else 'city_ink')
        if not m.lod:m.box((x,-.25,zz+.13),(.30,.22,.035),'steel')
    m.box((0,-.11,1.04),(.16,.13,.24),'steel');m.collision((0,0,h/2),(.18,.18,h),'signal post')
    m.meta={'signal_state':'red stop' if v!=2 else 'both lamp meshes authored; runtime state must be assigned','lamp_parts':'red and green geometry uses distinct materials; no automatic animation','pedestrian_button_z':1.04}

def waterfront(m,kind,corner=False):
    if kind=='QuayEdge':
        segments=[((0,0,.66),(4,1.2,1.32))] if not corner else [((0,-1.4,.66),(4,1.2,1.32)),((-1.4,.6,.66),(1.2,2.8,1.32))]
        for c,s in segments:
            m.box(c,s,'concrete');m.box((c[0],c[1],1.39),(s[0],s[1],.14),'city_stone');m.collision((c[0],c[1],.73),(s[0],s[1],1.46),'quay retaining wall')
        for x,y in ([(-1,0),(1,0)] if not corner else [(-1.4,1.1),(1.1,-1.4)]):
            m.beam((x,y,1.46),(x,y,1.83),.10,'steel',6);m.box((x,y,1.8),(.4,.17,.12),'steel')
        m.meta={'local_base_z':0,'local_land_ground_z':1.46,'local_water_z':.36,'suggested_translation_z_for_world_ground_0':-1.46,'suggested_world_water_z':-1.10,'water_side':'-Y; -X as well for corner','connection_spacing_m':4,'requires_terrain_alignment':True}
    elif kind=='Railing':
        segments=[((-2,0),(2,0))] if not corner else [((-2,-1.93),(2,-1.93)),((-1.93,-1.93),(-1.93,2))]
        for a,b in segments:
            av,bv=Vector((*a,0)),Vector((*b,0))
            for t in [0,.333,.667,1]:
                p=av.lerp(bv,t);p.x=max(-1.97,min(1.97,p.x));p.y=max(-1.97,min(1.97,p.y));m.box((p.x,p.y,.575),(.06,.06,1.15),'steel');m.collision((p.x,p.y,.575),(.10,.10,1.15),'railing post')
            for z in [.42,1.10]:m.beam((*a,z),(*b,z),.025,'steel',4)
        m.meta={'mount_z':0,'railing_height':1.15,'connection_spacing_m':4,'place_on':'promenade walking surface, not module underside'}
    else:
        if not corner:
            for x in [-1,1]:
                for y in [-1,1]:m.box((x,y,.09),(1.98,1.98,.18),'concrete')
        else:
            poly=[(-2,-.6),(-.6,-2),(2,-2),(2,2),(-2,2)];m.prism(poly,0,.18,'concrete')
        m.collision((0,0,.09),(4,4,.18),'walkable deck slab');m.walkable.append({'name':'promenade top','bounds':[-2,-2,.18,2,2,.18],'minimum_width':3.7,'corner_polygon':None if not corner else [[-2,-.6],[-.6,-2],[2,-2],[2,2],[-2,2]]})
        m.meta={'local_base_z':0,'local_walk_z':.18,'suggested_translation_z_for_world_ground_0':-.18,'connection_spacing_m':4,'water_height':'separate terrain/water alignment, no water surface included'}

def stall(m,b=False):
    for x in [-1.75,1.75]:
        for y in [-1.05,1.05]:m.box((x,y,1.35),(.08,.08,2.7),'steel' if b else 'wood');m.collision((x,y,1.35),(.12,.12,2.7),'stall post')
    m.add([(-2,-1.35,2.7),(2,-1.35,2.7),(2,1.35,3),(-2,1.35,3)],[(0,1,2,3)],'cloth_blue' if b else 'canvas')
    m.box((0,-.55,.47),(3.6,.85,.94),'steel' if b else 'wood');m.collision((0,-.55,.50),(3.6,.9,1.0),'sales counter')
    if not m.lod:
        for i in range(3):
            x=-1.15+i*1.15;m.box((x,-.55,1.01),(1.02,.74,.14),'wood')
            for j in range(4):
                if b:m.beam((x-.34+j*.21,-.74,1.12),(x-.34+j*.21,-.34,1.12),.045,'glass',4,r2=.012)
                else:m.beam((x-.34+j*.21,-.55,1.08),(x-.34+j*.21,-.55,1.22),.09,'city_green',6,r2=.055)
    else:m.box((0,-.55,1.08),(3.3,.64,.15),'glass' if b else 'city_green')
    m.group='Signs';m.panel((0,-1.365,2.47),1.8,.32,tile='HARBOR' if b else 'MARKET')
    m.walkable.append({'name':'vendor working area','bounds':[-1.5,.05,0,1.5,.90,2.6],'minimum_height':2.6})
    m.meta={'counter_z':1.08,'goods':'fish crates' if b else 'produce crates','ground_floor_not_included':True}

def yard(m,v):
    if v==0:
        m.box((-1.2,.6,1.0),(2.8,.95,.14),'wood')
        for x in [-2.3,-.1]:
            for y in [.23,.97]:m.box((x,y,.48),(.10,.10,.96),'steel')
        m.box((-1.2,1.1,1.54),(2.9,.12,.96),'steel');m.collision((-1.2,.6,.95),(2.9,1.2,1.9),'workbench')
        m.beam((1.6,.8,0),(1.6,.8,1.16),.47,'rust',10 if not m.lod else 6);m.collision((1.6,.8,.58),(.96,.96,1.16),'drum')
        if not m.lod:
            for x in [-1.9,-1.25,-.6]:m.beam((x,1.02,1.25),(x,1.02,1.88),.025,'steel',4)
    elif v==1:
        for x,y,h in [(-1.4,.5,1.15),(0,.5,1.7),(1.4,.5,.85)]:
            m.box((x,y,.1),(1.24,1.12,.2),'wood');m.box((x,y,.2+h/2),(1.1,1.0,h),'wood');m.collision((x,y,(h+.2)/2),(1.25,1.15,h+.2),'pallet cargo')
            if not m.lod:
                for xx in [x-.45,x+.45]:m.box((xx,y,.2+h/2),(.055,1.04,h+.04),'steel')
    else:
        m.box((-1.1,.65,.78),(2.4,1.3,1.56),'steel');m.box((-1.1,.65,1.64),(2.6,1.45,.16),'rust');m.collision((-1.1,.65,.86),(2.6,1.5,1.72),'utility cabinet')
        for i in range(3):m.beam((.9+i*.32,.8,0),(.9+i*.32,.8,2.2),.09,'steel',6)
        m.collision((1.25,.8,1.1),(1.1,.4,2.2),'pipe cluster')
        if not m.lod:
            for x in [-1.8,-1.3,-.8,-.3]:m.box((x,-.015,.87),(.25,.035,.62),'city_ink')
    m.meta={'use':'place inside service yard, never across a public sidewalk','floor_included':False,'component_collisions':True}