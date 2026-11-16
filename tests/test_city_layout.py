"""Headless geometry, navigation and dispersed duty checks; never build/view the game."""
from collections import Counter, deque
import hashlib
import importlib.util
import json
import math
from pathlib import Path
import unittest
import numpy as np

ROOT=Path(__file__).resolve().parents[1]
SPEC=importlib.util.spec_from_file_location('city_authoring',ROOT/'tools/prepare_city.py')
city=importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(city)
LAYOUT=json.loads((ROOT/'Resource/City/city-layout.json').read_text(encoding='utf-8'))
BUILDINGS=LAYOUT['buildings']+LAYOUT['legacy_buildings']
OBSTACLES=BUILDINGS+LAYOUT['quest_obstacles']+LAYOUT['props']+LAYOUT['water']+LAYOUT['network_obstacles']
def rect(b):return (*b['position'],*b['size'])
def segment_distance(a,b,c,d):
    def cross(x,y):return x[0]*y[1]-x[1]*y[0]
    ab=(b[0]-a[0],b[1]-a[1]);cd=(d[0]-c[0],d[1]-c[1]);ac=(c[0]-a[0],c[1]-a[1])
    den=cross(ab,cd)
    if abs(den)>.000001:
        t,u=cross(ac,cd)/den,cross(ac,ab)/den
        if 0<=t<=1 and 0<=u<=1:return 0
    return min(city.point_segment_distance(a,c,d),city.point_segment_distance(b,c,d),city.point_segment_distance(c,a,b),city.point_segment_distance(d,a,b))

class CityLayoutTests(unittest.TestCase):
    def test_saved_data_and_header_match_authoring(self):
        for path,text in city.outputs().items():self.assertEqual(path.read_text(encoding='utf-8-sig'),text)
        self.assertEqual(LAYOUT['resource_manifest_sha256'],hashlib.sha256((ROOT/'Resource/Runtime/manifest.json').read_bytes()).hexdigest())
    def test_continuous_districts_and_parks(self):
        self.assertEqual(city.district_at(704,440),2)
        for y in range(12,853,8):
            for x in range(12,1349,8):self.assertIn(city.district_at(x,y),range(5))
        for p in LAYOUT['parks']:self.assertEqual(city.district_at(*p['position']),p['district'])
    def test_hierarchy_oblique_curves_and_unequal_blocks(self):
        roads=LAYOUT['streets']
        self.assertEqual({s['kind'] for s in roads},set(range(5)))
        self.assertGreater(sum(abs(s['from'][0]-s['to'][0])>.1 and abs(s['from'][1]-s['to'][1])>.1 for s in roads)/len(roads),.35)
        self.assertGreater(len({round(math.dist(s['from'],s['to'])) for s in roads}),35)
        for name in ('Garden crescent','Freight diagonal','Old Town lane','Diagonal Exchange Avenue','Waterfront esplanade'):
            self.assertTrue(any(s['name']==name for s in roads))
    def test_diagonals_do_not_fill_their_bounding_rectangles(self):
        self.assertGreater(city.point_segment_distance((5,90),(0,0),(100,100)),50)
        self.assertEqual(city.segment_rect_distance((0,0),(100,100),(50,50,4,4)),0)
        self.assertGreater(city.segment_rect_distance((0,0),(100,100),(5,90,4,4)),50)
    def test_one_connected_street_network(self):
        roads=LAYOUT['streets'];seen={0};pending=[0]
        while pending:
            a=roads[pending.pop()]
            for i,b in enumerate(roads):
                if i not in seen and segment_distance(a['from'],a['to'],b['from'],b['to'])<=(a['width']+b['width'])/2+.001:
                    seen.add(i);pending.append(i)
        self.assertEqual(len(seen),len(roads),[roads[i]['name'] for i in range(len(roads)) if i not in seen])
    def test_job_home_contract_and_mixed_edges(self):
        for d in range(5):
            lots=[b for b in LAYOUT['buildings'] if b['district']==d]
            self.assertGreater(len(lots),40)
            self.assertTrue(all(not b['housing'] for b in lots[:16]))
            self.assertTrue(all(b['housing'] for b in lots[16:36]))
            self.assertGreater(sum(b['art_district']!=d for b in lots),0)
            self.assertTrue(all(city.district_at(*b['position'])==d for b in lots))
    def test_rotated_resource_bounds_and_sidewalk_clearance(self):
        manifest=json.loads((ROOT/'Resource/Runtime/manifest.json').read_text())
        bindings={b['model']:b for b in manifest['building_bindings']}
        bindings.update(manifest['city_assets'])
        for b in BUILDINGS:
            w,d,h=bindings[b['model']]['envelope'];scale=b['scale']
            c,s=abs(math.cos(math.radians(b['yaw']))),abs(math.sin(math.radians(b['yaw'])))
            for val,want in zip(b['size']+[b['height']],[(w*c+d*s)*scale,(w*s+d*c)*scale,h*scale]):self.assertAlmostEqual(val,want,delta=.00004)
        for b in LAYOUT['buildings']:
            for s in LAYOUT['streets']:
                gap=city.segment_rect_distance(s['from'],s['to'],rect(b))-s['width']/2
                self.assertGreaterEqual(gap,2.9999,(b['label'],b['position'],s['name'],gap))
    def test_parcels_do_not_overlap_each_other_or_quests(self):
        for i,b in enumerate(BUILDINGS):
            for other in BUILDINGS[i+1:]+LAYOUT['quest_obstacles']:
                self.assertFalse(city.rects_overlap(rect(b),rect(other)),(b['label'],b['position'],other['position']))
    def test_all_arrival_offsets_clear_props_and_buildings(self):
        for b in BUILDINGS:
            for v in range(7):
                p=city.entrance(b,(v%3-1)*3.5,4+v//3*3.5)
                for o in OBSTACLES:
                    self.assertFalse(city.rects_overlap((*p,0,0),rect(o),.8),(b['label'],b['position'],v,o['position']))
    def test_couriers_follow_streets_between_their_districts(self):
        for r in LAYOUT['routes']:
            self.assertLessEqual(len(r['points']),8)
            for a,b in zip(r['points'],r['points'][1:]):
                for t in np.linspace(0,1,80):
                    p=np.array(a)*(1-t)+np.array(b)*t
                    self.assertTrue(any(city.point_segment_distance(p,s['from'],s['to'])<=s['width']/2+.001 for s in LAYOUT['streets']))
                    self.assertIn(city.district_at(*p),{r['from'],r['to']})
    def test_distributed_roles_and_clear_duty_stops(self):
        self.assertEqual(len(LAYOUT['duties']),120)
        for d in range(5):
            duties=[p for p in LAYOUT['duties'] if p['district']==d];posts=[p['post'] for p in duties]
            self.assertEqual(Counter(p['kind'] for p in duties),{0:8,1:8,2:4,3:4})
            self.assertGreater(max(p[0] for p in posts)-min(p[0] for p in posts),180)
            self.assertGreater(max(p[1] for p in posts)-min(p[1] for p in posts),180)
            for p in posts:self.assertLessEqual(sum(math.dist(p,q)<40 for q in posts),3)
            for duty in duties:
                for p in [duty['post'],duty['entry'],duty['supply'],duty['rest'],*duty['patrol']]:
                    self.assertEqual(city.district_at(*p),d)
                    self.assertFalse(any(city.rects_overlap((*p,0,0),rect(b),1) for b in OBSTACLES),(d,duty['slot'],p))
                self.assertGreater(math.dist(duty['post'],duty['rest']),30)
                for i,p in enumerate(duty['patrol']):
                    for q in duty['patrol'][i+1:]:self.assertGreater(math.dist(p,q),24)
    def test_respawn_entries_are_free_when_all_posts_are_occupied(self):
        posts=[p['post'] for p in LAYOUT['duties']]
        for duty in LAYOUT['duties']:self.assertGreater(min(math.dist(duty['entry'],p) for p in posts),3)
        for i,a in enumerate(LAYOUT['duties']):
            for b in LAYOUT['duties'][i+1:]:
                if a['district']!=b['district']:self.assertGreater(math.dist(a['post'],b['post']),27.99)
    def test_distinct_accessible_landmarks(self):
        self.assertEqual(len({p['name'] for p in LAYOUT['landmarks']}),5)
        for l in LAYOUT['landmarks']:
            self.assertEqual(city.district_at(*l['position']),l['district'])
            if l['model']:self.assertTrue(any(b['landmark'] and b['position']==l['position'] for b in BUILDINGS))
            self.assertFalse(any(city.rects_overlap((*l['stop'],0,0),rect(b),.8) for b in OBSTACLES),l['name'])
    def test_navigation_reaches_addresses_and_duty_stops(self):
        blocked=np.zeros((220,350),dtype=np.bool_);xs=np.arange(350)*4+2;ys=np.arange(220)*4+2
        blocked[:,(xs<3.8)|(xs>1396.2)]=True;blocked[(ys<3.8)|(ys>876.2),:]=True
        for b in OBSTACLES:
            x,y=b['position'];w,h=b['size'];xi=np.where(np.abs(xs-x)<w/2+.8)[0];yi=np.where(np.abs(ys-y)<h/2+.8)[0]
            if len(xi) and len(yi):blocked[np.ix_(yi,xi)]=True
        buckets={}
        for i,b in enumerate(OBSTACLES):
            x,y=b['position'];w,h=b['size']
            for by in range(math.floor((y-h/2-.7)/40),math.floor((y+h/2+.7)/40)+1):
                for bx in range(math.floor((x-w/2-.7)/40),math.floor((x+w/2+.7)/40)+1):buckets.setdefault((bx,by),set()).add(i)
        edges={}
        def edge_clear(x,y,nx,ny):
            key=tuple(sorted((y*350+x,ny*350+nx)))
            if key not in edges:
                a,b=(xs[x],ys[y]),(xs[nx],ys[ny])
                indices=buckets.get((a[0]//40,a[1]//40),set())|buckets.get((b[0]//40,b[1]//40),set())
                edges[key]=all(city.segment_rect_distance(a,b,(*OBSTACLES[i]['position'],OBSTACLES[i]['size'][0]+1.4,OBSTACLES[i]['size'][1]+1.4))>.00001 for i in indices)
            return edges[key]
        first=(110,176);self.assertFalse(blocked[first]);reached=np.zeros_like(blocked);reached[first]=True;pending=deque([first])
        while pending:
            y,x=pending.popleft()
            for dy,dx in ((0,1),(0,-1),(1,0),(-1,0)):
                ny,nx=y+dy,x+dx
                if 0<=ny<220 and 0<=nx<350 and not blocked[ny,nx] and not reached[ny,nx] and edge_clear(x,y,nx,ny):reached[ny,nx]=True;pending.append((ny,nx))
        points=[city.entrance(b,-3.5) for b in BUILDINGS]
        points += [p for d in LAYOUT['duties'] for p in [d['post'],d['entry'],d['supply'],d['rest'],*d['patrol']]]
        boxes=np.array([rect(o) for o in OBSTACLES])
        for p in points:
            nearby=np.where((np.abs(boxes[:,0]-p[0])<boxes[:,2]/2+23)&(np.abs(boxes[:,1]-p[1])<boxes[:,3]/2+23))[0]
            cx,cy=int(p[0]/4),int(p[1]/4)
            candidates=[(x,y) for y in range(max(0,cy-4),min(220,cy+5)) for x in range(max(0,cx-4),min(350,cx+5)) if reached[y,x] and math.hypot(xs[x]-p[0],ys[y]-p[1])<=8]
            candidates.sort(key=lambda q:math.hypot(xs[q[0]]-p[0],ys[q[1]]-p[1]))
            self.assertTrue(any(all(city.segment_rect_distance(p,(xs[x],ys[y]),(*o['position'],o['size'][0]+1.4,o['size'][1]+1.4))>.00001 for o in (OBSTACLES[i] for i in nearby)) for x,y in candidates),p)
        # Neutral patrols/workers must reach their tasks without leaving their
        # district, which also prevents bypassing inter-district rumor checkpoints.
        areas=np.array([[city.district_at(x,y) for x in xs] for y in ys])
        for district in range(5):
            reached=np.zeros_like(blocked)
            center=LAYOUT['districts'][district]['center']
            open_cells=np.argwhere((~blocked)&(areas==district))
            root=min(open_cells,key=lambda q:math.hypot(xs[q[1]]-center[0],ys[q[0]]-center[1]))
            pending=deque([tuple(root)]);reached[tuple(root)]=True
            while pending:
                y,x=pending.popleft()
                for dy,dx in ((0,1),(0,-1),(1,0),(-1,0)):
                    ny,nx=y+dy,x+dx
                    if 0<=ny<220 and 0<=nx<350 and areas[ny,nx]==district and not blocked[ny,nx] and not reached[ny,nx] and edge_clear(x,y,nx,ny):
                        if any(city.district_at(xs[x]+(xs[nx]-xs[x])*t,ys[y]+(ys[ny]-ys[y])*t)!=district for t in (.25,.5,.75,1)):continue
                        reached[ny,nx]=True;pending.append((ny,nx))
            points=[p for d in LAYOUT['duties'] if d['district']==district for p in [d['post'],d['entry'],d['supply'],d['rest'],*d['patrol']]]
            for p in points:
                cx,cy=int(p[0]/4),int(p[1]/4)
                nearby=np.where((np.abs(boxes[:,0]-p[0])<boxes[:,2]/2+23)&(np.abs(boxes[:,1]-p[1])<boxes[:,3]/2+23))[0]
                candidates=[(x,y) for y in range(max(0,cy-4),min(220,cy+5)) for x in range(max(0,cx-4),min(350,cx+5)) if reached[y,x] and math.hypot(xs[x]-p[0],ys[y]-p[1])<=8]
                def clear(x,y):
                    q=(xs[x],ys[y]);steps=max(1,math.ceil(math.dist(p,q)/1.5))
                    if any(city.district_at(p[0]+(q[0]-p[0])*i/steps,p[1]+(q[1]-p[1])*i/steps)!=district for i in range(1,steps+1)):return False
                    return all(city.segment_rect_distance(p,q,(*boxes[i,:2],boxes[i,2]+1.4,boxes[i,3]+1.4))>.00001 for i in nearby)
                self.assertTrue(any(clear(x,y) for x,y in candidates),(district,p))
if __name__=='__main__':unittest.main()
