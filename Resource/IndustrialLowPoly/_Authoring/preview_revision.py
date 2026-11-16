import bpy, sys, json, math
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
import capture_preview as P
ROOT=P.ROOT; OUT=ROOT/'Previews/Revision02'

def group(source,config,keys,spacing,action='H_Idle'):
    bpy.ops.wm.open_mainfile(filepath=str(ROOT/'Source'/(source+'.blend')),load_ui=False,use_scripts=False)
    cfg=json.loads((ROOT/'Documentation'/config).read_text(encoding='utf-8-sig'))
    original=next(o for o in bpy.context.scene.objects if o.type=='ARMATURE')
    for o in list(bpy.context.scene.objects): o.hide_set(True); o.hide_render=True
    rigs=[]
    for i,key in enumerate(keys):
        r=original.copy(); r.data=original.data.copy(); bpy.context.collection.objects.link(r); r.name='SHOW_'+key
        r.hide_set(False); r.hide_render=False; r.location.x=(i-(len(keys)-1)/2)*spacing
        for name in cfg['presets'][key]:
            src=bpy.data.objects[name]; o=src.copy(); bpy.context.collection.objects.link(o); o.name=key+'__'+name; o.parent=r; o.hide_set(False); o.hide_render=False
            for m in o.modifiers:
                if m.type=='ARMATURE': m.object=r
        P.setaction(r,bpy.data.actions[action]); rigs.append(r)
    P.frame(1); return rigs

def dogs():
    keys=['D_Rottweiler','D_Shepherd']; rigs=group('Dogs_Modular','DogAssembly.json',keys,1.0,'D_Idle')
    cam=P.setup(1500,1000); P.fit(cam,P.bounds(),(.65,-1.3,.48),1.15); P.render(OUT/'Dogs_Revised.png')
    for o in list(bpy.context.scene.objects):
        if o.type=='CAMERA':bpy.data.objects.remove(o,do_unlink=True)
    for r in rigs:P.setaction(r,bpy.data.actions['D_Walk'])
    cam=P.setup(900,600); pts=[]
    for f in [1,8,16,23,31]:P.frame(f);pts+=P.bounds()
    P.fit(cam,pts,(.8,-1.3,.45),1.14)
    for i in range(13):P.frame(1+30*i/12);P.render(OUT/'_DogWalk'/('%03d.png'%i))

def npcs():
    groups={
    'NPC_Districts':['NPC_Sinhang_Courier','NPC_Ironworks_FoundryWorker','NPC_Market_Vendor','NPC_Harbor_Dockworker','NPC_Highland_Medic'],
    'NPC_Factions':['NPC_Security_Garrison','NPC_Organization_Field','NPC_Smugglers_Field','NPC_Rangers_Field','NPC_Union_Garrison']}
    for dest,keys in groups.items():
        group('NPC_Districts','NPCDistrictAssembly.json',keys,.95)
        cam=P.setup(1600,900);P.fit(cam,P.bounds(),(.10,-1,.25),1.14);P.render(OUT/(dest+'.png'))
    rigs=group('NPC_Districts','NPCDistrictAssembly.json',['NPC_Sinhang_Courier','NPC_Ironworks_Mechanic','NPC_Highland_Medic'],1.05)
    item=bpy.data.objects['H_Accessory_Handset'].copy();bpy.context.collection.objects.link(item);item.parent=rigs[0];item.hide_set(False);item.hide_render=False
    for mod in item.modifiers:
        if mod.type=='ARMATURE':mod.object=rigs[0]
    for r,act in zip(rigs,['H_PhoneCall','H_WorkIdle','H_Talk']):P.setaction(r,bpy.data.actions[act])
    P.frame(16);cam=P.setup(1400,900);P.fit(cam,P.bounds(),(.32,-1,.23),1.18);P.render(OUT/'NPC_Routines.png')

def villages():
    cfg=json.loads((ROOT/'Documentation/VillageBuildings.json').read_text(encoding='utf-8-sig'))
    for district,records in cfg['districts'].items():
        bpy.ops.wm.open_mainfile(filepath=str(ROOT/'Source/Village_Expansion.blend'),load_ui=False,use_scripts=False)
        for o in bpy.context.scene.objects:o.hide_set(True);o.hide_render=True
        selected={'Sinhang':['RowHouse','Laundry','WaterOffice'],'Ironworks':['Foundry','RepairYard','WorkersHousing'],'Market':['MarketHall','Pharmacy','TradingHouse'],'Harbor':['CargoTerminal','ColdStorage','DispatchOffice'],'Highland':['FamilyHomes','Clinic','Cooperative']}[district]
        for i,short in enumerate(selected):
            name='V_'+district+'_'+short;root=bpy.data.objects[name];root.location=((i-1)*20,0,0)
            for o in bpy.context.scene.objects:
                if o.get('prefab')==name:o.hide_set(False);o.hide_render=False
        cam=P.setup(1800,950);P.fit(cam,P.bounds(),(.32,-1,.58),1.11);P.render(OUT/('Village_'+district+'.png'))

if __name__=='__main__':
    args=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else ['all']
    for name,func in [('dogs',dogs),('npcs',npcs),('villages',villages)]:
        if args[0] in ['all',name]:func()
    print('REVISION_PREVIEWS_COMPLETE',flush=True)