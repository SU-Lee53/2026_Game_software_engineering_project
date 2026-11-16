from pathlib import Path
from PIL import Image,ImageDraw,ImageFont,ImageOps
import numpy as np,json,hashlib,struct,shutil
ROOT=Path(__file__).resolve().parents[1];RESOURCE=ROOT.parent;PROJECT=RESOURCE.parent
BACK=ROOT/'Archive/Textures_v02_Original';OUT=ROOT/'Previews/TextureRevision03';OUT.mkdir(parents=True,exist_ok=True)
def sha(x):return hashlib.sha256(x).hexdigest()
def write(p,d):p.write_text(json.dumps(d,ensure_ascii=False,indent=2)+'\n',encoding='utf-8-sig',newline='\r\n')
report=json.loads((ROOT/'Documentation/TextureRevision03.json').read_text(encoding='utf-8-sig'))
path=RESOURCE/'Runtime/game-assets.sgr';manifest_path=RESOURCE/'Runtime/manifest.json'
raw=path.read_bytes();magic,version,size,layers,count=struct.unpack_from('<8sIIII',raw)
assert magic==b'SGRPACK1' and version in (1,2) and size==256
offset=24;names=[]
for i in range(layers):
    length=struct.unpack_from('<I',raw,offset)[0];offset+=4;names.append(raw[offset:offset+length].decode('utf-8'));offset+=length
byte_count=size*size*4;end=offset+layers*byte_count
if not (BACK/'runtime_texture_block.bin').exists():(BACK/'runtime_texture_block.bin').write_bytes(raw[offset:end])
if not (BACK/'runtime_manifest.json').exists():shutil.copy2(manifest_path,BACK/'runtime_manifest.json')
manifest=json.loads(manifest_path.read_text(encoding='utf-8-sig'));assert manifest['texture_layers']==names
assert sha(raw)==manifest['pack_sha256'],'runtime pack changed while preparing the revision'
chunks=[]
for i,name in enumerate(names):
    if name=='white':chunks.append(raw[offset+i*byte_count:offset+(i+1)*byte_count]);continue
    p=ROOT/'Textures'/(name+'.png');assert p.is_file(),name
    im=Image.open(p).convert('RGBA');assert im.size==(size,size);chunks.append(im.tobytes())
result=raw[:offset]+b''.join(chunks)+raw[end:]
assert len(result)==len(raw) and result[:offset]==raw[:offset] and result[end:]==raw[end:]
assert path.read_bytes()==raw, 'runtime pack changed during texture patch'
temporary=path.with_suffix('.texture-v03.tmp');temporary.write_bytes(result);temporary.replace(path)
for source in manifest['sources']:
    p=PROJECT/source;assert p.is_file(),p;manifest['sources'][source]=sha(p.read_bytes())
manifest['pack_sha256']=sha(result);manifest['texture_revision']='0.3; no periodic stripes';write(manifest_path,manifest)
report['runtime']={'file':str(path.relative_to(RESOURCE)).replace('\\','/'),'texture_layers_updated':layers-1,'texture_size':size,'assets':count,'geometry_animation_payload_sha256':sha(raw[end:]),'geometry_animation_payload_unchanged':sha(raw[end:])==sha(result[end:]),'pack_sha256':sha(result)}
# Validate every texture in the source set and every runtime atlas layer.
checks=[]
flat={'grass','asphalt','soil','mud','concrete','plaster','canvas'}
for base in sorted((ROOT/'Textures').glob('*_BaseColor.png')):
    key=base.stem.removesuffix('_BaseColor');old=np.asarray(Image.open(BACK/'Textures'/base.name).convert('RGB'),dtype=float);new=np.asarray(Image.open(base).convert('RGB'),dtype=float)
    norm=np.asarray(Image.open(ROOT/'Textures'/(key+'_Normal.png')).convert('RGB'))
    rough=np.asarray(Image.open(ROOT/'Textures'/(key+'_Roughness.png')).convert('RGB'))
    assert tuple(norm[0,0])==(128,128,255) and np.max(np.ptp(norm.reshape(-1,3),axis=0))==0,key
    assert np.max(np.ptp(rough.reshape(-1,3),axis=0))==0,key
    old_std=float(old.mean(axis=2).std());new_std=float(new.mean(axis=2).std())
    assert new_std<old_std*.36,key
    if key in flat:assert new_std<.00001,key
    if key+'_BaseColor' in names:
        i=names.index(key+'_BaseColor');assert result[offset+i*byte_count:offset+(i+1)*byte_count]==Image.open(base).convert('RGBA').tobytes()
    checks.append({'surface':key,'old_luminance_std_8bit':round(old_std,4),'new_luminance_std_8bit':round(new_std,4),'normal_flat':True,'roughness_uniform':True,'terrain_flat':key in flat})
report['texture_checks']=checks;report['status']='pass';report['texture_png_count']=42
write(ROOT/'Documentation/TextureRevision03.json',report)
# A small material preview shows the old and new repeats without launching the game.
font='C:/Windows/Fonts/malgun.ttf';bold='C:/Windows/Fonts/malgunbd.ttf'
ft=lambda n,b=False:ImageFont.truetype(bold if b else font,n)
canvas=Image.new('RGB',(1440,1080),'#eef1ed');d=ImageDraw.Draw(canvas)
d.text((32,20),'텍스처 v0.3 · 반복 줄무늬 제거',font=ft(34,True),fill='#25332f')
d.text((32,74),'각 칸은 같은 텍스처를 3×3회 반복한 모습입니다.',font=ft(22),fill='#52635a')
for col,(key,label) in enumerate([('grass','풀밭'),('asphalt','아스팔트'),('plaster','회벽'),('rust','녹슨 금속')]):
    x=24+col*356;d.text((x,122),label,font=ft(24,True),fill='#25332f')
    for row,(folder,caption) in enumerate([(BACK/'Textures','수정 전'),(ROOT/'Textures','수정 후')]):
        im=Image.open(folder/(key+'_BaseColor.png')).convert('RGB');tile=Image.new('RGB',(768,768))
        for yy in range(3):
            for xx in range(3):tile.paste(im,(xx*256,yy*256))
        tile=tile.resize((332,332),Image.Resampling.LANCZOS);y=180+row*420;canvas.paste(tile,(x,y));d.text((x,y-29),caption,font=ft(21),fill='#52635a')
d.text((24,1020),'원본 PNG 42장 · Blender 원본 6개 · GLB 내장 이미지 · 게임 런타임 아틀라스 동기화',font=ft(22),fill='#52635a')
canvas.save(OUT/'Before_After.png')
pack_path=ROOT/'Documentation/PackInfo.json';pack=json.loads(pack_path.read_text(encoding='utf-8-sig'));pack['version']='0.3';pack['texture_revision']='Flat terrain, isotropic low-contrast other surfaces, uniform roughness and flat normals';write(pack_path,pack)
p=ROOT/'README_KO.md';text=p.read_text(encoding='utf-8-sig').replace('리소스 팩 v0.2입니다.','리소스 팩 v0.3입니다.')
text+='\n## v0.3 텍스처 줄무늬 제거\n\n기존 텍스처의 규칙적인 사선 파형과 촘촘한 결을 제거했습니다. 지면·콘크리트·회벽·천은 평탄한 색으로 정리하고, 목재·금속 등은 낮은 대비의 불규칙 얼룩만 남겼습니다. 노멀은 평탄하게, 거칠기는 균일하게 바꾸었습니다. 단색 피부·털·세력 색은 유지했습니다.\n\nPNG 42장과 편집 원본 6개의 패킹 이미지, GLB 내장 이미지, `Resource/Runtime/game-assets.sgr`의 실제 게임 텍스처 14개 층을 함께 갱신했습니다. 메시·UV·골격·애니메이션 데이터와 런타임 모델 배치는 그대로 유지했습니다. 제작 스크립트도 수정해 다시 생성할 때 사선 무늬가 생기지 않게 했습니다. 게임을 완전히 종료하고 다시 실행하면 새 런타임 텍스처를 읽습니다. 게임 빌드·실행은 수행하지 않았습니다.\n\n`Previews/TextureRevision03/Before_After.png`에서 반복 패턴을 비교할 수 있습니다. 검증 기록은 `Documentation/TextureRevision03.json`, 이전 텍스처와 Blender 원본은 `Archive/Textures_v02_Original`에 있습니다. 이전 미리보기 문서는 당시 재질을 보여주는 기록입니다.\n'
p.write_text(text,encoding='utf-8-sig',newline='\r\n')
print('TEXTURE_REVISION03_PASS',len(checks),'surfaces;',report['runtime']['texture_layers_updated'],'runtime layers;',len(report['glbs']),'GLBs;',len(report['sources']),'Blender sources')