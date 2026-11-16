from pathlib import Path
import json,math
from PIL import Image,ImageDraw,ImageFont,ImageOps
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'Previews/City'
cat=json.loads((ROOT/'Documentation/CityAssetCatalog.json').read_text(encoding='utf-8-sig'))
def font(n,bold=False):return ImageFont.truetype('C:/Windows/Fonts/'+('malgunbd.ttf' if bold else 'malgun.ttf'),n)
BG='#182229';FG='#e3e8e8';MUTED='#9ab0b7';ACCENT='#d4ad73'
def text_fit(draw,xy,s,width,size=19,fill=FG,bold=False):
    f=font(size,bold)
    while draw.textbbox((0,0),s,font=f)[2]>width and size>11:size-=1;f=font(size,bold)
    draw.text(xy,s,font=f,fill=fill)
def sheet(name,title,subtitle,entries):
    cols=4;cw=356;ch=406;gap=16;margin=30;head=132;w=margin*2+cols*cw+(cols-1)*gap;h=head+math.ceil(len(entries)/cols)*(ch+gap)+24
    canvas=Image.new('RGB',(w,h),BG);d=ImageDraw.Draw(canvas);d.text((margin,25),title,font=font(31,True),fill=FG);d.text((margin,76),subtitle,font=font(17),fill=MUTED)
    for i,a in enumerate(entries):
        x=margin+(i%cols)*(cw+gap);y=head+(i//cols)*(ch+gap);d.rounded_rectangle((x,y,x+cw,y+ch),8,fill='#25323a')
        im=Image.open(OUT/(a['id']+'.png')).convert('RGB');im=ImageOps.fit(im,(cw-16,cw-16),method=Image.Resampling.LANCZOS);canvas.paste(im,(x+8,y+8))
        text_fit(d,(x+10,y+cw+1),a['id'],cw-20,18,bold=True)
        dims=a['lods'][0]['bounds']['size'];dim=' × '.join(f'{v:.2f}' for v in dims);tris=[v['triangles'] for v in a['lods']]
        d.text((x+10,y+cw+28),f'{dim}  |  LOD {tris[0]} / {tris[1]} tris',font=font(12),fill=MUTED)
    canvas.save(OUT/name)

old=[a for a in cat['assets'] if not a.get('order_group')];new=[a for a in cat['assets'] if a.get('order_group')]
build=[a for a in old if a['family'] in ['Buildings','Landmarks','Modules']]
sheet('01_Buildings.png','도시 건물·랜드마크','Blender 원본 렌더 · Z-up / -Y 정면 · 표기: W × D × H / 삼각형 수',build)
sheet('02_StreetAndWaterfront.png','가로·수변·생활 소품','기본 도시 주문 · 원본 모델별 미리보기 · 회색 인형은 1.75m 크기 비교용', [a for a in old if a not in build])
sheet('03_Curbs.png','추가 주문 — 경계석 12종','곡선·사선·T자 분기·차량 진입 턱 · 짧은 연결 모듈 · 높이 0.16 / 낮은 턱 0.055',[a for a in new if a['family']=='StreetModules'])
sheet('04_DutyProps.png','추가 주문 — 정비·운반·보행 소품 17종','정비 작업대·공구·설비함·운반 카트·하역 소품·안내판·자전거 거치대',[a for a in new if a['family']!='StreetModules'])
tiles=[('C_CentralExchange_Large.png','중앙 거래소'),('C_Ironworks_Foundry_Large.png','주물공장'),('C_Harbor_QuayCrane_Large.png','항만 크레인'),('C_Highland_CivicSchool_Large.png','시민 학교'),('Assembly_T_Branch_8m.png','T자 접속 모듈 연결'),('Assembly_ServiceBay.png','정비·운반 소품 조합')]
cw,ch,gap,margin=466,368,18,30;w=margin*2+cw*3+gap*2;h=144+ch*2+gap+46
im=Image.new('RGB',(w,h),BG);d=ImageDraw.Draw(im);d.text((margin,24),'SINHANG / 도시 리소스 v0.4',font=font(36,True),fill=FG);d.text((margin,80),'69종 · LOD 포함 GLB 138개 · 추가 주문 29종 · Blender 원본 2개',font=font(21),fill=ACCENT)
for i,(name,label) in enumerate(tiles):
    x=margin+(i%3)*(cw+gap);y=144+(i//3)*(ch+gap);d.rectangle((x,y,x+cw,y+ch),fill='#25323a')
    tile=Image.open(OUT/name).convert('RGB');tile=ImageOps.pad(tile,(cw-12,ch-46),method=Image.Resampling.LANCZOS,color='#a8b4b4');im.paste(tile,(x+6,y+6));d.text((x+12,y+ch-32),label,font=font(18,True),fill=FG)
d.text((margin,h-30),'모델·소품 미리보기입니다. 게임 월드 배치와 런타임 연결은 별도 통합 단계입니다.',font=font(15),fill=MUTED);im.save(OUT/'00_Overview.png')
index={'models':69,'per_model_pngs':69,'large_landmark_pngs':5,'assembly_pngs':5,'overview':'Previews/City/00_Overview.png','contact_sheets':['Previews/City/'+n for n in ['01_Buildings.png','02_StreetAndWaterfront.png','03_Curbs.png','04_DutyProps.png']],'reference_figure':'1.75m grey preview mannequin, not included in exported City assets.','capture_source':'Blender Cycles CPU; real delivered model materials. Contact sheets only arrange the rendered PNGs.','runtime_screenshots':False}
(ROOT/'Documentation/CityPreviewIndex.json').write_text(json.dumps(index,ensure_ascii=False,indent=2)+'\n',encoding='utf-8-sig',newline='\r\n')
print('CITY_CONTACT_SHEETS_COMPLETE',len(build),len(old)-len(build),12,len(new)-12)
