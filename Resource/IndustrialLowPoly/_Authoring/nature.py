import bpy, math, random
from mathutils import Vector
import common as C

def build():
    C.reset(); assets=[]; info=[]
    def animated(name,rig,meshes,act):
        rig.animation_data.action=act; bpy.context.scene.frame_set(1)
        obs=[rig]+meshes
        C.export(name,obs,'Nature',True,{'skeleton_id':rig['skeleton_id'],'action':act.name,'loop':True})
        assets.append(obs); C.hide(obs)
        info.append({'id':name,'action':act.name,'loop':True,'skeleton':rig['skeleton_id']})
    def static(name,objs):
        o=C.join(name,objs) if len(objs)>1 else objs[0]; o.name=name
        C.export(name,[o],'Nature'); assets.append([o]); C.hide([o]); return o
    for style in ['AshTree','PineTree','DeadTree']:
        rig=C.rig('SK_'+style,[('root',(0,0,0),(0,0,.2),None),('trunk_01',(0,0,.2),(.07,0,1.8),'root'),('trunk_02',(.07,0,1.8),(-.08,.03,3.6),'trunk_01'),('branch.L',(.03,0,2.1),(-1.0,.04,3.1),'trunk_02'),('branch.R',(.01,0,2.25),(.91,.12,3.05),'trunk_02')],'AD_'+style.upper()+'_V1')
        objs=[]
        for a,b,r1,r2,bn in [((0,0,0),(.07,0,1.8),.19,.11,'trunk_01'),((.07,0,1.8),(-.08,.03,3.65),.115,.035,'trunk_02')]:
            o=C.limb('trunk',a,b,r1,r2,'bark',7); C.weights(o,bn); objs.append(o)
        for s in [-1,1]:
            bn='branch.L' if s<0 else 'branch.R'
            for k in range(2):
                a=(.02,0,1.9+k*.45); b=(s*(.86+.17*k),.04+k*.28,2.8+k*.5)
                o=C.limb('branch',a,b,.067,.018,'bark',6); C.weights(o,bn); objs.append(o)
            o=C.limb('root_flare',(0,0,.21),(s*.35,.12,.015),.10,.025,'bark',6); C.weights(o,'root'); objs.append(o)
        if style=='AshTree':
            rng=random.Random(42)
            for i in range(12):
                a=i*2.399; r=.38+(i%3)*.32
                loc=(math.cos(a)*r,math.sin(a)*r*.8,2.85+rng.random()*.95)
                o=C.ico('crown',loc,(.58+rng.random()*.18,.49+rng.random()*.20,.47+rng.random()*.23),'leaf' if i%3 else 'leaf_dark',1)
                C.weights(o,'branch.L' if loc[0]<-.3 else ('branch.R' if loc[0]>.3 else 'trunk_02')); objs.append(o)
        elif style=='PineTree':
            for j,(z,r,h) in enumerate([(1.35,1.05,1.3),(2.1,.86,1.25),(2.8,.64,1.15),(3.4,.37,.85)]):
                o=C.ringmesh('needle_tier',[((0,0,z),r,r),((-.04,.02,z+h),.02,.02)],'leaf_dark' if j%2 else 'leaf',7)
                C.weights(o,'trunk_01' if j==0 else 'trunk_02'); objs.append(o)
        else:
            for i in range(6):
                a=(-.05,.02,2.6+i*.12); b=((-.4 if i%2 else .45),(-.4 if i%3 else .3),3.0+i*.16)
                o=C.limb('dead_twig',a,b,.025,.005,'bark',5); C.weights(o,'trunk_02'); objs.append(o)
        o=C.join('N_'+style,objs); C.bind(o,rig)
        def sway(t,f,rig=rig):
            p=t*2*math.pi
            C.rotate(rig.pose.bones['trunk_01'],(.009*math.sin(p),.014*math.sin(p),0))
            C.rotate(rig.pose.bones['trunk_02'],(.015*math.sin(p+.3),.025*math.sin(p+.3),0))
            C.rotate(rig.pose.bones['branch.L'],(.02*math.sin(p+.7),.024*math.sin(p+.7),0))
            C.rotate(rig.pose.bones['branch.R'],(.018*math.sin(p+1.1),.026*math.sin(p+1.1),0))
        act=C.action(rig,'N_'+style+'_Wind',121,sway,True)
        animated('N_'+style,rig,[o],act)
    for style,height,count in [('GrassClump',.38,18),('DryGrass',.46,15),('Reeds',.95,13),('Shrub',.72,16)]:
        rig=C.rig('SK_'+style,[('root',(0,0,0),(0,0,.05),None),('stem',(0,0,.05),(0,0,height*.5),'root'),('tip',(0,0,height*.5),(0,0,height),'stem')],'AD_'+style.upper()+'_V1')
        rng=random.Random(100+count); objs=[]
        for i in range(count):
            a=rng.random()*math.tau; r=rng.random()*.28
            x=math.cos(a)*r; y=math.sin(a)*r; h=height*(.65+rng.random()*.35)
            w=.022 if style=='Reeds' else (.085 if style=='Shrub' else .035)
            dx=math.cos(a)*w; dy=math.sin(a)*w
            o=C.mesh('blade',[(x-dx,y-dy,0),(x+dx,y+dy,0),(x+dx*.5+math.cos(a)*.07,y+dy*.5,h*.65),(x+math.cos(a)*.14,y+math.sin(a)*.11,h)],[(0,1,2),(0,2,3)],'rope' if style=='DryGrass' else ('leaf' if style=='Shrub' else 'grass'))
            for v in o.data.vertices:
                t=max(0,min(1,v.co.z/height))
                for bn,weight in [('stem',1-t),('tip',t)]:
                    if weight>0: (o.vertex_groups.get(bn) or o.vertex_groups.new(name=bn)).add([v.index],weight,'REPLACE')
            objs.append(o)
            if style=='Reeds':
                cat=C.limb('seedhead',(x+math.cos(a)*.14,y+math.sin(a)*.11,h*.80),(x+math.cos(a)*.14,y+math.sin(a)*.11,h),.025,.018,'bark',5); C.weights(cat,'tip'); objs.append(cat)
        o=C.join('N_'+style,objs); C.bind(o,rig)
        def sway(t,f,rig=rig):
            p=t*math.tau
            C.rotate(rig.pose.bones['stem'],(.04*math.sin(p),.055*math.sin(p),0))
            C.rotate(rig.pose.bones['tip'],(.07*math.sin(p+.7),.09*math.sin(p+.7),0))
        act=C.action(rig,'N_'+style+'_Wind',91,sway,True); animated('N_'+style,rig,[o],act)
    for i,scale in enumerate([(.28,.23,.20),(.66,.49,.43),(1.1,.8,.65)]):
        o=C.ico('N_Rock_'+str(i+1),(0,0,scale[2]*.55),scale,'concrete',1)
        rng=random.Random(500+i)
        for v in o.data.vertices:
            v.co.x*=.88+rng.random()*.24; v.co.y*=.88+rng.random()*.24
            if v.co.z<0: v.co.z=0
        static('N_Rock_'+str(i+1),[o])
    static('N_Rubble',[C.ico('chunk',(math.sin(i*2.4)*.55,math.cos(i*2.4)*.45,.06+(.1 if i%3 else .17)),(.15+.03*(i%3),.13,.14),'brick' if i%2 else 'concrete',1) for i in range(11)])
    static('N_Log',[C.limb('log',(-.75,0,.18),(.75,0,.18),.17,.15,'bark',8),C.limb('cut',(-.757,0,.18),(-.753,0,.18),.14,.14,'wood',8)])
    for mat in ['soil','grass','mud','asphalt']:
        verts=[(-1,-1,0),(1,-1,0),(1,1,0),(-1,1,0)]
        static('N_Ground_'+mat.title()+'_2x2',[C.mesh('ground',verts,[(0,1,2,3)],mat)])
    # Four metre embankment: edges match flat ground except for the raised far edge.
    static('N_Embankment_2x2',[C.mesh('slope',[(-1,-1,0),(1,-1,0),(1,1,.65),(-1,1,.65)],[(0,1,2,3)],'soil')])
    for name in ['Water','CanalWater']:
        specs=[('root',(0,0,-.15),(0,0,-.05),None)]; verts=[]; faces=[]
        for j in range(5):
            for i in range(5):
                x=-1+i*.5; y=-1+j*.5; verts.append((x,y,0))
                specs.append(('wave_%d_%d'%(i,j),(x,y,-.01),(x,y,.09),'root'))
        for j in range(4):
            for i in range(4):
                k=j*5+i; faces.append((k,k+1,k+6,k+5))
        rig=C.rig('SK_'+name,specs,'AD_'+name.upper()+'_V1')
        o=C.mesh('N_'+name+'_2x2',verts,faces,'water')
        for j in range(5):
            for i in range(5):
                g=o.vertex_groups.new(name='wave_%d_%d'%(i,j)); g.add([j*5+i],1,'REPLACE')
        C.bind(o,rig)
        def ripple(t,f,rig=rig):
            for j in range(5):
                for i in range(5):
                    x=-1+i*.5; y=-1+j*.5
                    z=.012*math.sin(math.pi*x+math.pi*y+t*math.tau)+.006*math.sin(2*math.pi*x-math.pi*y-t*math.tau)
                    C.translate(rig.pose.bones['wave_%d_%d'%(i,j)],(0,0,z))
        act=C.action(rig,'N_'+name+'_Ripple',61,ripple,True)
        animated('N_'+name+'_2x2',rig,[o],act)
    # Authoring scene: spread assets without changing their exported origins.
    for i,obs in enumerate(assets):
        offset=Vector(((i%5)*2.5,(i//5)*2.8,0))
        for o in obs:
            o.hide_set(False); o.hide_render=False
            if not o.parent: o.location+=offset
    C.save('Nature_And_Water'); C.preview('Nature_Kit',(5,4.3,1),15)
    C.write_json('Documentation/NatureAssembly.json',{'ground_grid_m':2.0,'wind':'per-asset skeletal loops; same rest-space origin','water':'2x2m; 25-bone wave grid; periodic boundary displacements; synchronise clip phase across adjacent tiles','materials':'Textures/*_BaseColor.png, *_Roughness.png, *_Normal.png; seamless periodic generation; normal maps are OpenGL (+Y), tangent-space','water_transparency':'alpha 0.84, double-sided; sorting must be supported by the renderer','actions':info,'static_assets':['Rock_1','Rock_2','Rock_3','Rubble','Log','Ground_Soil','Ground_Grass','Ground_Mud','Ground_Asphalt','Embankment']})