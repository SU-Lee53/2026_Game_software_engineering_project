from pathlib import Path
import json,math,hashlib
import numpy as np
ROOT=Path(__file__).resolve().parents[1];P=ROOT/'Documentation/CityAssetCatalog.json';catalog=json.loads(P.read_text(encoding='utf-8-sig'));LAYOUT=ROOT.parent/'City/city-layout.json';raw=LAYOUT.read_bytes();city=json.loads(raw.decode('utf-8-sig'))

def write(p,d):p.write_text(json.dumps(d,ensure_ascii=False,indent=2)+'\n',encoding='utf-8-sig',newline='\r\n')
def rect(pos,size):
    x,y=pos;w,h=size;return np.array([[x-w/2,y-h/2],[x+w/2,y-h/2],[x+w/2,y+h/2],[x-w/2,y+h/2]])
def poly(asset,pos,yaw):
    b=asset['lods'][0]['bounds'];lo,hi=b['min'],b['max'];q=np.array([[lo[0],lo[1]],[hi[0],lo[1]],[hi[0],hi[1]],[lo[0],hi[1]]]);a=math.radians(yaw);r=np.array([[math.cos(a),-math.sin(a)],[math.sin(a),math.cos(a)]]);return q@r.T+pos[:2]
def intersects(a,b):
    if np.any(a.max(0)<=b.min(0)+1e-5) or np.any(b.max(0)<=a.min(0)+1e-5):return False
    for p in [a,b]:
        for i in range(len(p)):
            v=p[(i+1)%len(p)]-p[i];axis=np.array([-v[1],v[0]]);aa=a@axis;bb=b@axis
            if aa.max()<=bb.min()+1e-5 or bb.max()<=aa.min()+1e-5:return False
    return True
roads=[]
for road in city['streets']:
    a=np.array(road['from'],float);b=np.array(road['to'],float);u=(b-a)/max(np.linalg.norm(b-a),.001);n=np.array([-u[1],u[0]]);c=(a+b)/2;l=np.linalg.norm(b-a)/2+road['width']/2+3;w=road['width']/2+3
    roads.append(np.array([c-u*l-n*w,c+u*l-n*w,c+u*l+n*w,c-u*l+n*w]))
blocks=[rect(b['position'],b['size']) for b in city['buildings']];obstacles=[rect(b['position'],b['size']) for field in ['legacy_buildings','quest_obstacles','network_obstacles'] for b in city.get(field,[]) if 'position' in b and 'size' in b]
used=set();placed=[]
def safe(q,exclude=-1):
    if q.min(0)[0]<8 or q.max(0)[0]>1350 or q.min(0)[1]<8 or q.max(0)[1]>856:return False
    if any(intersects(q,r) for r in roads):return False
    if any(i!=exclude and intersects(q,r) for i,r in enumerate(blocks)):return False
    if any(intersects(q,r) for r in obstacles):return False
    if any(intersects(q,r) for r in placed):return False
    return True
plans={
'C_MixedUse_Corner_A':(2,(704,440)),'C_MixedUse_Corner_B':(2,(510,400)),'C_MixedUse_Shop_A':(2,(704,350)),'C_MixedUse_Shop_B':(0,(400,300)),
'C_Market_Office_A':(2,(750,500)),'C_Market_Office_B':(2,(640,450)),
'C_WorkshopResidence_A':(1,(420,580)),'C_WorkshopResidence_B':(1,(440,510)),
'C_ConvertedWarehouse_A':(3,(1000,330)),'C_ConvertedWarehouse_B':(3,(950,350)),
'C_RowHouse_A':(0,(250,300)),'C_RowHouse_B':(4,(1070,760)),'C_RowHouse_C':(1,(310,510))}
for asset in catalog['assets']:
    if asset.get('order_group')=='streets_and_duties_addition':continue
    ident=asset['id'];placement={'applied':False,'layout_sha256':hashlib.sha256(raw).hexdigest()}
    if ident in plans:
        district,target=plans[ident];candidates=sorted(enumerate(city['buildings']),key=lambda item:((item[1]['district']!=district),np.linalg.norm(np.array(item[1]['position'])-target)))
        for i,b in candidates:
            if i in used or b.get('landmark') or b['district']!=district:continue
            yaw=b['yaw'];q=poly(asset,b['position'],yaw)
            if not safe(q,i):continue
            asset['recommended_position']=[*b['position'],0];asset['recommended_yaw']=yaw;asset['replaces']=b['model'];used.add(i);placed.append(q)
            placement.update(mode='replace existing building lot',existing_building_index=i,existing_label=b['label'],district=district,clearance='Model bounds clear current building footprints, reserved quest/network footprints and road width plus 3 world units in this layout snapshot. Runtime/nav verification remains separate.');break
        else:placement.update(mode='district candidate not assigned',district=district,reason='No safe automatic lot candidate; choose an appropriate parcel during integration.')
    elif ident=='C_Exchange_ClockTower':
        asset['recommended_position']=[682,415,8];asset['recommended_yaw']=180;placement.update(mode='optional embedded module',parent_asset='C_CentralExchange',local_position=[0,3,8],duplicate_warning='Already included in the full exchange prefab; do not place both versions.')
    elif ident=='C_Ironworks_Stack':placement.update(mode='two independent instances',positions=[[222,632,0],[222,646,0]],quantity=2,note='Do not merge into the factory collider. Proposed coordinates come from the order; verify the rear service lane during integration.')
    elif asset['family']=='Waterfront':
        corner=ident.endswith('Corner');x=1348 if 'QuayEdge' in ident and corner else 1349.4 if 'QuayEdge' in ident else 1347.97 if 'Railing' in ident and corner else 1349 if 'Railing' in ident else 1347
        y=350 if corner else 242;z=-1.46 if 'QuayEdge' in ident else -.18 if 'Promenade' in ident else 0
        asset['recommended_position']=[x,y,z];asset['recommended_yaw']=90
        placement.update(mode='waterfront alignment example',note='All proposed XY envelopes stay on the inner side of x=1350. Align deck height and the existing water datum during integration; the local sample water height is not a command to change terrain.',coast_x=1350,placement_applied=False)
        asset['connections']={'grid_spacing':4,'local_deck_z':asset['notes'].get('local_land_ground_z',asset['notes'].get('local_walk_z',0)),'straight_sockets':[[-2,0,asset['notes'].get('local_land_ground_z',asset['notes'].get('local_walk_z',0))],[2,0,asset['notes'].get('local_land_ground_z',asset['notes'].get('local_walk_z',0))]],'turn_degrees':90 if corner else 0}
    elif ident.startswith(('C_BusStop','C_StreetSign','C_CrossingSignal')):
        v=ord(ident[-1])-65;target=[(704,440),(1144,264),(1100,704)][v];candidates=[]
        for road in city['streets']:
            a=np.array(road['from'],float);b=np.array(road['to'],float);length=np.linalg.norm(b-a)
            if length<35:continue
            u=(b-a)/length;n=np.array([-u[1],u[0]])
            for t in ([.15,.85] if ident.startswith('C_CrossingSignal') else [.30,.50,.70]):
                for side in [-1,1]:
                    normal=n*side;bb=asset['lods'][0]['bounds'];distance=road['width']/2+3+max(abs(bb['min'][1]),abs(bb['max'][1]))+.18;point=a+(b-a)*t+normal*distance;yaw=math.degrees(math.atan2(-normal[0],normal[1]))
                    candidates.append((float(np.linalg.norm(point-target)),point,yaw,road['name']))
        for _,point,yaw,name in sorted(candidates,key=lambda x:x[0]):
            q=poly(asset,point,yaw)
            if not safe(q):continue
            asset['recommended_position']=[round(float(point[0]),5),round(float(point[1]),5),0];asset['recommended_yaw']=round(yaw,5);placed.append(q);placement.update(mode='street-side candidate',street=name,clearance='keeps a 3-unit strip outside the carriageway; check stops, signals and pathfinding logic in integration');break
        else:placement.update(mode='street candidate requires integration selection')
    elif ident.startswith(('C_MarketStall','C_ServiceYard')):
        asset['recommended_position']=None;candidates=[]
        if ident.startswith('C_ServiceYard'):
            for facility in city['facilities']:
                if facility['district'] not in [1,3]:continue
                c=np.array(facility['position']);w,d=facility['size']
                for xx in [-w/2+4.0,w/2-4.0]:
                    for yy in [-d/2+4.0,d/2-4.0]:candidates.append((c+np.array([xx,yy]),'Service courtyard district '+str(facility['district'])))
        else:
            for park in city['parks']:
                if park['district'] not in [2,3]:continue
                c=np.array(park['position']);w,d=park['size']
                for xx in [-w*.25,w*.25,-w*.34,w*.34]:
                    for yy in [-d*.25,d*.25,-d*.34,d*.34]:candidates.append((c+np.array([xx,yy]),park['name']))
        for point,name in candidates:
            q=poly(asset,point,0)
            if not safe(q):continue
            if any(intersects(q,rect(p['position'],np.array(p['size'])+.3)) for p in city['props']):continue
            if any(intersects(q,rect(d[key],[2.4,2.4])) for d in city['duties'] for key in ['post','entry','work','supply','rest']):continue
            asset['recommended_position']=[float(point[0]),float(point[1]),0];asset['recommended_yaw']=0;placed.append(q);placement.update(mode='service courtyard corner' if ident.startswith('C_ServiceYard') else 'market plaza edge candidate',near=name,note='Unplaced advisory coordinate; preserves current road/sidewalk strip and avoids visible props and NPC duty points in this snapshot.');break
        else:placement.update(mode='market/service-yard integration staging',note='No safe automatic dressing coordinate; preserve current public paths and NPC work points.')
    else:placement.update(mode='order landmark anchor',note='Proposed by the order. Replace the current landmark and recheck the exact entrance, plaza and quest path during integration.')
    asset['placement']=placement
    for part in asset['moving_parts']:
        name=part.get('component',part['node']);part['component']=name;part['node']=ident+'__LOD0__'+name;part['lod1_node']=ident+'__LOD1__'+name
catalog['placement_snapshot']={'file':'Resource/City/city-layout.json','sha256':hashlib.sha256(raw).hexdigest(),'building_count':len(city['buildings']),'street_count':len(city['streets']),'note':'Advisory candidates only. No city layout, runtime pack or game code was changed.'}
write(P,catalog)
write(ROOT/'Documentation/CityPlacementCandidates.json',{'layout_snapshot':catalog['placement_snapshot'],'assets':[{'id':a['id'],'position':a['recommended_position'],'yaw':a['recommended_yaw'],'replaces':a['replaces'],'placement':a['placement']} for a in catalog['assets']]})
print('CITY_PLACEMENT_CANDIDATES',sum(a['recommended_position'] is not None for a in catalog['assets']),'of',len(catalog['assets']))