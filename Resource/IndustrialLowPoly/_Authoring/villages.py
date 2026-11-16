import bpy, math
from mathutils import Vector
import common as C
import village_geometry as G

# Physical dimensions in metres. Game layout units require an integration scale.
SPECS={
'Sinhang':[
('RowHouse','ROW HOUSE',10,6,2,'housing','flat'),('Laundry','LAUNDRY',6,6,1,'laundry','flat'),
('NeighborhoodShop','NEIGHBORHOOD SHOP',6,6,1,'shop','flat'),('Housing','HOUSING',10,8,3,'housing','flat'),
('Bakery','BAKERY',6,6,1,'bakery','gable'),('Workshop','WORKSHOP',10,6,1,'workshop','flat'),
('PostOffice','POST OFFICE',6,6,1,'post','flat'),('Grocery','GROCERY',6,6,1,'grocer','flat'),
('CommunityHall','COMMUNITY HALL',10,8,1,'hall','gable'),('Clinic','CLINIC',6,8,1,'clinic','flat'),
('WaterOffice','WATER OFFICE',6,6,1,'water','flat')],
'Ironworks':[
('Foundry','FOUNDRY',14,10,2,'foundry','gable'),('MachineShop','MACHINE SHOP',10,8,1,'machine','flat'),
('ToolDepot','TOOL DEPOT',10,8,1,'warehouse','flat'),('WorkersCanteen','WORKERS CANTEEN',10,8,1,'canteen','flat'),
('OldMill','OLD MILL',10,8,2,'mill','gable'),('RepairYard','REPAIR YARD',10,8,1,'repair','flat'),
('WorkersHousing','WORKERS HOUSING',14,8,3,'housing','flat'),('UnionOffice','UNION OFFICE',10,8,2,'union','flat')],
'Market':[
('MarketHall','MARKET HALL',14,10,1,'market','gable'),('Grocer','GROCER',6,6,1,'grocer','flat'),
('Cafe','CAFE',6,6,2,'cafe','flat'),('Pharmacy','PHARMACY',6,6,1,'pharmacy','flat'),
('Tailor','TAILOR',6,6,2,'tailor','flat'),('TradingHouse','TRADING HOUSE',10,8,3,'trading','flat'),
('Apartments','APARTMENTS',10,8,3,'apartment','flat'),('PostOffice','POST OFFICE',6,8,2,'post','flat')],
'Harbor':[
('CargoTerminal','CARGO TERMINAL',14,10,1,'cargo','flat'),('BondedWarehouse','BONDED WAREHOUSE',14,10,2,'warehouse','flat'),
('FishMarket','FISH MARKET',10,8,1,'fish','flat'),('DockOffice','DOCK OFFICE',6,8,2,'dockoffice','flat'),
('ColdStorage','COLD STORAGE',10,8,1,'cold','flat'),('ShipChandler','SHIP CHANDLER',6,8,1,'chandler','gable'),
('DockHousing','DOCK HOUSING',10,8,3,'housing','flat'),('DispatchOffice','DISPATCH OFFICE',6,8,2,'dispatch','flat')],
'Highland':[
('Clinic','CLINIC',6,8,1,'clinic','gable'),('Cooperative','COOPERATIVE',10,8,1,'cooperative','gable'),
('School','SCHOOL',10,8,2,'school','gable'),('CommunityHall','COMMUNITY HALL',10,8,1,'hall','gable'),
('Bakery','BAKERY',6,6,1,'bakery','gable'),('Workshop','WORKSHOP',10,6,1,'workshop','gable'),
('FamilyHomes','FAMILY HOMES',10,8,2,'family','gable'),('Library','LIBRARY',6,8,2,'library','gable')]}

def bounds(obs):
    bpy.context.view_layer.update()
    pts=[o.matrix_world@Vector(v) for o in obs if o.type=='MESH' for v in o.bound_box]
    return {'min':[round(min(v[i] for v in pts),4) for i in range(3)],'max':[round(max(v[i] for v in pts),4) for i in range(3)]}

def mechanisms():
    spec=[('root',(0,0,0),(0,0,.2),None),('boom',(0,0,1),(0,0,1.3),'root')]
    r=C.rig('SK_CheckpointBoom',spec,'AD_BOOM_V1')
    base=C.box('barrier_base',(0,0,.5),(.4,.42,1),'steel',.035); C.weights(base,'root'); C.bind(base,r)
    beam=[]
    for i in range(12): beam.append(C.box('strip',(.15+i*.25,0,1.12),(.25,.1,.14),'white' if i%2 else 'rust',.004))
    arm=C.join('V_Checkpoint_Boom',beam); C.weights(arm,'boom'); C.bind(arm,r)
    a=C.action(r,'V_BarrierOpen',31,lambda t,f:C.rotate(r.pose.bones['boom'],(0,-math.pi*.46*(t*t*(3-2*t)),0)))
    C.export('V_Checkpoint_Barrier',[r,base,arm],'Villages/Props',True,{'skeleton_id':'AD_BOOM_V1','mechanism':a.name,'grid_m':2})
    r.location=(32,0,0)
    for o in [r,base,arm]: o['prefab']='V_Checkpoint_Barrier'
    spec=[('root',(0,0,0),(0,0,.2),None),('door',(-.27,-.20,.9),(-.27,-.20,1.1),'root')]
    r=C.rig('SK_PhoneRelay',spec,'AD_RELAY_V1'); objs=[]
    for o in [C.box('relay_body',(0,0,.96),(.57,.42,1.55),'district_blue',.025),C.box('relay_foot',(0,0,.12),(.68,.53,.24),'concrete',.015),C.box('relay_panel',(0,-.23,1.1),(.48,.055,.78),'steel',.008),C.limb('relay_mast',(.15,.04,1.7),(.15,.04,3),.02,.01,'steel')]:
        C.weights(o,'root'); C.bind(o,r); objs.append(o)
    door=C.box('relay_door',(0,-.27,.98),(.54,.05,1.39),'district_blue',.014); C.weights(door,'door'); C.bind(door,r); objs.append(door)
    a=C.action(r,'V_RelayOpen',25,lambda t,f:C.rotate(r.pose.bones['door'],(0,0,-math.pi*.65*(t*t*(3-2*t)))))
    C.export('V_PhoneRelay',[r]+objs,'Villages/Props',True,{'skeleton_id':'AD_RELAY_V1','mechanism':a.name,'purpose':'rumour relay prop; power state is runtime-controlled'})
    r.location=(34,0,0)
    for o in [r]+objs: o['prefab']='V_PhoneRelay'

def build():
    C.reset(); G.init(); allbuildings={}; mapdata={}
    for di,(district,specs) in enumerate(SPECS.items()):
        records=[]
        for i,(short,label,w,d,floors,feature,roof) in enumerate(specs):
            name='V_'+district+'_'+short
            root,obs=G.create(name,label,district,w,d,floors,feature,roof)
            bb=bounds(obs)
            extra={'district':district,'game_building_label':label,'dimensions_m':[w,d,round(2.8*floors,2)],'bounds_m':bb,'entrance_m':[0,-d/2-.25,0],'wall_grid_m':2,'floors':floors,'feature':feature,'roof':roof}
            C.export(name,[root]+obs,'Villages/Buildings',extra=extra)
            records.append(dict(id=name,**extra)); root.location=((i%4)*23,di*58+(i//4)*19,0); allbuildings[name]=(root,obs)
        mapdata[district]=records
    # Drop-in wall pieces share the same two-metre seam and floor height.
    for district,(base,trim,accent,roofmat) in G.THEMES.items():
        for kind in ['solid','window','door','shop','garage']:
            src=G.wall(kind,base,accent); name='VM_'+district+'_'+kind.title()
            obj=G.copy(src,name,None); obj['prefab']=name
            C.export(name,[obj],'Villages/Modules',extra={'district':district,'module':'wall_'+kind,'dimensions_m':[2,.24,2.8],'connection_planes_m':{'left':[-1,0,0],'right':[1,0,0],'top':[0,0,2.8]}})
            obj.location=(len(C.CATALOG)*2.3,-20,0)
    mechanisms()
    for o in list(G.CACHE.values()): bpy.data.objects.remove(o,do_unlink=True)
    C.write_json('Documentation/VillageBuildings.json',{'version':2,'units':'metres; Blender Z up -Y front','wall_grid_m':2,'storey_height_m':2.8,'districts':mapdata,'layout_note':'Buildings are reusable prefabs, not a complete level. Convert game logical units to metres before placement. Full measured bounds include awnings, steps and side props. Do not use nominal wall footprint for collision. Doors are separate mesh objects within each prefab but not animated; use existing A_Door assets for functional entrances.'})
    C.save('Village_Expansion')