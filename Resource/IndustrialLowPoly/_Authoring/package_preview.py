from pathlib import Path
from PIL import Image, ImageDraw, ImageFont, ImageOps
import json, math, html, re, sys
ROOT=Path(__file__).resolve().parents[1]; OUT=ROOT/'PreviewDocument'
FONT='C:/Windows/Fonts/malgun.ttf'; BOLD='C:/Windows/Fonts/malgunbd.ttf'; MONO='C:/Windows/Fonts/consola.ttf'
BG='#f7f8f6'; INK='#1d282b'; MUTED='#586660'
def font(n,bold=False,mono=False): return ImageFont.truetype(MONO if mono else (BOLD if bold else FONT),n)
def read(path): return json.loads(path.read_text(encoding='utf-8-sig'))
def writejson(path,obj): path.write_text(json.dumps(obj,ensure_ascii=False,indent=2)+'\n',encoding='utf-8-sig',newline='\r\n')
def fitimage(im,size): return ImageOps.contain(im.convert('RGB'),size,Image.Resampling.LANCZOS)
LABELS={'ReferencePose':'기준 포즈','TurnBase':'회전 기본 포즈','Idle':'대기','Walk':'걷기','Run':'뛰기','WalkToRun':'걷기에서 뛰기로','RunToWalk':'뛰기에서 걷기로','TurnLeft':'왼쪽 회전','TurnRight':'오른쪽 회전','Attack':'공격','Jump':'전체 점프','JumpStart':'점프 준비','JumpAir':'점프 공중','JumpLand':'점프 착지','360 Turntable':'전체 방향 회전'}
CATS={'Humans':'인간','Dogs':'개','Architecture':'건축','Props':'생활도구','Nature':'자연'}
SUBJECTS={'H_Civilian':'민간인','H_Worker':'노동자','H_Security':'경비원','H_Survivor':'생존자','D_Rottweiler':'로트와일러','D_Shepherd':'저먼 셰퍼드'}
def actionlabel(name):
    short=name[2:] if name.startswith(('H_','D_')) else name
    if short in LABELS: return LABELS[short]
    if name=='360 Turntable': return LABELS[name]
    if name.endswith('_Wind'): return '바람 흔들림'
    if name.endswith('_Ripple'): return '물결'
    if name.endswith('_Open'): return '열기'
    return name

def caption_frame(im,m,index,total):
    im=im.convert('RGB'); w,h=im.size
    canvas=Image.new('RGB',(w,h+72),BG); canvas.paste(im,(0,0)); d=ImageDraw.Draw(canvas)
    d.text((16,h+6),m['id']+'  |  '+actionlabel(m['action']),font=font(20,True),fill=INK)
    times=f"{m['seconds']*index/max(1,total-1):.2f} / {m['seconds']:.2f} s"
    d.text((w-205,h+9),times,font=font(16,mono=True),fill=MUTED)
    names=' / '.join(SUBJECTS.get(n,n) for n in m['subjects'])
    if len(names)>80: names=names[:77]+'...'
    d.text((16,h+39),names,font=font(16),fill=MUTED)
    return canvas

def encode(m):
    paths=sorted((OUT/m['frames']).glob('*.png')); assert len(paths)==m['frame_count'],m['id']
    frames=[caption_frame(Image.open(p),m,i,len(paths)) for i,p in enumerate(paths)]
    # A shared palette prevents per-frame colour flicker.
    sample=Image.new('RGB',(frames[0].width*3,frames[0].height*2),BG)
    for i in range(6): sample.paste(frames[round(i*(len(frames)-1)/5)],((i%3)*frames[0].width,(i//3)*frames[0].height))
    pal=sample.resize((900,600)).quantize(colors=192,method=Image.Quantize.MEDIANCUT)
    encoded=[f.quantize(palette=pal,dither=Image.Dither.NONE) for f in frames]
    duration=[round(1000/m['fps'])]*len(encoded)
    if not m['loop_action']: duration[0]=350; duration[-1]=550
    encoded[0].save(OUT/m['gif'],save_all=True,append_images=encoded[1:],loop=0,duration=duration,disposal=2,optimize=False)
    poster=OUT/'MotionSheets'/(m['id']+'_poster.png'); frames[len(frames)//2].save(poster)
    m['poster']=poster.relative_to(OUT).as_posix(); m['label']=actionlabel(m['action'])
    # Three captured poses give a printable sequence without hiding motion endpoints.
    strip=Image.new('RGB',(1440,490),BG); d=ImageDraw.Draw(strip)
    d.text((16,12),m['id']+'  '+m['label'],font=font(28,True),fill=INK)
    for j,idx in enumerate([0,(len(frames)-1)//2,len(frames)-1]):
        image=fitimage(Image.open(paths[idx]),(462,365)); x=j*480+(480-image.width)//2
        strip.paste(image,(x,62+(365-image.height)//2))
        d.text((j*480+18,440),f"{m['seconds']*idx/max(1,len(frames)-1):.2f} s",font=font(24,mono=True),fill=MUTED)
    strip.save(OUT/m['strip'])
    test=Image.open(OUT/m['gif']); assert test.n_frames>=2,m['id']
    m['encoded_frames']=test.n_frames; m['gif_bytes']=(OUT/m['gif']).stat().st_size
    print('GIF_ENCODED',m['id'],test.n_frames,flush=True)

def balanced(items,maximum):
    count=math.ceil(len(items)/maximum); per,extra=divmod(len(items),count); offset=0
    for index in range(count):
        size=per+(1 if index<extra else 0)
        yield index+1,offset,items[offset:offset+size]
        offset+=size

def asset_sheets(assets):
    pages=[]; target=OUT/'Images'/'Catalog'; target.mkdir(exist_ok=True)
    for category in CATS:
        group=[a for a in assets if a['category']==category]
        group.sort(key=lambda a:(0 if '/Presets/' in a['file'] else 1,a.get('slot') or '',a['id']))
        for pageindex,offset,chunk in balanced(group,9):
            sheet=Image.new('RGB',(1440,1530),BG); d=ImageDraw.Draw(sheet)
            for i,a in enumerate(chunk):
                x=(i%3)*480; y=(i//3)*510
                image=fitimage(Image.open(OUT/a['image']),(450,414)); sheet.paste(image,(x+(480-image.width)//2,y+4+(414-image.height)//2))
                d.text((x+18,y+426),a['id'],font=font(23,mono=True),fill=INK)
                meta=f"{a['triangles']:,} tris"+('  |  골격형' if a['skeletal'] else '  |  정적 메시')
                d.text((x+18,y+461),meta,font=font(21),fill=MUTED)
            name=f'Catalog_{category}_{pageindex:02d}.png'; sheet.save(target/name)
            pages.append({'type':'assets','page_index':pageindex,'category':category,'title':CATS[category]+' 리소스 목록','range':[offset+1,offset+len(chunk)],'total':len(group),'image':'Images/Catalog/'+name,'ids':[a['id'] for a in chunk]})
    return pages

def motion_sheets(motions):
    pages=[]; target=OUT/'Images'/'Catalog'; target.mkdir(exist_ok=True)
    groups=[('Humans',[m for m in motions if m['category']=='Humans' and not m.get('turntable')]),('Dogs',[m for m in motions if m['category']=='Dogs' and not m.get('turntable')]),('Environment',[m for m in motions if m['category'] not in ('Humans','Dogs')]),('Turntables',[m for m in motions if m.get('turntable')])]
    for category,group in groups:
        for pageindex,offset,chunk in balanced(group,6):
            sheet=Image.new('RGB',(1440,1500),BG); d=ImageDraw.Draw(sheet)
            for i,m in enumerate(chunk):
                x=i%2*720; y=i//2*500
                image=fitimage(Image.open(OUT/m['poster']),(690,386)); sheet.paste(image,(x+(720-image.width)//2,y+4+(386-image.height)//2))
                d.text((x+20,y+403),m['id'],font=font(25,mono=True),fill=INK)
                d.text((x+20,y+447),m['label']+f"  {m['seconds']:.2f}초",font=font(25),fill=MUTED)
            name=f'Motions_{category}_{pageindex:02d}.png'; sheet.save(target/name)
            title={'Humans':'인간 동작','Dogs':'개 동작','Environment':'건축과 자연 동작','Turntables':'조합별 전체 방향'}[category]
            pages.append({'type':'motions','page_index':pageindex,'category':category,'title':title,'range':[offset+1,offset+len(chunk)],'total':len(group),'image':'Images/Catalog/'+name,'ids':[m['id'] for m in chunk]})
    return pages

def texture_sheets():
    names=['concrete','plaster','rust','steel','wood','canvas','asphalt','soil','grass','bark','leaf','water','brick','mud']
    labels=['콘크리트','회벽','녹슨 금속','강철','목재','천','아스팔트','흙','풀','나무껍질','잎','물','벽돌','진흙']
    pages=[]; entries=[]
    for offset in range(0,len(names),4):
        sheet=Image.new('RGB',(1440,1640),BG); d=ImageDraw.Draw(sheet)
        for i,key in enumerate(names[offset:offset+4]):
            y=i*410; d.text((18,y+8),labels[names.index(key)]+'  '+key,font=font(29,True),fill=INK)
            for j,kind in enumerate(['BaseColor','Roughness','Normal']):
                im=Image.open(ROOT/'Textures'/(key+'_'+kind+'.png')).convert('RGB').resize((320,320),Image.Resampling.NEAREST)
                x=j*480+55; sheet.paste(im,(x,y+62)); d.text((x,y+382),kind,font=font(19,mono=True),fill=MUTED)
            entries.append({'id':key,'label':labels[names.index(key)],'images':{k:'../Textures/'+key+'_'+k+'.png' for k in ['BaseColor','Roughness','Normal']}})
        name=f'Textures_{offset//4+1:02d}.png'; sheet.save(OUT/'Images/Catalog'/name)
        pages.append({'type':'textures','title':'표면 재질 맵','range':[offset+1,min(offset+4,len(names))],'total':len(names),'image':'Images/Catalog/'+name,'ids':names[offset:offset+4]})
    return pages,entries

def buildhtml(data):
    esc=html.escape; assets=data['assets']; motions=data['motions']; pieces=[]
    pieces.append('''<!doctype html><html lang="ko"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1"><title>그래픽 리소스 미리보기</title><style>
:root{font-family:'Malgun Gothic',system-ui,sans-serif;color:#172321;background:#f5f5f1;line-height:1.7}*{box-sizing:border-box}body{margin:0}main{max-width:1440px;margin:auto;padding:52px 36px 80px}header{max-width:1000px;margin-bottom:36px}h1{font-size:40px;line-height:1.25;letter-spacing:-1.5px;margin:12px 0 22px;color:#000}h2{font-size:28px;line-height:1.4;color:#000;margin:68px 0 18px}h3{font-size:20px;color:#000;margin:26px 0 14px}p{margin:10px 0}.eyebrow{font-size:13px;letter-spacing:2px;color:#566660}.meta{color:#586660;font-size:14px}nav{display:flex;gap:18px;flex-wrap:wrap;margin:26px 0}a{color:#244d58;text-underline-offset:4px}input{font:inherit;padding:12px 15px;width:min(580px,100%);border:1px solid #bdc9c5;border-radius:6px;background:white}.grid{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:24px}.motiongrid{grid-template-columns:repeat(2,minmax(0,1fr))}figure{margin:0;background:#fff;min-width:0}figure>img{display:block;width:100%;height:auto;cursor:zoom-in}figure.asset>img{aspect-ratio:1;object-fit:contain;background:#e7edeb}figcaption{padding:15px 16px 20px;overflow-wrap:anywhere}.id{font-family:Consolas,monospace;font-size:14px}.small{font-size:13px;color:#586660}button{font:inherit;font-size:13px;color:#244d58;background:#eef2ef;border:0;padding:7px 12px;border-radius:4px;cursor:pointer;margin:5px 8px 0 0}.wide{width:100%;display:block}.overview{max-width:1200px;background:#e7edeb}.maps{display:grid;grid-template-columns:repeat(3,1fr);gap:8px}.maps img{width:100%;image-rendering:pixelated;cursor:zoom-in}.maps p{text-align:center;font-family:Consolas,monospace;font-size:12px}details{margin:20px 0}summary{cursor:pointer;font-weight:bold;font-size:19px;margin-bottom:18px}table{border-collapse:collapse;width:100%;max-width:900px;background:white;margin:20px 0}th,td{padding:12px 15px;border:1px solid #d9d9d9;text-align:left}th{background:#e8eeeb}dialog{border:0;padding:42px 16px 16px;background:#f6f8f5;max-width:96vw;max-height:96vh}dialog::backdrop{background:#12231fbb}dialog img{max-width:90vw;max-height:83vh;display:block}dialog button{position:absolute;right:12px;top:4px}section{scroll-margin-top:20px}.hidden{display:none!important}.review{max-width:980px}.doclinks{display:flex;gap:22px;flex-wrap:wrap}@media(max-width:900px){main{padding:30px 18px}.grid{grid-template-columns:repeat(2,minmax(0,1fr))}.motiongrid{grid-template-columns:1fr}h1{font-size:31px}}@media(max-width:530px){.grid{grid-template-columns:1fr}}@media print{main{padding:0}nav,input,button,dialog{display:none}.grid{grid-template-columns:repeat(3,1fr)}figure{break-inside:avoid}h2{break-before:page}details{display:block}}
</style><main><header><p class="eyebrow">ASH DISTRICT RESOURCE CATALOGUE</p><h1>그래픽 리소스 미리보기</h1><p>현대의 쇠락한 공업도시를 위한 로우폴리 조립형 리소스입니다. 인간과 개의 조합, 건축과 생활도구, 자연환경, 표면 재질과 동작을 현재 파일 그대로 촬영했습니다.</p><p><strong>164개 리소스 이미지 · 42개 동작 GIF · 6개 전체 방향 GIF · 14종 표면 재질</strong></p><p class="meta">Blender 5.2.2 LTS · 2026년 10월 21일 · 미터 단위 · 30fps 원본을 12fps GIF로 캡처</p><p class="doclinks"><a href="ResourcePreview.docx">Word 문서</a><a href="../README_KO.md">리소스 사용 안내</a><a href="../Documentation/AnimationGraph.json">애니메이션 조합 명세</a></p></header><nav><a href="#overview">전체 조합</a><a href="#Humans">인간</a><a href="#Dogs">개</a><a href="#Architecture">건축</a><a href="#Props">생활도구</a><a href="#Nature">자연</a><a href="#motions">동작</a><a href="#textures">재질</a><a href="#assembly">조립과 전환</a></nav><p><input id="search" type="search" aria-label="리소스 검색" placeholder="이름 검색 예 H_Head  Walk  Cabinet  Water"></p><section id="overview"><h2>인간과 개의 전체 조합</h2><p>인간은 왼쪽부터 민간인 노동자 경비원 생존자입니다. 개는 로트와일러와 저먼 셰퍼드입니다. 같은 골격을 공유하는 파츠를 바꿔 다른 조합을 구성할 수 있습니다.</p><img class="wide overview" src="Images/Overview_Human.png" alt="인간 네 가지 조합"><img class="wide overview" src="Images/Overview_Dog.png" alt="로트와일러와 셰퍼드 조합"><h3>전체 방향 확인</h3><div class="grid motiongrid">''')
    def motioncard(m):
        return f'<figure data-search="{esc(m["id"]+" "+m["label"])}"><img loading="lazy" src="{m["gif"]}" data-gif="{m["gif"]}" data-still="{m["poster"]}" alt="{esc(m["id"]+" "+m["label"])}"><figcaption><strong>{esc(m["label"])}</strong><div class="id">{esc(m["id"])}</div><p class="small">{m["seconds"]:.2f}초 · '+('반복' if m['loop_action'] else '한 번 재생한 뒤 처음으로 돌아가는 미리보기')+f'</p><button class="playtoggle">정지</button><a class="small" href="{m["gif"]}" download>GIF 파일</a> · <a class="small" href="{m["strip"]}">세 구간 이미지</a></figcaption></figure>'
    for m in motions:
        if m.get('turntable'): pieces.append(motioncard(m))
    pieces.append('</div></section>')
    for category in CATS:
        group=[a for a in assets if a['category']==category]; group.sort(key=lambda a:(0 if '/Presets/' in a['file'] else 1,a['id']))
        text={'Humans':'7등신 신체 파츠 52개와 완성 조합 4종입니다. 기본 신체 키 1.75m 머리 높이 0.25m이며 머리장식은 키 기준에서 제외합니다.','Dogs':'품종별 파츠와 공통 목줄 하네스입니다. 머리 주둥이 아래턱 귀는 같은 품종으로 조합하면 윤곽이 자연스럽습니다.','Architecture':'2m 간격과 층고 2.8m를 기준으로 조합하는 건축 모듈 및 주택 예시입니다.','Props':'가구 식기 공구와 생활도구입니다. 수납장과 사물함은 개폐 골격이 포함됩니다.','Nature':'나무 식생 바위 지면과 물입니다. 식생은 바람 물은 물결 동작을 포함합니다.'}[category]
        pieces.append(f'<section id="{category}"><h2>{CATS[category]} 리소스 {len(group)}개</h2><p>{text}</p><div class="grid">')
        for a in group:
            meta=f'{a["triangles"]:,} tris · '+('골격형' if a['skeletal'] else '정적 메시')
            pieces.append(f'<figure class="asset" data-search="{esc(a["id"]+" "+str(a.get("slot") or ""))}"><img loading="lazy" src="{a["image"]}" alt="{esc(a["id"])}"><figcaption><div class="id">{esc(a["id"])}</div><div class="small">{meta}</div><a class="small" href="../{a["file"]}">원본 GLB</a></figcaption></figure>')
        pieces.append('</div></section>')
    pieces.append('<section id="motions"><h2>동작별 GIF</h2><p>걷기와 뛰기는 제자리 동작입니다. 회전은 root의 좌우 90도 회전이며 한 번 재생한 뒤 시작 포즈로 돌아갑니다. 점프는 pelvis의 수직 이동을 포함합니다. ReferencePose와 TurnBase는 고정된 기준 포즈입니다.</p>')
    for category in CATS:
        group=[m for m in motions if m['category']==category and not m.get('turntable')]
        if not group: continue
        pieces.append(f'<details open><summary>{CATS[category]} 동작 {len(group)}개</summary><div class="grid motiongrid">')
        pieces.extend(motioncard(m) for m in group); pieces.append('</div></details>')
    pieces.append('</section><section id="textures"><h2>표면 재질 14종</h2><p>256×256 원본 맵을 확대했습니다. 순서는 BaseColor Roughness Normal이며 노멀은 OpenGL +Y 방식입니다. 메시 캡처는 스튜디오 조명과 재질색을 기준으로 하므로 이 맵의 세부 무늬를 모두 표시하지는 않습니다.</p><div class="grid">')
    for t in data['textures']:
        pieces.append(f'<figure data-search="{t["id"]} {t["label"]}"><figcaption><strong>{t["label"]}</strong><span class="small"> {t["id"]}</span><div class="maps">')
        for k,p in t['images'].items(): pieces.append(f'<div><img loading="lazy" src="{p}" alt="{t["id"]} {k}"><p>{k}</p></div>')
        pieces.append('</div></figcaption></figure>')
    pieces.append('''</div></section><section id="assembly"><h2>조립과 애니메이션 전환</h2><table><tr><th>대상</th><th>기준</th></tr><tr><td>인간 골격</td><td>AD_HUMAN_V1 부위별 원점과 뼈 이름 유지 한 신체 슬롯에 한 파츠</td></tr><tr><td>개 골격</td><td>AD_DOG_V1 머리와 주둥이 아래턱 귀는 품종을 맞춰 사용</td></tr><tr><td>건축</td><td>2m 간격 층고 2.8m 벽 양 끝 X −1m와 +1m</td></tr><tr><td>좌표</td><td>Blender Z 위쪽 −Y 정면 GLB Y 위쪽 +Z 정면</td></tr><tr><td>걷기와 뛰기</td><td>같은 정규화 보행 위상에서 약 0.18초 교차 블렌드</td></tr><tr><td>점프</td><td>준비 0.267초 공중 0.733초 착지 0.333초 전체 1.333초</td></tr><tr><td>물과 식생</td><td>물 2초 나무 4초 작은 식생 3초 루프 물 타일은 위상 동기화</td></tr></table><p>주택 예시 안의 닫힌 문과 창은 정적 메시입니다. 움직일 경우 별도의 골격형 문과 창으로 교체합니다. GLB 파츠를 별도로 가져오면 중복 골격을 뼈 이름과 inverse bind matrix 기준으로 연결해야 합니다.</p><p><a href="../Documentation/ANIMATION_GUIDE_KO.md">전체 전환 안내</a> · <a href="../Documentation/HumanAssembly.json">인간 파츠 조합</a> · <a href="../Documentation/DogAssembly.json">개 파츠 조합</a> · <a href="../Documentation/EnvironmentAssembly.json">환경 조립 규격</a> · <a href="../Documentation/SkeletonContracts.json">뼈와 소켓 위치</a></p><h3>시각 검토 항목</h3><p class="review">개는 다리와 발 파츠 사이에 틈이 보이는 구간이 있습니다. 인간의 옷 경계와 관절 접합부 보행 중 발 접지와 공격 및 점프 변형을 다음 조정 항목으로 확인해주세요. 파일 구조와 가중치 검증의 통과 여부는 화면에서의 접합 품질을 보증하지 않습니다.</p><p class="meta">이 문서는 현재 리소스를 촬영한 카탈로그입니다. 게임 빌드나 게임 코드는 변경하지 않았습니다. HTML 문서를 다른 곳으로 옮길 때는 PreviewDocument 폴더와 상위 리소스 폴더를 함께 보관하면 이미지 GIF와 원본 링크를 유지할 수 있습니다.</p></section></main><dialog id="zoom"><button id="closezoom">닫기</button><img alt="확대 이미지"></dialog><script>
const dialog=document.querySelector('#zoom');document.addEventListener('click',e=>{if(e.target.matches('figure img,.overview,.maps img')){dialog.querySelector('img').src=e.target.src;dialog.querySelector('img').alt=e.target.alt;dialog.showModal()}if(e.target.matches('.playtoggle')){const im=e.target.closest('figure').querySelector('img');const playing=e.target.textContent==='정지';im.src=playing?im.dataset.still:im.dataset.gif;e.target.textContent=playing?'재생':'정지'}});document.querySelector('#closezoom').onclick=()=>dialog.close();dialog.onclick=e=>{if(e.target===dialog)dialog.close()};document.querySelector('#search').oninput=e=>{const q=e.target.value.trim().toLowerCase();document.querySelectorAll('[data-search]').forEach(f=>f.classList.toggle('hidden',q&&!f.dataset.search.toLowerCase().includes(q)))};
</script></html>''')
    (OUT/'index.html').write_text(''.join(pieces),encoding='utf-8-sig',newline='\r\n')

def main():
    sheetsonly='--sheets' in sys.argv
    data=read(OUT/('PreviewManifest.json' if sheetsonly else 'CaptureManifest.json')); assert len(data['assets'])==164 and len(data['motions'])==48
    if not sheetsonly:
        for m in data['motions']: encode(m)
    pages=asset_sheets(data['assets'])+motion_sheets(data['motions'])
    texturepages,textures=texture_sheets(); pages+=texturepages
    data['pages']=pages; data['textures']=textures; buildhtml(data)
    writejson(OUT/'PreviewManifest.json',data)
    print('PREVIEW_PACKAGE_COMPLETE',len(data['assets']),len(data['motions']),len(pages),flush=True)
main()