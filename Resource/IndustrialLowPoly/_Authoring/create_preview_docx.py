from pathlib import Path
import json
from docx import Document
from docx.shared import Inches, Pt, RGBColor
from docx.enum.text import WD_ALIGN_PARAGRAPH
from docx.enum.table import WD_ALIGN_VERTICAL
from docx.oxml import OxmlElement
from docx.oxml.ns import qn
from docx.opc.constants import RELATIONSHIP_TYPE as RT
ROOT=Path(__file__).resolve().parents[1]; OUT=ROOT/'PreviewDocument'
data=json.loads((OUT/'PreviewManifest.json').read_text(encoding='utf-8-sig'))
d=Document(); section=d.sections[0]
section.page_width=Inches(8.2677); section.page_height=Inches(11.6929)
section.top_margin=Inches(.60); section.bottom_margin=Inches(.58)
section.left_margin=Inches(.65); section.right_margin=Inches(.65)
section.footer_distance=Inches(.25)
for name in ['Normal','Title','Subtitle','Heading 1','Heading 2','Caption']:
    st=d.styles[name]; st.font.name='Malgun Gothic'; st.font.color.rgb=RGBColor(0,0,0)
    st._element.get_or_add_rPr().get_or_add_rFonts().set(qn('w:eastAsia'),'Malgun Gothic')
    st.paragraph_format.space_after=Pt(7)
d.styles['Normal'].font.size=Pt(10.5); d.styles['Normal'].paragraph_format.line_spacing=1.15
d.styles['Title'].font.size=Pt(27); d.styles['Title'].font.bold=True
d.styles['Heading 1'].font.size=Pt(20); d.styles['Heading 1'].paragraph_format.space_before=Pt(0)
d.styles['Heading 2'].font.size=Pt(14)
d.styles['Caption'].font.size=Pt(9); d.styles['Caption'].paragraph_format.space_after=Pt(8)
for name in ['Title','Heading 1','Heading 2']:
    pr=d.styles[name]._element.get_or_add_pPr()
    for edge in list(pr.findall(qn('w:pBdr'))): pr.remove(edge)
footer=section.footer.paragraphs[0]; footer.alignment=WD_ALIGN_PARAGRAPH.CENTER
r=footer.add_run('ASH DISTRICT  /  '); r.font.size=Pt(8)
fld=OxmlElement('w:fldSimple'); fld.set(qn('w:instr'),'PAGE'); footer._p.append(fld)

def paragraph(text,style=None):
    p=d.add_paragraph(text,style); p.paragraph_format.keep_together=True; return p

def picture(path,alt,width=6.92):
    p=d.add_paragraph(); p.paragraph_format.space_after=Pt(4)
    run=p.add_run(); pic=run.add_picture(str(OUT/path),width=Inches(width))
    pic._inline.docPr.set('descr',alt)
    return p

def newpage(title):
    p=d.add_paragraph(title,'Heading 1'); p.paragraph_format.page_break_before=True
    return p

def link(text,target):
    p=d.add_paragraph(); rel=p.part.relate_to(target,RT.HYPERLINK,is_external=True)
    h=OxmlElement('w:hyperlink'); h.set(qn('r:id'),rel); r=OxmlElement('w:r'); pr=OxmlElement('w:rPr')
    col=OxmlElement('w:color'); col.set(qn('w:val'),'244D58'); pr.append(col)
    under=OxmlElement('w:u'); under.set(qn('w:val'),'single'); pr.append(under)
    r.append(pr); t=OxmlElement('w:t'); t.text=text; r.append(t); h.append(r); p._p.append(h)

paragraph('그래픽 리소스 미리보기','Title')
paragraph('현대 공업도시 로우폴리 조립형 리소스','Subtitle')
paragraph('전체 리소스의 형태와 색감, 파츠 구성, 동작과 재질을 확인하는 카탈로그입니다. GIF 동작은 같은 폴더의 index.html에서 재생할 수 있습니다.')
paragraph('GLB 164개  |  동작 GIF 42개  |  전체 방향 GIF 6개  |  표면 재질 14종')
picture('Images/Overview_Human.png','민간인 노동자 경비원 생존자의 전신 조합')
paragraph('왼쪽부터 민간인 노동자 경비원 생존자','Caption')
picture('Images/Overview_Dog.png','로트와일러와 저먼 셰퍼드의 전신 조합')
paragraph('로트와일러와 저먼 셰퍼드  |  Blender 5.2.2 LTS  |  2026년 10월 21일','Caption')
for page in data['pages']:
    newpage(page['title']+' '+str(page.get('page_index',(page['range'][0]-1)//4+1)))
    start,end=page['range']; paragraph(f'{start}부터 {end}까지  전체 {page["total"]}개')
    if page['type']=='assets':
        paragraph('파일 이름과 삼각형 수를 함께 표시했습니다. 각 파츠는 독립적으로 확대 촬영했습니다.','Caption')
    elif page['type']=='motions':
        paragraph('각 동작의 대표 포즈입니다. 연속 동작과 세 구간 이미지는 HTML 문서에서 확인할 수 있습니다.','Caption')
    else:
        paragraph('왼쪽부터 BaseColor Roughness Normal입니다. 원본은 256×256 PNG이며 노멀은 OpenGL +Y 방식입니다.','Caption')
    picture(page['image'],'리소스 목록 '+', '.join(page['ids']))
newpage('조립과 동작 사용 기준')
paragraph('인간은 키 1.75m와 머리 높이 0.25m의 7등신 공통 골격 AD_HUMAN_V1을 사용합니다. 개는 AD_DOG_V1 골격을 공유하며 머리 주둥이 아래턱 귀는 품종을 맞추어 조합합니다.')
paragraph('한 신체 슬롯에는 한 파츠를 배치하고 원점과 뼈 이름을 유지합니다. GLB 파츠를 별도로 불러오면 중복 골격을 기존 골격에 다시 연결해야 합니다. 얼굴 목 가방 같은 별도 슬롯은 추가할 수 있습니다.')
paragraph('건축은 2m 조립 간격과 층고 2.8m가 기준입니다. 벽 양 끝의 X 좌표는 -1m와 +1m이며 바닥 윗면은 Z=0입니다. 주택 안의 정적 문과 창은 움직이는 골격형 모듈로 교체할 수 있습니다.')
paragraph('Blender는 Z 위쪽과 -Y 정면이고 GLB는 Y 위쪽과 +Z 정면입니다. 미터 단위로 내보냈습니다. 메시에 적용한 축 변환을 다시 중복 적용하지 마세요.')
paragraph('걷기와 뛰기는 정규화 보행 위상을 맞추어 약 0.18초 동안 블렌드하는 시작 구성을 제공합니다. 회전 클립은 root에 좌우 90도 회전을 포함하므로 월드 오브젝트의 회전과 중복 적용하지 않아야 합니다.')
paragraph('점프 전체 길이는 1.333초이며 준비 0.267초 공중 0.733초 착지 0.333초입니다. 수직 이동은 pelvis에 포함되어 있습니다. 물리 점프를 적용할 경우 애니메이션 높이의 제거 또는 보정이 필요합니다.')
paragraph('시각 검토 항목','Heading 2')
paragraph('개의 다리와 발 파츠 사이에 틈이 보이는 구간이 있습니다. 인간의 옷 경계와 관절 접합부, 보행 중 접지, 공격과 점프 변형은 다음 조정 항목입니다. 수치와 파일 검증의 통과 여부는 화면에서의 접합 품질을 보증하지 않습니다.')
paragraph('파일 위치','Heading 2')
paragraph('편집 원본은 ../Source/  내보낸 GLB는 ../Exports/  텍스처는 ../Textures/에 있습니다. 세부 조립과 애니메이션 전환 명세는 ../Documentation/에 있습니다. 이 문서와 HTML은 PreviewDocument 폴더에 함께 보관하세요.')
link('GIF가 포함된 HTML 미리보기 열기','index.html')
d.core_properties.title='그래픽 리소스 미리보기'; d.core_properties.subject='로우폴리 메시 파츠 애니메이션과 재질 카탈로그'
d.core_properties.author=''; d.core_properties.keywords='Blender Low Poly Modular Human Dog Animation'
d.save(OUT/'ResourcePreview.docx')
print('DOCX_CREATED',OUT/'ResourcePreview.docx','planned_pages',len(data['pages'])+2,flush=True)