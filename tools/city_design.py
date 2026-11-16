"""Street hierarchy, frontage parcels and dispersed duties for Sinhang City."""
import math
import re


def point_segment_distance(point, a, b):
    dx, dy = b[0] - a[0], b[1] - a[1]
    t = max(0, min(1, ((point[0] - a[0]) * dx + (point[1] - a[1]) * dy) / max(0.0001, dx * dx + dy * dy)))
    return math.hypot(point[0] - a[0] - t * dx, point[1] - a[1] - t * dy)


def segment_rect_distance(a, b, rect):
    x, y, w, h = rect
    left, right, bottom, top = x - w / 2, x + w / 2, y - h / 2, y + h / 2
    low, high = 0, 1
    for start, delta, minimum, maximum in ((a[0], b[0] - a[0], left, right), (a[1], b[1] - a[1], bottom, top)):
        if abs(delta) < 0.000001:
            if not minimum <= start <= maximum:
                break
        else:
            t1, t2 = sorted(((minimum - start) / delta, (maximum - start) / delta))
            low, high = max(low, t1), min(high, t2)
            if low > high:
                break
    else:
        return 0
    distance = min(math.hypot(max(left - p[0], 0, p[0] - right), max(bottom - p[1], 0, p[1] - top)) for p in (a, b))
    return min(distance, *(point_segment_distance(p, a, b) for p in ((left, bottom), (left, top), (right, bottom), (right, top))))


def rects_overlap(a, b, margin=0):
    return abs(a[0] - b[0]) < (a[2] + b[2]) / 2 + margin and abs(a[1] - b[1]) < (a[3] + b[3]) / 2 + margin


def entrance(lot, lateral=0, extra=4):
    angle = math.radians(lot['yaw'])
    sine,cosine=math.sin(angle),math.cos(angle)
    fx,fy=sine,-cosine
    rx,ry=cosine*lateral,sine*lateral
    tx=(lot['size'][0]/2+2-math.copysign(1,fx)*rx)/abs(fx) if abs(fx)>.00001 else 1e9
    ty=(lot['size'][1]/2+2-math.copysign(1,fy)*ry)/abs(fy) if abs(fy)>.00001 else 1e9
    depth=max(lot['footprint'][1]/2+4,min(tx,ty))+extra-4
    return [round(lot['position'][0]+fx*depth+rx,5),round(lot['position'][1]+fy*depth+ry,5)]


def make_city(root, assets, centers, names, labels, housing, district_at):
    streets = []

    def road(points, width=10, kind=1, name='Local street'):
        for a, b in zip(points, points[1:]):
            if math.dist(a, b) > 0.1:
                streets.append({'from': list(a), 'to': list(b), 'width': width, 'kind': kind, 'name': name})

    def curve(points, width=10, kind=1, name='Local crescent'):
        # Rounded polylines keep junction anchors exact; bends are sampled as true
        # angled segments rather than diagonal bounding rectangles.
        expanded = [points[0]]
        for i in range(1, len(points) - 1):
            a, corner, b = points[i - 1:i + 2]
            radius = min(18, math.dist(a, corner) * .20, math.dist(corner, b) * .20)
            u = [(a[k] - corner[k]) / math.dist(a, corner) for k in (0, 1)]
            v = [(b[k] - corner[k]) / math.dist(b, corner) for k in (0, 1)]
            entry = [corner[k] + u[k] * radius for k in (0, 1)]
            exit = [corner[k] + v[k] * radius for k in (0, 1)]
            expanded.append(entry)
            for step in range(1, 5):
                t = step / 4
                expanded.append([(1-t)**2 * entry[k] + 2*(1-t)*t * corner[k] + t*t * exit[k] for k in (0, 1)])
        expanded.append(points[-1])
        road([[round(c, 4) for c in p] for p in expanded], width, kind, name)

    # The original quest district retains its irregular, short streets.
    for a, b, width in [((208,8),(208,282),16), ((68,80),(352,80),12), ((144,68),(144,192),8),
                        ((164,184),(352,184),10), ((32,282),(352,282),10), ((32,324),(352,324),10),
                        ((40,22),(40,396),8)]:
        road([a,b],width,1,'Old Town lane')
    # Radial links and an outer distributor give the city a readable hierarchy.
    route_data = [
        (0,2,[(352,184),(418,196),(462,252),(484,352),(704,352),(704,440)],(484,352)),
        (1,2,[(264,660),(264,616),(528,616),(704,616),(704,440)],(528,616)),
        (2,3,[(704,440),(1012,440),(1012,264),(1144,264)],(968,440)),
        (2,4,[(704,440),(704,528),(968,528),(1060,552),(1100,616),(1100,704)],(968,528)),
        (3,4,[(1144,264),(1232,440),(1220,528),(1232,616),(1180,704),(1100,704)],(1220,528)),
    ]
    for a,b,points,checkpoint in route_data:
        road(points,16,0,'District avenue')
    ring = [(352,324),(484,264),(660,220),(836,264),(968,352),(1012,440),(968,528),
            (880,616),(704,660),(528,616),(440,528),(396,440),(352,324)]
    curve(ring,14,0,'Ring boulevard')
    road([(352,324),(484,352),(704,396),(924,484),(1100,528)],18,0,'Diagonal Exchange Avenue')
    curve([(352,80),(484,44),(660,66),(836,88),(1012,66),(1144,44)],12,0,'South distributor')

    # Large freight blocks with short service alleys and T junctions.
    for x in (44,132,264,352,462,572):
        road([(x,396),(x,836)],14 if x in (264,462) else 10,4,'Ironworks freight street')
    for y in (396,484,572,660,748,836):
        road([(40,y),(572,y)],14 if y in (572,660) else 10,4,'Ironworks cross street')
    for a,b in [((132,440),(220,440)),((220,440),(220,484)),((352,704),(410,704)),
                ((410,660),(410,748)),((88,572),(88,620)),((462,792),(534,792))]:
        road([a,b],6,2,'Factory service alley')
    road([(352,836),(572,660)],16,4,'Freight diagonal')

    # The commercial core has unequal blocks, a diagonal and a pedestrian spine.
    for x,lo,hi in ((484,352,528),(572,264,616),(704,220,660),(836,264,616),(924,352,528)):
        road([(x,lo),(x,hi)],12 if x in (572,836) else 10,1,'Market cross street')
    for y,lo,hi in ((264,484,836),(352,484,924),(440,440,1012),(528,484,968),(616,528,880)):
        road([(lo,y),(hi,y)],10,1,'Market frontage street')
    road([(638,352),(638,528)],6,3,'Exchange pedestrian street')
    road([(572,484),(836,484)],6,3,'Market green axis')
    # Bent residential lanes connect into the old town instead of repeating rows.
    for pts in [[(352,80),(418,100),(484,150),(528,220),(572,264)],
                [(418,100),(418,196)],[(484,44),(484,150)],[(528,220),(660,220)],
                [(352,282),(402,292),(462,330),(484,352)],[(352,324),(352,396),(396,440)],
                [(660,66),(660,132),(704,176),(704,220)],[(836,88),(792,154),(836,264)],
                [(1012,66),(1012,176),(1012,264)],[(704,176),(836,176),(1012,176)]]:
        road(pts,8,1,'South neighborhood lane')
    road([(528,220),(560,156)],5,3,'Neighborhood footway')

    # Working waterfront: long access roads, loading spurs and a coastal route.
    curve([(1144,44),(1144,132),(1160,220),(1144,264)],12,4,'Dock approach')
    for y in (88,176,264,352,440):
        road([(1012,y),(1336,y)],12 if y in (176,264) else 9,4,'Quay access')
    road([(1012,88),(1012,440)],12,4,'Dock offices street')
    road([(1280,88),(1280,176)],7,2,'Loading spur')
    road([(1190,352),(1190,400)],7,2,'Warehouse service spur')
    road([(1336,44),(1336,836)],7,3,'Waterfront esplanade')

    # Curved garden streets, crescents, short closes and pedestrian links.
    curve([(968,528),(1060,552),(1144,594),(1180,660),(1144,748),(1078,792),
           (1000,770),(946,704),(924,616),(968,528)],10,1,'Garden crescent')
    curve([(572,836),(660,704),(748,732),(836,792),(968,836),(1100,824),(1232,792),(1320,704)],10,1,'North contour road')
    for pts in [[(1078,792),(1078,836)],[(1180,660),(1280,660)],[(946,704),(1000,704),(1030,660)],
                [(1100,704),(1078,704)],[(1100,616),(1144,594)],[(1232,792),(1232,616)],
                [(880,616),(924,616)],[(836,616),(836,792)],[(704,660),(660,704)],
                [(1280,660),(1336,660)],[(1320,704),(1336,704)]]:
        road(pts,7,1,'Garden close')
    for pts in [[(1030,660),(1078,682),(1078,704)],[(1280,660),(1280,748),(1232,792)],
                [(1000,770),(1000,704)],[(748,732),(836,704),(924,616)]]:
        road(pts,4,3,'Garden walking link')

    parks = [
        {'position':[682,462],'size':[34,34],'district':2,'name':'Exchange Square'},
        {'position':[1078,682],'size':[34,34],'district':4,'name':'Civic Green'},
        {'position':[452,306],'size':[28,28],'district':0,'name':'Workshop Pocket Park'},
        {'position':[978,388],'size':[34,34],'district':3,'name':'Dockworkers Square'},
        {'position':[430,594],'size':[28,28],'district':1,'name':'Union Court'},
    ]
    landmarks = [
        {'district':0,'name':'Reservoir Gardens','position':[110,238],'stop':[188,193],'model':'','label':'RESERVOIR','yaw':0},
        {'district':1,'name':'Twin Stack Foundry','position':[242,638],'stop':[242,616],'model':'V_Ironworks_Foundry','label':'FOUNDRY','yaw':180},
        {'district':2,'name':'Central Exchange','position':[682,418],'stop':[682,440],'model':'V_Market_MarketHall','label':'MARKET HALL','yaw':180},
        {'district':3,'name':'Cargo Quay','position':[1254,242],'stop':[1254,264],'model':'V_Harbor_BondedWarehouse','label':'BONDED WAREHOUSE','yaw':180},
        {'district':4,'name':'Civic Green School','position':[1078,726],'stop':[1078,704],'model':'V_Highland_School','label':'SCHOOL','yaw':0},
    ]
    by_model = {a['model']:a for a in assets.values()}

    def lot(x,y,art,label,scale,yaw,landmark=False):
        asset = assets[art,label]
        w,d,h = [v*scale for v in asset['envelope']]
        c,s = abs(math.cos(math.radians(yaw))),abs(math.sin(math.radians(yaw)))
        return {'position':[round(x,5),round(y,5)],'size':[round(w*c+d*s,5),round(w*s+d*c,5)],
                'footprint':[round(w,5),round(d,5)],'height':round(h,5),'scale':round(scale,7),
                'district':district_at(x,y),'art_district':art,'label':label,'model':asset['model'],
                'yaw':round(yaw%360,5),'housing':label==housing[art] or label=='ROW HOUSE','landmark':landmark}

    legacy = []
    positions = [(20,48),(20,96),(20,144),(20,192),(64,304),(144,304),(248,304),(328,304),
                 (64,344),(144,344),(248,344),(328,344),(228,266),(330,266)]
    old_labels = ['ROW HOUSE','ROW HOUSE','LAUNDRY','NEIGHBORHOOD SHOP','HOUSING','BAKERY','WORKSHOP',
                  'POST OFFICE','HOUSING','HOUSING','GROCERY','COMMUNITY HALL','CLINIC','WATER OFFICE']
    for i,((x,y),label) in enumerate(zip(positions,old_labels)):
        w,d,_ = assets[0,label]['envelope']
        scale = min(1.65,(18 if i<4 else 26)/w,(24 if i<4 else 22)/d)
        legacy.append(lot(x,y,0,label,scale,0))

    # Original quest collision fixtures are read from source, not re-authored.
    source = (root/'SimpleGame/TutorialWorld.cpp').read_text(encoding='utf-8-sig')
    block = source.split('m_Obstacles = {',1)[1].split('\n\t};',1)[0]
    pattern = r'Vec2\(([^,]+),\s*([^\)]+)\),\s*Vec2\(([^,]+),\s*([^\)]+)\),\s*([\d.]+),\s*(\d+),\s*"([^"]*)"'
    fixtures = []
    aliases = {'GARAGE':'V_Sinhang_Workshop','WORKSHOP':'V_Sinhang_Workshop','STORE':'V_Sinhang_Grocery',
               'VILLAGE HALL':'V_Sinhang_CommunityHall','PUMP HOUSE':'V_Sinhang_WaterOffice',
               'FISHING POST':'V_Sinhang_WaterOffice','CAFE':'V_Market_Cafe','WAREHOUSE':'V_Ironworks_ToolDepot'}
    for match in re.finditer(pattern,block):
        x,y,w,d,h = map(float,match.groups()[:5]);style=int(match[6]);label=match[7]
        if x==357 or y==278: continue
        if style<2 and h>=4:
            a=by_model[aliases.get(label,'V_Sinhang_RowHouse')]
            nw,nd,nh=a['envelope'];scale=min(1.65,w/nw,d/nd);w,d,h=nw*scale,nd*scale,nh*scale
        fixtures.append({'position':[x,y],'size':[w,d],'height':h,'style':style,'label':label})

    network=[{'position':[c[0]+9,c[1]],'size':[2,2],'height':5,'style':10,'label':'PHONE RELAY'} for c in centers]
    network += [{'position':[p[0]+10,p[1]+10],'size':[2,2],'height':4,'style':11,'label':'ROAD CHECKPOINT'} for _,_,_,p in route_data]
    reserved = [(*p['position'],*p['size']) for p in parks]
    reserved += [(1298,242,32,34),(222,638,8,26)]
    for _,_,_,p in route_data: reserved.append((p[0]+10,p[1]+10,8,8))
    buildings=[]

    def clear_rect(candidate,margin=2.8):
        rect=(*candidate['position'],*candidate['size'])
        if not(10+rect[2]/2<=rect[0]<=1324-rect[2]/2 and 12+rect[3]/2<=rect[1]<=852-rect[3]/2):return False
        if any(rects_overlap(rect,r,margin) for r in reserved):return False
        if any(rects_overlap(rect,(*b['position'],*b['size']),margin) for b in fixtures+network+legacy+buildings):return False
        for s in streets:
            if segment_rect_distance(s['from'],s['to'],rect)<s['width']/2+3-0.0001:return False
        for visitor in range(7):
            door=entrance(candidate,(visitor%3-1)*3.5,4+visitor//3*3.5)
            if any(rects_overlap((*door,0,0),(*b['position'],*b['size']),1) for b in fixtures+network+legacy+buildings):return False
        for other in legacy+buildings:
            for visitor in range(7):
                door=entrance(other,(visitor%3-1)*3.5,4+visitor//3*3.5)
                if rects_overlap((*door,0,0),rect,1):return False
        door=entrance(candidate,-3.5)
        if district_at(*door)!=candidate['district']:return False
        return True

    for l in landmarks[1:]:
        # Scale to the actual street-facing parcel; keep entrances human-readable.
        for scale in (1.65,1.5,1.4,1.25,1.1,1.0):
            b=lot(*l['position'],l['district'],l['label'],scale,l['yaw'],True)
            if clear_rect(b,1):
                b['label']=l['name'];buildings.append(b);break
        else:raise ValueError('Landmark blocked by street: '+l['name'])

    # Street-front lots use their street's direction, frontage and local setbacks.
    # Secondary rows are only used in large industrial/loading blocks.
    for si,street in enumerate(streets):
        a,b=street['from'],street['to'];length=math.dist(a,b)
        if length<22:continue
        dx,dy=(b[0]-a[0])/length,(b[1]-a[1])/length
        spacing=24 if street['kind']==3 else 29 if street['kind']==1 else 34
        count=max(1,int((length-12)/spacing))
        for side in (-1,1):
            for index in range(count):
                along=(index+.5)*length/count
                base=(a[0]+dx*along,a[1]+dy*along)
                for row in range(2 if street['kind']==4 else 1):
                    guess=(base[0]-dy*side*30,base[1]+dx*side*30)
                    if guess[0]<352 and guess[1]<374:continue
                    district=district_at(*guess)
                    if district<0:continue
                    variant=(si*17+index*31+(side+1)*5+row*11)%23
                    radial=math.sqrt(((guess[0]-704)/260)**2+((guess[1]-440)/220)**2)
                    art=district
                    if district==2 and radial>.7 and variant%4==0:
                        art=min((0,1,3,4),key=lambda d:math.dist(guess,centers[d]))
                    elif district!=2 and radial<1.35 and variant%3==0:art=2
                    elif district in (0,1) and 352<guess[1]<550 and variant%3==0:art=1 if district==0 else 0
                    elif district in (3,4) and 418<guess[1]<594 and variant%3==0:art=4 if district==3 else 3
                    label=housing[art] if variant%5<3 else labels[art][variant%8]
                    if art==1 and (guess[1]<572 or guess[0]>440) and label in ('FOUNDRY','OLD MILL'):label='REPAIR YARD'
                    if art==3 and guess[0]<1100 and label in ('CARGO TERMINAL','BONDED WAREHOUSE'):label='SHIP CHANDLER'
                    scale=(1.27+variant%4*.09) if art in (0,4) and radial>1.3 else 1.42+variant%4*.07
                    nw,nd,_=assets[art,label]['envelope']
                    scale=min(scale,26/nw,24/nd)
                    yaw=math.degrees(math.atan2(dy,dx))+(0 if side>0 else 180)
                    # AABBs deliberately protect collision at oblique facades.
                    c,s=abs(math.cos(math.radians(yaw))),abs(math.sin(math.radians(yaw)))
                    wx,wy=nw*scale*c+nd*scale*s,nw*scale*s+nd*scale*c
                    normal_extent=abs(dy)*wx/2+abs(dx)*wy/2
                    offset=street['width']/2+3.5+normal_extent+row*29
                    for setback in (0,3,6):
                        x,y=base[0]-dy*side*(offset+setback),base[1]+dx*side*(offset+setback)
                        if x<352 and y<374:continue
                        candidate=lot(x,y,art,label,scale,yaw)
                        if candidate['district']<0:continue
                        if clear_rect(candidate):buildings.append(candidate);break

    ordered=[]
    for d in range(5):
        lots=[b for b in buildings if b['district']==d]
        work=[b for b in lots if not b['housing']];homes=[b for b in lots if b['housing']]
        # Retain enough distinct addresses for all resident jobs without filling
        # the map with additional grids; small shop conversions fit existing lots.
        while len(work)<16 and len(homes)>20:
            old=min(homes,key=lambda b:math.dist(b['position'],centers[2]))
            shop=['LAUNDRY','MACHINE SHOP','CAFE','DOCK OFFICE','CLINIC'][old['art_district']]
            nw,nd,_=assets[old['art_district'],shop]['envelope']
            scale=min(old['scale'],old['footprint'][0]/nw,old['footprint'][1]/nd)
            new=lot(*old['position'],old['art_district'],shop,scale,old['yaw'])
            buildings[buildings.index(old)]=new;lots[lots.index(old)]=new;homes.remove(old);work.append(new)
        if len(work)<16 or len(homes)<20:raise ValueError(f'District {d}: only {len(work)} jobs / {len(homes)} homes')
        first=work[:16]+homes[:20];ordered.extend(first+[b for b in lots if b not in first])

    entrances=[entrance(b,(v%3-1)*3.5,4+v//3*3.5) for b in legacy+ordered for v in range(7)]
    dressing=[]
    def prop(p,size,height,style):
        if style in (3,5,6) and any(point_segment_distance(p,s['from'],s['to']) < s['width']/2+1 for s in streets):return
        if any(rects_overlap((*p,*size),(*b['position'],*b['size']),.8) for b in fixtures+network+legacy+ordered):return
        if any(rects_overlap((*q,0,0),(*p,*size),1.1) for q in entrances):return
        dressing.append({'position':p,'size':size,'height':height,'style':style,'district':district_at(*p)})
    for park in parks:
        x,y=park['position']
        for dx in (-12,12):
            for dy in (-12,12):prop([x+dx,y+dy],[1.2,1.2],7,3)
        for dx in (-8,8):prop([x+dx,y+8],[3,1],1.4,6)
    for i in range(6):prop([50+i*22,274],[3,1],1.4,6)
    for i in range(2):prop([222,632+i*14],[2,2],29 if i else 34,4)
    for i in range(12):prop([1290+i%2*11,226+i//2*5.5],[7,3],3+i%3,7)
    for i in range(18):
        prop([1344,48+i*44],[.7,.7],6,5)
        if i%3==0:prop([1344,66+i*44],[3,1],1.4,6)
    all_obstacles=fixtures+network+legacy+ordered+dressing

    def clear_point(p,radius=1.1):
        return 10<p[0]<1348 and 10<p[1]<854 and not any(rects_overlap((*p,0,0),(*b['position'],*b['size']),radius) for b in all_obstacles)

    duties=[]
    for district in range(5):
        candidates=[]
        for b in ordered:
            if b['district']!=district:continue
            for lateral in (-3.5,3.5):
                p=entrance(b,lateral,4.5)
                if district_at(*p)==district and clear_point(p) and all(math.dist(p,q['post'])>28 for q in duties):candidates.append(p)
        # Farthest-point sampling distributes all 24 posts, including garrisons.
        selected=[]
        for slot in range(24):
            p=max(candidates,key=lambda p:min((math.dist(p,q) for q in selected),default=math.dist(p,centers[district])))
            if any(math.dist(p,q)<16 for q in selected):raise ValueError(f'District {district} lacks dispersed posts')
            selected.append(p);candidates.remove(p)
        used_rests=[]
        for slot,post in enumerate(selected):
            nearby=sorted((p for p in candidates+selected if 32<math.dist(p,post)<160),key=lambda p:math.dist(post,p))
            if len(nearby)<4:raise ValueError(f'No duty stops for {district}/{slot}')
            supply=nearby[(slot*3)%min(10,len(nearby))]
            rest=next((p for p in nearby[(slot%5):]+nearby[:slot%5] if all(math.dist(p,q)>6 for q in used_rests)),nearby[-1])
            used_rests.append(rest)
            patrol=[]
            for i in range(3):
                options=[p for p in nearby if all(math.dist(p,q)>24 for q in patrol)]
                if not options:raise ValueError('Patrol lacks separated inspection stops')
                target=options[(slot+i*2)%min(8,len(options))]
                patrol.append(target)
            entries=[]
            for step in range(16):
                angle=step*math.pi/8
                p=[round(post[0]+math.cos(angle)*7,5),round(post[1]+math.sin(angle)*7,5)]
                if district_at(*p)==district and clear_point(p) and all(math.dist(p,q)>4 for q in selected):entries.append(p)
            if not entries:raise ValueError('No independent respawn entry')
            entry=entries[slot%len(entries)]
            kind=0 if slot<8 else 1 if slot<12 else 2 if slot<16 else 3 if slot<20 else 1
            duties.append({'district':district,'slot':slot,'kind':kind,'post':post,'entry':entry,'work':post,
                           'supply':supply,'rest':rest,'patrol':patrol})
    facilities=[]
    for d in range(5):
        for slot in (8,9,10,11):
            duty=duties[d*24+slot]
            facilities.append({'position':duty['post'],'size':[20,20],'district':d})
    # Small, distributed pieces of service furniture replace giant empty camp pads.
    props=list(dressing)
    for duty in duties:
        if duty['slot'] not in (8,12,14,16,18):continue
        p=duty['work'];neighbor=next((b for b in ordered if math.dist(b['position'],p)<28),None)
        if not neighbor:continue
        angle=math.radians(neighbor['yaw'])
        for lateral in (-5,5,8):
            q=[p[0]+math.cos(angle)*lateral,p[1]+math.sin(angle)*lateral]
            if clear_point(q,2) and all(math.dist(q,p)>3 for p in entrances) and all(math.dist(q,pt)>3 for other in duties for pt in [other['post'],other['entry'],other['supply'],other['rest'],*other['patrol']]):
                props.append({'position':[round(v,5) for v in q],'size':[2,2],'height':1.5,'style':7 if duty['kind']==3 else 9,'district':duty['district']})
                break
    for street in streets:
        length=math.dist(street['from'],street['to'])
        if length<45:continue
        dx=(street['to'][0]-street['from'][0])/length;dy=(street['to'][1]-street['from'][1])/length
        for i in range(max(1,int(length/62))):
            t=(i+.5)/max(1,int(length/62));offset=street['width']/2+1.8
            q=[round(street['from'][0]+dx*length*t-dy*offset,5),round(street['from'][1]+dy*length*t+dx*offset,5)]
            if q[0]<352 and q[1]<374:continue
            if not clear_point(q,1):continue
            if any(math.dist(q,p)<2 for p in entrances):continue
            if any(point_segment_distance(q,s['from'],s['to'])<s['width']/2+.7 for s in streets):continue
            if any(math.dist(q,pt)<4 for duty in duties for pt in [duty['post'],duty['entry'],duty['supply'],duty['rest'],*duty['patrol']]):continue
            if any(math.dist(q,p['position'])<6 for p in props):continue
            props.append({'position':q,'size':[.7,.7],'height':6,'style':5,'district':district_at(*q)})
    return {'version':2,'name':'Sinhang City','map_size':[1400,880],'urban_bounds':[8,8,1350,856],
            'districts':[{'id':i,'name':n,'center':list(centers[i])} for i,n in enumerate(names)],
            'routes':[{'from':a,'to':b,'points':p,'checkpoint':c} for a,b,p,c in route_data],
            'streets':streets,'parks':parks,'landmarks':landmarks,'buildings':ordered,'legacy_buildings':legacy,
            'quest_obstacles':fixtures,'network_obstacles':network,'duties':duties,'facilities':facilities,'props':props,
            'water':[{'position':[1375,440],'size':[50,880],'name':'SINHANG BAY'}]}
