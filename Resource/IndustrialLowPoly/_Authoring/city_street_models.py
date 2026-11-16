import math
from mathutils import Vector
from city_geometry import Maker,ATLAS_TILES,clock

class StreetMaker(Maker):
    def panel(self,c,w,h,normal=(0,-1,0),tile='Window'):
        super().panel(c,w,h,normal,tile)
        i=ATLAS_TILES.index(tile)
        if i>=4:
            # Crop the large vertical atlas gutter around lettering for small signs.
            x=(i%4)*64;y=(3-i//4)*64;u0,u1=(x+3)/256,(x+61)/256;v0,v1=(y+26)/256,(y+38)/256
            self.geo[self.group]['uv'][-1]=[(u0,v0),(u1,v0),(u1,v1),(u0,v1)]

def centre(m):
    points=[p for g in m.geo.values() for p in g['v']];dx=(min(p[0] for p in points)+max(p[0] for p in points))/2;dy=(min(p[1] for p in points)+max(p[1] for p in points))/2
    for g in m.geo.values():g['v']=[(p[0]-dx,p[1]-dy,p[2]) for p in g['v']]
    def shift(p):return [p[0]-dx,p[1]-dy,p[2]]
    for box in m.colliders:box['center']=shift(box['center'])
    for part in m.moving:part['pivot']=shift(part['pivot'])
    for socket in m.meta.get('sockets',[]):socket['position']=shift(socket['position'])
    for marker in m.meta.get('interaction_points',[]):marker['position']=shift(marker['position'])
    if 'recommended_actor' in m.meta:m.meta['recommended_actor']['position']=shift(m.meta['recommended_actor']['position'])
    for walk in m.walkable:
        b=walk['bounds'];walk['bounds']=[b[0]-dx,b[1]-dy,b[2],b[3]-dx,b[4]-dy,b[5]]
    m.meta['centred_geometry_offset']=[-dx,-dy,0]

def curb_strip(m,stations,walk_sign=1,heights=None):
    # Five-vertex section: low vertical curb with a bevel on the carriageway side.
    vs=[];width=.24
    for j,(x,y,theta) in enumerate(stations):
        h=heights[j] if heights else .16;left=Vector((-math.sin(theta),math.cos(theta),0))*walk_sign
        bevel=min(.045,h*.40);section=[(-width/2,0),(width/2,0),(width/2,h),(-width/2+bevel,h),(-width/2,h-bevel)]
        for u,z in section:vs.append(tuple(Vector((x,y,z))+left*u))
    n=5;count=len(stations);faces=[tuple(reversed(range(n))),tuple((count-1)*n+i for i in range(n))]
    for j in range(count-1):
        for i in range(n):faces.append((j*n+i,j*n+(i+1)%n,(j+1)*n+(i+1)%n,(j+1)*n+i))
    m.add(vs,faces,'concrete')
    first,last=stations[0],stations[-1]
    m.meta.update({'sockets':[{'name':'start','position':[first[0],first[1],0],'outward_tangent':[-math.cos(first[2]),-math.sin(first[2]),0],'top_z':heights[0] if heights else .16},{'name':'end','position':[last[0],last[1],0],'outward_tangent':[math.cos(last[2]),math.sin(last[2]),0],'top_z':heights[-1] if heights else .16}], 'curb_width':width,'curb_height':max(heights) if heights else .16,'walk_side':'left of start-to-end tangent' if walk_sign>0 else 'right of start-to-end tangent','navigation_policy':'Low step surface, not a full-height navigation blocker. Do not use a 2D impassable box for the whole module.'})
    xs=[p[0] for p in vs];ys=[p[1] for p in vs];m.collision(((min(xs)+max(xs))/2,(min(ys)+max(ys))/2,(max(heights) if heights else .16)/2),(max(xs)-min(xs),max(ys)-min(ys),max(heights) if heights else .16),'low-step collision only; use detailed module shape for curved/miter pieces')

def curb(m,kind):
    if kind in ['Straight','Diagonal','Driveway','RampLeft','RampRight','EndCap']:
        angle=math.pi/4 if kind=='Diagonal' else 0;length=2 if kind not in ['RampLeft','RampRight','EndCap'] else 1
        ts=[0,1] if kind not in ['Driveway','RampLeft','RampRight','EndCap'] else [0,.25,.75,1]
        stations=[((t-.5)*length*math.cos(angle),(t-.5)*length*math.sin(angle),angle) for t in ts];heights=None
        if kind=='Driveway':heights=[.055]*4
        elif kind=='RampLeft':heights=[.16,.14,.075,.055]
        elif kind=='RampRight':heights=[.055,.075,.14,.16]
        elif kind=='EndCap':heights=[.16,.14,.06,.045]
        curb_strip(m,stations,heights=heights)
        m.meta.update({'module_kind':kind,'segment_length':length,'native_heading_degrees':45 if kind=='Diagonal' else 0,'driveway_note':'Use a lowered centre between the left/right transition pieces; the carriageway itself is runtime geometry.'})
    else:
        R,deg={'CurveR4':(4,22.5),'CurveR8':(8,15),'Corner45':(.9,45),'Corner90':(.9,90),'TLeft':(1.2,90),'TRight':(1.2,-90)}[kind]
        count=(6 if deg in [90,-90] else 4) if not m.lod else (3 if abs(deg)==90 else 2)
        turn=math.radians(deg);stations=[]
        for i in range(count+1):
            a=turn*i/count;x=R*math.sin(a);y=R*(1-math.cos(a));heading=a if deg>0 else a+math.pi;stations.append((x,y,heading))
        curb_strip(m,stations,walk_sign=-1 if kind=='TRight' else 1)
        m.meta.update({'module_kind':kind,'curve_radius':R,'turn_degrees':deg,'note':'Place short modules by their sockets; this is not a complete road or junction slab.'})
        if kind.startswith('T'):m.meta.update({'pair_asset':'C_Curb_TJunction_Right' if kind=='TLeft' else 'C_Curb_TJunction_Left','branch_opening':'Place mirrored returns on opposite sides of the branch using the actual road width. Never place a strip across the vehicle entrance.'})
    centre(m)

def bench(m,b=False):
    w=1.8 if b else 2.4;d=.74 if b else .86;top=.94
    m.box((0,0,top),(w,d,.10),'wood' if b else 'steel')
    for x in [-w/2+.12,w/2-.12]:
        for y in [-d/2+.10,d/2-.10]:m.box((x,y,.445),(.07,.07,.89),'steel')
    m.box((0,.25,.20),(w-.25,.26,.07),'steel')
    if not b:
        m.box((0,d/2-.03,1.38),(w,.08,.76),'steel')
        if not m.lod:
            for x in [-.80,-.48,-.16,.16,.48,.80]:
                m.beam((x,d/2-.09,1.18),(x,d/2-.09,1.63),.014,'steel',4)
        m.box((.65,-.16,1.06),(.36,.30,.15),'rust')
    elif not m.lod:
        m.beam((-w/2+.12,0,.10),(w/2-.12,0,.85),.025,'steel',4)
    m.collision((0,0,.89 if not b else .495),(w,d,1.78 if not b else .99),'workbench solid except leg bays; use this conservative box initially')
    m.meta.update({'work_surface_z':.99,'interaction_points':[{'name':'workpiece','position':[0,-.23,1.1]},{'name':'tool_drop','position':[.65,-.15,.99]}],'recommended_actor':{'position':[0,-1.0,0],'yaw_degrees':180,'clip':'H_WorkIdle','note':'Align the character and wrists to the work marker during integration; no new NPC or animation is created here.'}});centre(m)

def toolbox(m,opened=False):
    w,d=.62,.34;h=.26
    m.box((0,0,.025),(w,d,.05),'steel')
    if opened:
        for x in [-w/2+.02,w/2-.02]:m.box((x,0,.15),(.04,d,.25),'steel')
        for y in [-d/2+.02,d/2-.02]:m.box((0,y,.15),(w,.04,.25),'steel')
        m.group='Lid';m.box((0,d/2+.015,.37),(w,.045,.24),'rust');m.group='Structure';m.box((0,0,.08),(w-.08,d-.08,.04),'city_ink')
        m.group='Lid';m.box((0,d/2+.025,.50),(w,.06,.03),'steel');m.group='Structure'
        if not m.lod:
            for x in [-.18,0,.18]:m.box((x,0,.15),(.035,.24,.035),'wood')
    else:
        m.box((0,0,.15),(w,d,.25),'rust');m.group='Lid';m.box((0,0,.29),(w+.015,d+.015,.045),'steel')
        for x in [-.10,.10]:m.box((x,0,.35),(.025,.035,.10),'steel')
        m.box((0,0,.40),(.225,.035,.025),'steel')
    m.group='Structure'
    m.collision((0,0,.25),(w+.02,d+.08,.50),'toolbox')
    m.moving=[{'node':'Lid','pivot':[0,d/2,.275],'axis':[1,0,0],'motion':'optional lid rotation; static open or closed variant'}]
    m.meta.update({'rest_state':'open' if opened else 'closed','surface_placement':'Place at worktop height; local base is Z=0.'});centre(m)

def tools(m):
    m.group='Wrench';m.box((-.25,0,.018),(.04,.38,.036),'steel')
    for y in [-.23,.23]:
        m.box((-.25,y,.018),(.14,.035,.036),'steel')
        for x in [-.305,-.195]:m.box((x,y+(-.045 if y<0 else .045),.018),(.03,.10,.036),'steel')
    m.group='Hammer';m.box((0,-.02,.025),(.045,.38,.05),'wood');m.box((0,.20,.05),(.22,.085,.10),'steel')
    m.group='Screwdriver';m.box((.25,-.08,.04),(.07,.18,.08),'orange');m.box((.25,.12,.02),(.025,.26,.025),'steel')
    m.meta.update({'components':['Wrench','Hammer','Screwdriver'],'individual_tool_nodes':True,'surface_placement':'Rest on workbench or in toolbox; do not use the set bounds as a standing obstacle.','interaction_points':[{'name':'wrench_grip','position':[-.25,0,.035]},{'name':'hammer_grip','position':[0,-.05,.025]},{'name':'screwdriver_grip','position':[.25,-.08,.04]}]});centre(m)

def chest(m):
    m.box((0,0,.58),(.85,.54,.88),'rust');m.box((0,0,1.055),(.91,.58,.07),'steel')
    for x in [-.32,.32]:
        for y in [-.18,.18]:m.beam((x-.035,y,.07),(x+.035,y,.07),.07,'black',8 if not m.lod else 4)
    for z in [.34,.52,.70,.88]:
        m.box((0,-.281,z),(.76,.025,.13),'steel');m.box((0,-.309,z+.025),(.22,.035,.025),'city_cream')
    m.collision((0,0,.55),(.92,.63,1.10),'rolling tool chest');m.meta.update({'work_surface_z':1.09,'wheels':'static casters, no skeletal mesh'});centre(m)

def gauge(m,c,r=.10):
    x,y,z=c;n=12 if not m.lod else 8;vs=[(x+r*math.cos(i*math.tau/n),y,z+r*math.sin(i*math.tau/n)) for i in range(n)];m.add(vs,[tuple(range(n))],'white');m.beam((x,y-.008,z),(x+r*.55,y-.008,z+r*.44),.007,'city_ink',4)

def meter(m,panel=False):
    if panel:
        m.box((0,.145,.72),(.82,.05,1.44),'steel')
        for x in [-.385,.385]:m.box((x,0,.72),(.05,.34,1.44),'steel')
        for z in [.03,1.41]:m.box((0,0,z),(.82,.34,.06),'steel')
        m.group='Door';m.box((0,-.184,.75),(.74,.04,1.20),'city_teal')
        for x in [-.20,.20]:
            m.box((x,-.214,.95),(.12,.025,.18),'city_ink');m.box((x,-.22,.70),(.10,.035,.10),'city_red' if x<0 else 'city_green')
        m.group='Door';m.box((.29,-.227,.64),(.025,.04,.20),'city_cream');m.group='Structure'
        m.moving=[{'node':'Door','pivot':[-.41,-.19,0],'axis':[0,0,1],'motion':'optional cover rotation; closed static cabinet, no animation supplied'}]
    else:
        m.box((0,0,.35),(.55,.28,.70),'steel');m.box((0,-.155,.35),(.48,.035,.58),'city_cream');gauge(m,(0,-.18,.46),.15)
        for x in [-.14,.14]:m.beam((x,0,0),(x,0,.15),.026,'steel',6)
    h=1.44 if panel else .70;m.collision((0,0,h/2),(.85 if panel else .58,.40 if panel else .34,h),'service cabinet')
    m.meta.update({'mount_offset_z':0 if panel else 1.0,'mounting':'floor or wall' if panel else 'wall; suggested base at world Z=1.0','interaction_points':[{'name':'service_panel','position':[0,-.24,.8 if panel else .4]}],'state':'closed static; do not rely on a normal map to read the controls'});centre(m)

def wheel(m,c,r=.16,w=.09,name='Wheel'):
    old=m.group;m.group=name;x,y,z=c;m.beam((x-w/2,y,z),(x+w/2,y,z),r,'black',12 if not m.lod else 6)
    if not m.lod:m.beam((x-w*.55,y,z),(x+w*.55,y,z),r*.42,'steel',8)
    m.moving.append({'node':name,'pivot':list(c),'axis':[1,0,0],'motion':'optional rotation around the axle; delivered static'});m.group=old

def cart(m,platform=False):
    if platform:
        for i,(x,y) in enumerate([(-.37,-.44),(.37,-.44),(-.37,.44),(.37,.44)]):wheel(m,(x,y,.16),name='Wheel_'+str(i))
        m.box((0,0,.34),(.76,1.18,.12),'steel')
        for x in [-.30,.30]:m.beam((x,.48,.38),(x,.72,1.075),.025,'steel',6)
        m.beam((-.34,.72,1.075),(.34,.72,1.075),.03,'steel',6)
        m.collision((0,0,.48),(.90,1.30,.96),'cart deck and wheels; handle excluded from navigation approximation')
        m.meta.update({'payload_deck_z':.40,'interaction_points':[{'name':'left_grip','position':[-.14,.72,1.075]},{'name':'right_grip','position':[.14,.72,1.075]}],'recommended_actor':{'position':[0,1.16,0],'yaw_degrees':0,'clip':'H_CarryWalk','note':'Existing carry gait is a placeholder for pushing; align wrists and adjust grip pose at integration.'}})
    else:
        for i,x in enumerate([-.30,.30]):wheel(m,(x,.15,.18),.18,.10,'Wheel_'+str(i))
        m.box((0,-.22,.04),(.58,.62,.08),'steel')
        for x in [-.23,.23]:m.beam((x,.14,.12),(x,.20,1.26),.028,'steel',6)
        for z in [.38,.72,1.05]:m.beam((-.23,.16,z),(.23,.16,z),.024,'steel',6)
        m.beam((-.25,.20,1.26),(.25,.20,1.26),.035,'black',6)
        m.collision((0,-.12,.64),(.76,.90,1.28),'hand truck conservative collision')
        m.meta.update({'interaction_points':[{'name':'left_grip','position':[-.18,.2,1.26]},{'name':'right_grip','position':[.18,.2,1.26]}],'payload_deck_z':.08,'recommended_actor':{'position':[0,.85,0],'yaw_degrees':0,'clip':'H_CarryWalk','note':'Align grip height; the hand truck is not an animated NPC.'}})
    centre(m)

def palletjack(m):
    for x in [-.24,.24]:
        m.box((x,-.30,.10),(.15,1.5,.12),'orange');wheel(m,(x,-.86,.05),.05,.08,'ForkWheel_'+str(x))
    m.box((0,.45,.19),(.66,.48,.24),'orange');wheel(m,(0,.48,.10),.10,.18,'SteeringWheel')
    m.beam((0,.48,.28),(0,.80,1.02),.035,'steel',6)
    m.beam((-.25,.80,1.04),(.25,.80,1.04),.04,'black',6)
    m.collision((0,-.1,.20),(.78,1.9,.4),'low pallet jack body')
    m.meta.update({'fork_top_z':.16,'fork_spacing':.48,'interaction_points':[{'name':'handle','position':[0,.80,1.04]}],'recommended_actor':{'position':[0,1.35,0],'yaw_degrees':0,'clip':'H_CarryWalk','note':'Static pallet jack; pushing/pulling and wheel motion remain optional runtime integration.'}});centre(m)

def pallet(m,stacked=True):
    count=3 if stacked else 1
    for i in range(count):
        z=i*.16
        for x in [-.46,0,.46]:m.box((x,0,z+.04),(.14,.94,.08),'wood')
        for j in range(5):m.box((-.48+j*.24,0,z+.12),(.20,1.0,.08),'wood')
    m.collision((0,0,count*.08),(1.18,1.0,count*.16),'pallet stack')
    m.meta.update({'pallet_count':count,'pallet_unit_height':.16,'fork_channels':'Open between the three bottom runners; forks must stay inside their actual width.','payload_mount_z':count*.16});centre(m)

def sacks(m):
    pallet(m,False)
    m.group='Sacks'
    for i,(x,y,z) in enumerate([(-.27,-.23,.32),(.27,-.23,.32),(-.27,.23,.32),(.27,.23,.32),(0,0,.64)]):
        # A chamfered octagonal bag silhouette, no dense cloth grain texture.
        poly=[(x+dx,y+dy) for dx,dy in [(-.23,-.24),(.23,-.24),(.27,-.18),(.27,.18),(.23,.24),(-.23,.24),(-.27,.18),(-.27,-.18)]]
        m.prism(poly,z-.16,z+.16,'canvas')
        if not m.lod:m.box((x,y,z+.163),(.35,.025,.018),'wood')
    m.collision((0,0,.48),(1.18,1.0,.64),'canvas sack cargo')
    m.meta.update({'cargo_type':'tied canvas sacks on a separate low pallet','load_height':.81});centre(m)

def wayfinding(m,b=False):
    if b:
        m.box((0,0,1.0),(.12,.16,2.0),'wood')
        for i,label in enumerate(['GARDENS','HARBOR']):
            x=-.35 if i==0 else .35;z=1.65-i*.32;m.box((x,0,z),(1.1,.12,.27),'steel');m.panel((x,-.065,z),1.0,.22,tile=label)
        m.collision((0,0,1),(.18,.20,2),'walkway direction post')
    else:
        for x in [-.31,.31]:m.box((x,0,.95),(.07,.12,1.9),'steel')
        m.box((0,0,1.40),(.80,.16,.91),'steel');m.panel((0,-.087,1.68),.68,.18,tile='GARDENS')
        # Route schematic is deliberately an abstract sign, not a second city map.
        for z,w in [(1.48,.54),(1.29,.42),(1.11,.56)]:m.box((-.02,-.095,z),(w,.02,.035),'city_cream')
        m.box((.18,-.108,1.37),(.035,.025,.25),'city_teal');m.collision((0,0,.95),(.85,.24,1.9),'guide panel')
    m.meta.update({'purpose':'pedestrian directions; does not alter district boundaries or NPC routes','sign_text':'GARDENS / HARBOR','placement':'Set outside the 3-unit clear sidewalk strip; face approaching walkers.'});centre(m)

def bike_rack(m,b=False):
    count=3 if b else 2;spacing=.70 if b else .75
    for i in range(count):
        x=(i-(count-1)/2)*spacing
        if b:
            # Each upright wheel loop has an open centre for a wheel.
            points=[(x,-.45,.05),(x,-.45,.47),(x,-.27,.72),(x,.27,.72),(x,.45,.47),(x,.45,.05)]
        else:points=[(x,-.38,0),(x,-.38,.72),(x,-.27,.85),(x,.27,.85),(x,.38,.72),(x,.38,0)]
        for a,c in zip(points,points[1:]):m.beam(a,c,.025,'steel',6 if not m.lod else 4)
        for y in [-.38,.38]:m.box((x,y,.035),(.18,.18,.07),'steel')
        m.collision((x,0,.44),(.12,.95,.88),'individual rack hoop')
    if b:
        for y in [-.47,.47]:m.beam((-.95,y,.04),(.95,y,.04),.025,'steel',6 if not m.lod else 4)
    m.meta.update({'bicycle_capacity':count,'minimum_walkway_clearance':3,'placement':'Off the clear walking strip; hoops have individual collision boxes, not a full rectangular fence.'});centre(m)