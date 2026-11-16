from pathlib import Path
import json,sys,html
from PIL import Image,ImageDraw,ImageFont,ImageOps
sys.path.insert(0,str(Path(__file__).resolve().parent))
import revision_metadata
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'Previews/Revision02'
frames=[Image.open(p).convert('RGB') for p in sorted((OUT/'_DogWalk').glob('*.png'))]
assert len(frames)==13
# Fixed palette across frames avoids colour flicker in the exported GIF.
palette=frames[0].quantize(colors=128)
q=[im.quantize(palette=palette,dither=Image.Dither.NONE) for im in frames[:-1]]
q[0].save(OUT/'Dogs_Walk.gif',save_all=True,append_images=q[1:],duration=[80,80,90]*4,loop=0,disposal=2)
font='C:/Windows/Fonts/malgun.ttf';bold='C:/Windows/Fonts/malgunbd.ttf'
def ft(n,b=False):return ImageFont.truetype(bold if b else font,n)
canvas=Image.new('RGB',(1800,1700),'#eaf0ed');draw=ImageDraw.Draw(canvas)
draw.text((40,24),'Ash District · 리소스 v0.2',font=ft(38,True),fill='#263834')
draw.text((40,82),'개 형태 수정 / 5개 지구 건물 43종 / NPC 20조합 / 기존 공통 골격 유지',font=ft(24),fill='#4b625a')
items=[('Dogs_Revised.png','로트와일러 · 저먼 셰퍼드',0,140,900,570),('NPC_Districts.png','전달자 · 제철 노동자 · 상인 · 항만 노동자 · 의료인',900,140,900,570)]
for name,title,x,y,w,h in items:
    draw.text((x+25,y),title,font=ft(23,True),fill='#263834');im=Image.open(OUT/name).convert('RGB');im=ImageOps.contain(im,(w-30,h-52));canvas.paste(im,(x+(w-im.width)//2,y+42+(h-52-im.height)//2))
for i,(name,title) in enumerate([('Village_Sinhang.png','신항 주거지'),('Village_Ironworks.png','제철 공업지구'),('Village_Market.png','시장 상업지구'),('Village_Harbor.png','항만 창고지구'),('Village_Highland.png','구릉 정착지'),('NPC_Factions.png','5개 세력 복장')]):
    x=(i%3)*600;y=730+(i//3)*440;draw.text((x+25,y),title,font=ft(25,True),fill='#263834')
    im=ImageOps.contain(Image.open(OUT/name).convert('RGB'),(580,380));canvas.paste(im,(x+(600-im.width)//2,y+42+(380-im.height)//2))
draw.text((40,1645),'Blender 원본 + GLB / Resource 안에서만 수정 / 게임 배치·실행 검증은 별도',font=ft(22),fill='#4b625a')
canvas.save(OUT/'Overview.png')
revision_metadata.main()
cat=json.loads((ROOT/'Documentation/AssetCatalog.json').read_text(encoding='utf-8-sig'));paths={r['id']:ROOT/r['file'] for r in cat}
m=json.loads((ROOT/'Documentation/VillageAssetMap.json').read_text(encoding='utf-8-sig'))
for d in m['districts']:
    for b in d['buildings_by_exact_game_label'].values():assert (ROOT/b['file']).is_file(),b
    for r in d['residents']:
        for part in r['parts']:assert part in paths and paths[part].is_file(),part
assert len(cat)==338
assert len(m['districts'])==5
val=json.loads((ROOT/'Documentation/ValidationReport.json').read_text(encoding='utf-8-sig'));assert val['status']=='pass' and len(val['errors'])==0
print('FINAL_METADATA_CHECK_OK',len(cat),'assets;',len(val['sources']),'sources;',len(val['unique_animation_names']),'unique animation names')
print('VILLAGE_MAP',m['counts'])