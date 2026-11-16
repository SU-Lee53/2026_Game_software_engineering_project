from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
import pypdfium2 as pdfium
import json, re, zipfile
ROOT=Path(__file__).resolve().parents[1]; OUT=ROOT/'PreviewDocument'; QA=OUT/'_QA'
data=json.loads((OUT/'PreviewManifest.json').read_text(encoding='utf-8-sig'))
pdf=pdfium.PdfDocument(str(QA/'ResourcePreview.pdf'))
texts=[]
for i in range(len(pdf)):
    page=pdf[i]; text=page.get_textpage().get_text_range(); texts.append(text)
    image=page.render(scale=1.6).to_pil(); image.save(QA/f'page-{i+1:02d}.png')
font=ImageFont.truetype('C:/Windows/Fonts/malgun.ttf',22)
for off in range(0,len(pdf),8):
    canvas=Image.new('RGB',(1600,1240),'#dbe1df'); draw=ImageDraw.Draw(canvas)
    for j in range(min(8,len(pdf)-off)):
        im=Image.open(QA/f'page-{off+j+1:02d}.png'); im.thumbnail((382,558))
        x=(j%4)*400+(400-im.width)//2; y=(j//4)*620+40
        canvas.paste(im,(x,y)); draw.text(((j%4)*400+15,(j//4)*620+7),str(off+j+1),font=font,fill='black')
    canvas.save(QA/f'pages-{off+1:02d}-{min(off+8,len(pdf)):02d}.png')
report={'asset_images':len(data['assets']),'gif_count':len(data['motions']),'unique_actions':len({m['action'] for m in data['motions'] if not m.get('turntable')}),'docx_pages':len(pdf),'errors':[]}
for a in data['assets']:
    path=OUT/a['image']; im=Image.open(path); im.verify()
for m in data['motions']:
    im=Image.open(OUT/m['gif'])
    if im.n_frames<2: report['errors'].append(m['id']+' GIF has one frame')
    if not (OUT/m['poster']).exists() or not (OUT/m['strip']).exists(): report['errors'].append(m['id']+' lacks stills')
htmltext=(OUT/'index.html').read_text(encoding='utf-8-sig')
for value in re.findall(r'(?:src|href)="([^"]+)"',htmltext):
    if value.startswith(('#','http','data:')): continue
    if not (OUT/value).exists(): report['errors'].append('broken link '+value)
with zipfile.ZipFile(OUT/'ResourcePreview.docx') as z:
    report['word_embedded_images']=len([n for n in z.namelist() if n.startswith('word/media/')])
assert len(pdf)==len(data['pages'])+2,'Unexpected document page count'
report['page_headings']=[text.splitlines()[:4] for text in texts]
report['status']='pass' if not report['errors'] else 'fail'
(QA/'PreviewValidation.json').write_text(json.dumps(report,ensure_ascii=False,indent=2)+'\n',encoding='utf-8-sig',newline='\r\n')
print('PREVIEW_QA',report['status'],'pages',len(pdf),'assets',len(data['assets']),'gifs',len(data['motions']),flush=True)