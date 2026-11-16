import math
from mathutils import Vector
import common as C

def tube_y(name,sections,mat,n=12,ids=None):
    verts=[]; faces=[]
    for y,xr,zr,z in sections:
        verts.extend([(xr*math.cos(i*math.tau/n),y,z+zr*math.sin(i*math.tau/n)) for i in range(n)])
    faces.append(tuple(reversed(range(n))))
    for j in range(len(sections)-1):
        for i in range(n): faces.append((j*n+i,j*n+(i+1)%n,(j+1)*n+(i+1)%n,(j+1)*n+i))
    faces.append(tuple((len(sections)-1)*n+i for i in range(n)))
    return C.mesh(name,verts,faces,mat,ids)

def patch(name,center,normal,width,height,mat,n=8):
    normal=Vector(normal).normalized(); u=normal.cross(Vector((0,0,1))).normalized(); v=u.cross(normal).normalized(); center=Vector(center)
    points=[tuple(center+u*width*.5*math.cos(i*math.tau/n)+v*height*.5*math.sin(i*math.tau/n)) for i in range(n)]
    return C.mesh(name,points,[tuple(range(n))],mat)

def band(name,a,b,rx,rz,thickness,mat):
    a,b=Vector(a),Vector(b); axis=(b-a).normalized(); u=Vector((1,0,0)); v=axis.cross(u).normalized(); n=12
    verts=[]
    for center,xr,zr in [(a,rx,rz),(b,rx,rz),(a,rx-thickness,rz-thickness),(b,rx-thickness,rz-thickness)]:
        verts.extend([tuple(center+u*xr*math.cos(i*math.tau/n)+v*zr*math.sin(i*math.tau/n)) for i in range(n)])
    faces=[]
    for i in range(n):
        j=(i+1)%n
        faces += [(i,j,n+j,n+i),(2*n+j,2*n+i,3*n+i,3*n+j),(j,i,2*n+i,2*n+j),(n+i,n+j,3*n+j,3*n+i)]
    return C.mesh(name,verts,faces,mat)

def build(part,rig,joints):
    for key,colour in [('fur_sable',(.57,.47,.32,1)),('fur_tan',(.62,.46,.29,1)),('fur_black',(.115,.12,.11,1))]:
        C.M[key].diffuse_color=colour
        C.M[key].node_tree.nodes.get('Principled BSDF').inputs['Base Color'].default_value=colour
    for breed in ['Rottweiler','Shepherd']:
        rott=breed=='Rottweiler'; fur='fur_black' if rott else 'fur_sable'
        n=12
        sections=[(.43,.105,.12,.55),(.28,.162 if rott else .139,.168,.55),(.04,.166 if rott else .145,.174,.562),(-.22,.179 if rott else .150,.184,.57),(-.39,.124,.15,.615)]
        ids=[0]
        for j in range(len(sections)-1):
            for i in range(n): ids.append(1 if not rott and j<3 and math.sin((i+.5)*math.tau/n)>.15 else 0)
        ids.append(0)
        body=tube_y('natural_canine_body',sections,[fur,'fur_black'],n,ids)
        torso=part('D_Torso_'+breed,[body],'Torso')
        for vert in torso.data.vertices:
            y=vert.co.y
            if y>.08: t=max(0,min(1,(.35-y)/.27)); values=[('pelvis',1-t),('spine',t)]
            else: t=max(0,min(1,(.08-y)/.36)); values=[('spine',1-t),('chest',t)]
            for bn,w in values:
                if w>0: (torso.vertex_groups.get(bn) or torso.vertex_groups.new(name=bn)).add([vert.index],w,'REPLACE')
        neck=C.limb('neck',(0,-.32,.598),(0,-.535,.735),(.137,.155),(.106,.118),fur,12)
        throat=C.ico('throat_tan',(0,-.427,.572),(.086,.075,.102),'fur_tan',1)
        part('D_Neck_'+breed,[neck,throat],'Neck','neck')
        skull=tube_y('canine_skull',[(-.455,.076,.085,.742),(-.535,.139 if rott else .119,.128,.748),(-.63,.145 if rott else .124,.122,.744),(-.715,.102 if rott else .084,.088,.727)],fur,12)
        face=[skull]
        for s in [-1,1]:
            x=s*(.128 if rott else .110); center=Vector((x,-.666,.776)); normal=Vector((s*.86,-.49,.1)).normalized()
            face.append(patch('small_almond_eye',center+normal*.004,normal,.031,.013,'black'))
            face.append(patch('brown_iris',center+normal*.0048,normal,.011,.009,'leather'))
            face.append(patch('pupil',center+normal*.0054,normal,.004,.007,'black'))
            if rott: face.append(patch('tan_marking',(s*.133,-.644,.806),(s*.8,-.4,.45),.032,.018,'fur_tan'))
        part('D_Head_'+breed,face,'Head','head')
        end=-.835 if rott else -.883
        muzzle=tube_y('muzzle',[(-.688,.097 if rott else .080,.060,.711),(-.764,.085 if rott else .065,.049,.703),(end,.063 if rott else .057,.040,.698)],'fur_black' if not rott else 'fur_tan',10)
        nose=C.ico('soft_nose',(0,end-.012,.705),(.062 if rott else .048,.029,.034),'black',2)
        lips=[muzzle,nose]
        for s in [-1,1]:
            lips.append(C.limb('lip_line',(s*(.071 if rott else .056),-.762,.661),(s*(.053 if rott else .039),end+.009,.660),.0025,.002,'black',5))
        part('D_Muzzle_'+breed,lips,'Muzzle','head')
        lower=tube_y('lower_jaw',[(-.669,.078,.022,.644),(-.76,.074 if rott else .053,.022,.642),(end+.022,.051 if rott else .036,.018,.642)],'fur_tan' if rott else 'fur_sable',10)
        mouth=C.box('oral_interior',(0,-.758,.658),(.082 if rott else .061,.113,.005),'black',.0008)
        part('D_Jaw_'+breed,[lower,mouth],'Jaw','jaw')
        ears=[]
        for side,s in [('L',1),('R',-1)]:
            if rott:
                verts=[(s*.086,-.533,.835),(s*.169,-.518,.818),(s*.162,-.604,.759),(s*.112,-.622,.782),(s*.091,-.546,.820),(s*.154,-.535,.808),(s*.149,-.602,.770)]
                faces=[(0,1,2,3),(4,6,5),(0,4,5,1),(1,5,6,2),(2,6,4,3),(3,4,0)]
            else:
                verts=[(s*.077,-.571,.824),(s*.161,-.529,.821),(s*.137,-.509,.971),(s*.113,-.539,.846),(s*.135,-.514,.950)]
                faces=[(0,1,2),(0,2,4,3),(3,4,2,1),(0,3,1)]
            ear=C.mesh('natural_ear',verts,faces,[fur,'leather'],[0,1]+[0]*(len(faces)-2)); C.weights(ear,'ear.'+side); ears.append(ear)
        part('D_Ears_'+breed,ears,'Ears')
        t1=C.limb('tail_base',(0,.405,.579),(0,.66,.49 if rott else .455),.043 if rott else .057,.032 if rott else .048,fur,8)
        t2=C.limb('tail_tip',(0,.66,.49 if rott else .455),(0,.88,.405 if rott else .292),.033 if rott else .048,.012,fur,8)
        C.weights(t1,'tail_01'); C.weights(t2,'tail_02'); part('D_Tail_'+breed,[t1,t2],'Tail')
        for kind in ['front','hind']:
            for side,s in [('L',1),('R',-1)]:
                a,b,c,d=joints[(kind,side)]
                radius=(.059 if kind=='front' else .068)*(1 if rott else .89)
                upper=[C.limb('upper_leg',a,b,(radius,radius*1.02),(.042,.044),fur,10)]
                if kind=='hind': upper.append(C.ico('haunch',(s*.154,.239,.45),(.068,.10,.116),fur,2))
                else: upper.append(C.ico('shoulder',(s*.16,-.295,.493),(.064,.087,.105),fur,2))
                part('D_'+kind.title()+'Upper_'+breed+'_'+side,upper,kind.title()+'Upper.'+side,kind+'_upper.'+side)
                lower=C.limb('lower_leg',b,c,(.044,.045),(.028,.030),'fur_tan',10)
                part('D_'+kind.title()+'Lower_'+breed+'_'+side,[lower],kind.title()+'Lower.'+side,kind+'_lower.'+side)
                # The pastern starts exactly at the lower bone endpoint. No detached feet.
                bridge=C.limb('pastern',c,d,(.030,.032),(.043,.036),'fur_tan',10)
                center=(d[0],d[1]+.026,.045)
                paw=C.ico('rounded_paw',center,(.057,.086,.044),'fur_tan',2)
                objects=[bridge,paw]
                for k in [-1,0,1]: objects.append(C.ico('short_nail',(d[0]+k*.022,d[1]-.046,.026),(.008,.013,.006),'black',1))
                part('D_'+kind.title()+'Paw_'+breed+'_'+side,objects,kind.title()+'Paw.'+side,kind+'_paw.'+side)
    collar=band('thin_collar',(0,-.481,.700),(0,-.502,.714),.115,.123,.006,'leather')
    buckle=C.box('collar_buckle',(.114,-.495,.716),(.008,.028,.020),'steel',.003)
    part('D_Accessory_Collar',[collar,buckle],'Collar','neck')
    harness=[]
    for y,z,rx,rz in [(-.19,.57,.191,.210),(.10,.561,.170,.181)]: harness.append(band('webbing',(0,y-.014,z),(0,y+.014,z),rx,rz,.007,'canvas'))
    harness.append(C.box('back_strap',(0,-.045,.773),(.032,.32,.013),'canvas',.004))
    harness.append(C.box('flat_handle',(0,-.045,.79),(.06,.095,.017),'leather',.004))
    part('D_Accessory_Harness',harness,'Harness','chest')
    presets={}
    for breed in ['Rottweiler','Shepherd']:
        keys=['D_'+slot+'_'+breed for slot in ['Torso','Neck','Head','Muzzle','Jaw','Ears','Tail']]
        keys += ['D_'+kind+segment+'_'+breed+'_'+side for kind in ['Front','Hind'] for segment in ['Upper','Lower','Paw'] for side in ['L','R']]
        keys+=['D_Accessory_Collar']
        presets['D_'+breed]=keys
        presets['D_'+breed+'_Working']=keys+['D_Accessory_Harness']
    return presets