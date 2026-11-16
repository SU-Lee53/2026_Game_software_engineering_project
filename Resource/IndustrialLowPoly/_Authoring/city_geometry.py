import bpy,math,json
from pathlib import Path
from mathutils import Vector
import common as C
ROOT=C.ROOT
ATLAS_TILES=['Window','OfficeWindow','Shutter','ShopWindow','EXCHANGE','SHOP','WORKSHOP','CAFE','OFFICE','SCHOOL','BUS','HARBOR','MARKET','IRONWORKS','GARDENS','SINHANG']

def init_materials():
    with bpy.data.libraries.load(str(ROOT/'Source/Architecture_And_Props.blend'),link=False) as (src,dst):
        dst.materials=[n for n in src.materials if n.startswith('MAT_')]
    C.M.clear()
    for mat in bpy.data.materials:
        if mat.name.startswith('MAT_'):C.M[mat.name.removeprefix('MAT_')]=mat
    for key,rgb in [('city_stone',(.46,.47,.43)),('city_cream',(.64,.60,.49)),('city_teal',(.23,.35,.35)),('city_red',(.52,.20,.15)),('city_green',(.24,.44,.32)),('city_ink',(.075,.10,.11)),('white',(.82745,.78431,.68235)),('orange',(.64314,.46667,.23137)),('cloth_blue',(.27451,.34118,.38039)),('canvas',(.36078,.38431,.31373))]:
        mat=bpy.data.materials.new('MAT_'+key);mat.use_nodes=True;mat.diffuse_color=(*rgb,1);bs=mat.node_tree.nodes.get('Principled BSDF');bs.inputs['Base Color'].default_value=(*rgb,1);bs.inputs['Roughness'].default_value=.94;C.M[key]=mat

def atlas():
    # Render a single 256px atlas with Blender geometry and built-in Bfont.
    # Broad flat cells and a 3px gutter avoid the old directional texture noise.
    def mat(key):
        rgb=C.M[key].diffuse_color[:3];m=bpy.data.materials.new('ATLAS_'+key);m.use_nodes=True;m.node_tree.nodes.clear();e=m.node_tree.nodes.new('ShaderNodeEmission');e.inputs[0].default_value=(*rgb,1);out=m.node_tree.nodes.new('ShaderNodeOutputMaterial');m.node_tree.links.new(e.outputs[0],out.inputs[0]);return m
    mats={key:mat(key) for key in ['steel','glass','white','wood','black','city_cream','city_ink','cloth_blue','canvas']}
    def rect(x,y,w,h,key,z=0):
        o=C.mesh('atlas_rect',[(x,y,z),(x+w,y,z),(x+w,y+h,z),(x,y+h,z)],[(0,1,2,3)],'steel');o.data.materials.clear();o.data.materials.append(mats[key]);return o
    for i,label in enumerate(ATLAS_TILES):
        x=(i%4)*64;y=(3-i//4)*64
        rect(x,y,64,64,'steel')
        if i<4:
            rect(x+4,y+4,56,56,'white' if i==2 else 'city_ink',.01)
            rect(x+7,y+7,50,50,'glass' if i!=2 else 'wood',.02)
            if i==0:
                rect(x+30,y+7,4,50,'white',.03);rect(x+7,y+30,50,4,'white',.03)
            elif i==1:
                for xx in [x+23,x+40]:rect(xx,y+7,3,50,'city_ink',.03)
                rect(x+7,y+31,50,3,'city_ink',.03)
            elif i==2:
                rect(x+14,y+7,4,50,'city_ink',.03);rect(x+46,y+7,4,50,'city_ink',.03)
            else:
                rect(x+29,y+7,4,50,'city_ink',.03);rect(x+7,y+21,50,3,'city_ink',.03);rect(x+10,y+10,15,8,'canvas',.04)
        else:
            rect(x+3,y+3,58,58,'city_ink',.01);rect(x+5,y+5,54,1,'city_cream',.02);rect(x+5,y+58,54,1,'city_cream',.02)
            curve=bpy.data.curves.new('AtlasType','FONT');curve.body=label;curve.align_x='CENTER';curve.align_y='CENTER';curve.size=11
            o=bpy.data.objects.new('Atlas_'+label,curve);bpy.context.collection.objects.link(o);o.location=(x+32,y+33,.05);o.data.materials.append(mats['city_cream']);bpy.context.view_layer.update();factor=min(1,53/max(o.dimensions.x,.01));o.scale=(factor,factor,factor)
    bpy.ops.object.camera_add(location=(128,128,300));cam=bpy.context.object;cam.rotation_euler=(0,0,0);cam.data.type='ORTHO';cam.data.ortho_scale=256;cam.data.clip_end=1000
    scene=bpy.context.scene;scene.camera=cam;scene.render.engine='CYCLES';scene.cycles.samples=1;scene.render.resolution_x=256;scene.render.resolution_y=256;scene.render.resolution_percentage=100;scene.render.image_settings.file_format='PNG';scene.render.image_settings.color_mode='RGBA';scene.render.image_settings.color_depth='8';scene.view_settings.view_transform='Standard';scene.view_settings.look='None'
    path=ROOT/'Textures/City/City_SharedAtlas.png';path.parent.mkdir(parents=True,exist_ok=True);scene.render.filepath=str(path);bpy.ops.render.render(write_still=True)
    bpy.ops.object.select_all(action='SELECT');bpy.ops.object.delete(use_global=False)
    image=bpy.data.images.load(str(path),check_existing=True);image.name='City_SharedAtlas';image.pack()
    m=bpy.data.materials.new('MAT_city_atlas');m.use_nodes=True;m.diffuse_color=(.36,.43,.45,1);bs=m.node_tree.nodes.get('Principled BSDF');bs.inputs['Roughness'].default_value=.94
    tex=m.node_tree.nodes.new('ShaderNodeTexImage');tex.image=image;tex.interpolation='Linear';m.node_tree.links.new(tex.outputs['Color'],bs.inputs['Base Color']);C.M['city_atlas']=m

class Maker:
    def __init__(self,ident,lod):
        self.ident=ident;self.lod=lod;self.geo={};self.group='Structure';self.doors=[];self.colliders=[];self.walkable=[];self.details=[];self.moving=[];self.meta={}
    def add(self,vs,fs,mat='concrete',uv=None):
        g=self.geo.setdefault(self.group,{'v':[],'f':[],'m':[],'i':[],'uv':[]});base=len(g['v']);g['v']+=list(vs)
        if mat not in g['m']:g['m'].append(mat)
        g['f'] += [tuple(base+x for x in f) for f in fs];g['i'] += [g['m'].index(mat)]*len(fs)
        g['uv'] += uv if uv is not None else [None]*len(fs)
    def box(self,c,s,mat='concrete'):
        x,y,z=c;w,d,h=[v/2 for v in s]
        vs=[(x+a*w,y+b*d,z+k*h) for a,b,k in [(-1,-1,-1),(1,-1,-1),(1,1,-1),(-1,1,-1),(-1,-1,1),(1,-1,1),(1,1,1),(-1,1,1)]]
        self.add(vs,[(3,2,1,0),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7),(4,5,6,7)],mat)
    def beam(self,a,b,r,mat='steel',n=None,r2=None):
        n=n or (8 if self.lod==0 else 4);a,b=Vector(a),Vector(b);axis=(b-a).normalized();u=axis.cross(Vector((0,1,0)))
        if u.length<.01:u=axis.cross(Vector((1,0,0)))
        u.normalize();v=axis.cross(u).normalized();r2=r if r2 is None else r2
        vs=[tuple(c+u*rr*math.cos(i*math.tau/n)+v*rr*math.sin(i*math.tau/n)) for c,rr in [(a,r),(b,r2)] for i in range(n)]
        self.add(vs,[tuple(reversed(range(n))),tuple(range(n,2*n))]+[(i,(i+1)%n,n+(i+1)%n,n+i) for i in range(n)],mat)
    def prism(self,poly,z0,z1,mat='brick'):
        n=len(poly);self.add([(x,y,z) for z in [z0,z1] for x,y in poly],[tuple(reversed(range(n))),tuple(range(n,2*n))]+[(i,(i+1)%n,n+(i+1)%n,n+i) for i in range(n)],mat)
    def panel(self,c,w,h,normal=(0,-1,0),tile='Window'):
        n=Vector(normal).normalized();right=Vector((-n.y,n.x,0));up=Vector((0,0,1));c=Vector(c)
        vs=[tuple(c+right*ww*w/2+up*hh*h/2) for ww,hh in [(-1,-1),(1,-1),(1,1),(-1,1)]]
        i=ATLAS_TILES.index(tile);x=(i%4)*64;y=(3-i//4)*64;u0,v0=(x+3)/256,(y+3)/256;u1,v1=(x+61)/256,(y+61)/256
        self.add(vs,[(0,1,2,3)],'city_atlas',[[(u0,v0),(u1,v0),(u1,v1),(u0,v1)]])
    def door(self,pos,normal=(0,-1,0),width=1.25,height=2.3,role='main'):
        p=Vector(pos);n=Vector(normal);self.panel(p+n*.035+Vector((0,0,height/2)),width,height,normal,'ShopWindow')
        self.doors.append({'role':role,'threshold':list(pos),'outward_normal':list(normal),'clear_width':width,'clear_height':height,'approach':list(p+n*1.4),'interior':False})
    def collision(self,c,s,role='solid'):
        self.colliders.append({'center':list(c),'size':list(s),'role':role})
    def gable(self,w,d,z,rise,mat='rust'):
        self.add([(-w/2,-d/2,z),(0,-d/2,z+rise),(w/2,-d/2,z),(-w/2,d/2,z),(0,d/2,z+rise),(w/2,d/2,z)],[(0,3,4,1),(1,4,5,2),(0,1,2),(5,4,3)],mat)
    def finish(self):
        root=bpy.data.objects.new(self.ident+('__LOD1' if self.lod else ''),None);bpy.context.collection.objects.link(root);root['asset_id']=self.ident;root['lod']=self.lod;root['axis_up']='Z';root['forward']='-Y';root['units']='world units; scale 1';obs=[]
        for group,g in self.geo.items():
            name=self.ident+'__LOD'+str(self.lod)+'__'+group;o=C.mesh(name,g['v'],g['f'],g['m'],g['i']);uv=o.data.uv_layers.active
            for p,values in zip(o.data.polygons,g['uv']):
                if values:
                    for li,xy in zip(p.loop_indices,values):uv.data[li].uv=xy
            o.parent=root;o['city_component']=group;obs.append(o)
        return root,obs

def arch(m,x,y,width=5.2,spring=2.3,rise=1.0,top=3.7,depth=.35,mat='city_stone'):
    n=8 if m.lod==0 else 4
    for j in range(n):
        a=math.pi-j*math.pi/n;b=math.pi-(j+1)*math.pi/n
        x0=x+width/2*math.cos(a);x1=x+width/2*math.cos(b);z0=spring+rise*math.sin(a);z1=spring+rise*math.sin(b)
        vs=[(xx,yy,zz) for yy in [y-depth/2,y+depth/2] for xx,zz in [(x0,z0),(x1,z1),(x1,top),(x0,top)]]
        m.add(vs,[(3,2,1,0),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)],mat)

def clock(m,c,r=1.0,normal=(0,-1,0)):
    c=Vector(c);n=Vector(normal);right=Vector((-n.y,n.x,0));up=Vector((0,0,1));count=16 if m.lod==0 else 8
    vs=[tuple(c+right*r*math.cos(i*math.tau/count)+up*r*math.sin(i*math.tau/count)) for i in range(count)];m.add(vs,[tuple(range(count))],'white')
    if m.lod==0:
        for i in range(12):
            a=i*math.tau/12;direction=right*math.sin(a)+up*math.cos(a);tangent=right*math.cos(a)-up*math.sin(a)
            p=c+n*.008+direction*(r*.83);m.add([tuple(p+direction*d+tangent*t) for d,t in [(-.06,-.025),(-.06,.025),(.06,.025),(.06,-.025)]],[(0,1,2,3)],'city_ink')
    for angle,length in [(-math.pi/3,.55),(math.pi/3,.76)]:
        direction=right*math.sin(angle)+up*math.cos(angle);tangent=right*math.cos(angle)-up*math.sin(angle);p=c+n*.018
        m.add([tuple(p+tangent*.035),tuple(p-tangent*.035),tuple(p+direction*(r*length)-tangent*.035),tuple(p+direction*(r*length)+tangent*.035)],[(0,1,2,3)],'city_ink')

def facade(m,w,d,floors,ground=3.4,storey=3.0,base='brick',accent='city_stone',corner=0,commercial=False,roof='flat'):
    h=ground+(floors-1)*storey
    poly=[(-w/2,-d/2),(w/2-corner,-d/2),(w/2,-d/2+corner),(w/2,d/2),(-w/2,d/2)] if corner else [(-w/2,-d/2),(w/2,-d/2),(w/2,d/2),(-w/2,d/2)]
    m.prism(poly,0,h,base)
    if corner:
        m.collision((-corner/2,0,h/2),(w-corner,d,h),'building main volume')
        for j in range(4):
            dx=corner/4;y0=-d/2+(j+1)*dx;m.collision((w/2-corner+(j+.5)*dx,(y0+d/2)/2,h/2),(dx,d/2-y0,h),'chamfered corner approximation')
        m.prism(poly,0,.36,'city_stone')
    else:
        m.collision((0,0,h/2),(w,d,h),'building shell; no interior navigation');m.box((0,0,.18),(w+.12,d+.12,.36),'city_stone')
    # Layer bands are geometry, not a high-frequency image pattern.
    for floor in range(floors):
        z=ground+floor*storey
        if not corner:m.box((0,0,z),(w+.14,d+.14,.15),accent)
        else:
            m.box((-corner/2,-d/2-.02,z),(w-corner,.14,.15),accent);m.box((w/2+.02,corner/2,z),(.14,d-corner,.15),accent)
    m.group='Facade'
    for side in ['front','rear','left','right']:
        span=w if side in ['front','rear'] else d;count=max(2,int(span/3.1));spacing=(span-2)/count
        normal={'front':(0,-1,0),'rear':(0,1,0),'left':(-1,0,0),'right':(1,0,0)}[side]
        for floor in range(floors):
            z0=0 if floor==0 else ground+(floor-1)*storey;fh=ground if floor==0 else storey
            for j in range(count):
                a=-span/2+1+spacing*(j+.5)
                if side=='front' and abs(a)<1.3 and floor==0:continue
                if corner and ((side=='front' and a>w/2-corner-.75) or (side=='right' and a<-d/2+corner+.75)):continue
                if side=='front':pos=(a,-d/2-.015,z0+fh*.52)
                elif side=='rear':pos=(a,d/2+.015,z0+fh*.52)
                elif side=='left':pos=(-w/2-.015,a,z0+fh*.52)
                else:pos=(w/2+.015,a,z0+fh*.52)
                windowwidth=min(1.5,spacing*.72);windowheight=1.65
                if floor==0 and commercial:windowwidth=min(2.5,spacing*.86);windowheight=2.4
                m.panel(pos,windowwidth,windowheight,normal,'ShopWindow' if floor==0 and commercial else ('OfficeWindow' if floors>=6 else 'Window'))
                if not m.lod and side=='front' and floor>0:m.box((a,-d/2-.095,pos[2]-windowheight/2-.035),(windowwidth+.14,.22,.09),'city_stone')
    m.group='Structure'
    m.door((0,-d/2-.075,0))
    if corner:
        p=(w/2-corner/2,-d/2+corner/2,0);m.door(p,(.70710678,-.70710678,0),1.4,2.4,'corner shop')
    if roof=='gable':m.gable(w+.3,d+.3,h+.12,1.25,'rust')
    else:
        m.box((0,0,h+.13),(w+.2,d+.2,.26),'steel')
        for y in [-d/2,d/2]:m.box((0,y,h+.44),(w+.2,.16,.50),accent)
        for x in [-w/2,w/2]:m.box((x,0,h+.44),(.16,d,.50),accent)
    return h