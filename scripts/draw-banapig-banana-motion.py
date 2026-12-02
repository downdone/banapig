"""Banana body gesture studies, reusing the existing B face SVG exactly."""
from pathlib import Path
import importlib.util,xml.etree.ElementTree as E,os,subprocess,json,hashlib,base64
ROOT=Path(__file__).resolve().parent.parent
s=importlib.util.spec_from_file_location('a',ROOT/'scripts/draw-banapig-logo-v2.py');a=importlib.util.module_from_spec(s);s.loader.exec_module(a)
OUT=ROOT/'docs/design/banapig-logo-v2/banana-motion';OUT.mkdir(exist_ok=True)
B=ROOT/'docs/design/banapig-logo-v2/front-study'
INK=a.INK;GOLD=a.GOLD;PAPER=a.PAPER;WHITE=a.WHITE;MUTED=a.MUTED
# Face/ear contours before and after the belly remain identical to B.
base=E.parse(B/'symbol-gold.svg').getroot()[0].get('d')
old='C7 43 7 59 11 74 C18 104 41 121 68 120 C98 119 118 98 121 73 C122 67 118 65 115 71 C104 88 88 92 72 85 C59 79 54 69 58 61'
curves={
'C':'C6 45 8 65 13 79 C23 110 49 124 77 117 C98 112 112 98 119 78 L124 65 Q125 61 122 60 L116 58 Q113 57 112 61 L109 70 C99 85 85 91 71 85 C57 79 53 68 58 61',
'D':'C7 45 8 65 14 80 C25 110 50 123 78 116 C101 110 119 93 124 73 C127 59 120 51 113 55 C107 59 106 69 108 75 C110 79 114 77 113 73 C111 67 113 62 116 64 C120 68 115 80 106 86 C94 95 80 93 69 84 C57 76 53 67 58 61'}
assert old in base
paths={k:base.replace(old,v) for k,v in curves.items()}
def symbol(variant='C',color='gold'):
 root=E.parse(B/f'symbol-{color}.svg').getroot();root[0].set('d',paths[variant]);return ''.join(E.tostring(c,encoding='unicode') for c in root)
def app(v):return f'<rect x="4" y="4" width="120" height="120" rx="30" fill="{INK}"/>'+a.group(symbol(v),6,6,.86)
def lockup(v):return a.group(symbol(v),0,0,.76)+a.group(a.wordmark(),120,3)
def write(n,b):(OUT/n).write_text(b,encoding='utf-8')
env=os.environ.copy();env['PATH']='D:/Qt6/Tools/mingw1310_64/bin;D:/Qt6/6.10.2/mingw_64/bin;'+env['PATH'];env['QT_QPA_PLATFORM']='offscreen';env['QT_QPA_FONTDIR']=os.environ.get('SystemRoot','C:/Windows')+'/Fonts'
def render(stem,w,h):
 p=subprocess.run([str(ROOT/'build/render-brand-svg.exe'),str(OUT/(stem+'.svg')),str(OUT/(stem+'.png')),str(w),str(h)],env=env,capture_output=True,text=True)
 if p.returncode:raise RuntimeError(p.stderr)
for v in paths:
 for c in ['gold','black','white']:write(f'{v}-{c}.svg',a.svg(symbol(v,c)));render(f'{v}-{c}',640,640)
 write(f'{v}-lockup.svg',a.svg(lockup(v),440,100));render(f'{v}-lockup',1320,300)
 write(f'{v}-app.svg',a.svg(app(v)));render(f'{v}-app',512,512)
 for z in [16,24,32,48,64]:write(f'{v}-{z}.svg',a.svg(app(v)));render(f'{v}-{z}',z,z)
g=a.group;t=a.text;p=a.panel
board=t('BANAPIG / BANANA GESTURE STUDIES',64,58,18,MUTED)+t('让香蕉也有自己的姿态。',64,108,35,INK,600)+t('猪脸保持不变，只调整腹弧、尾势和蕉尖。',64,143,17,MUTED)
for x,v,title,desc in [(48,'C','C / 弹力蕉 · 推荐','腹弧下沉再上扬，蕉尖留一个果柄转折。'),(812,'D','D / 卷尾蕉','蕉尖向内卷起，增加猪尾般的俏皮感。')]:
 board+=p(x,180,740,395)+t(title,x+32,223,22,INK,600)+g(symbol(v),x+242,245,1.9)+t(desc,x+32,541,17,MUTED)
board+=p(48,599,1504,234)+t('与B稿的静态半月对照',80,638,15,MUTED)
b_body=''.join(E.tostring(c,encoding='unicode') for c in E.parse(B/'symbol-black.svg').getroot())
board+=g(b_body,210,658,1.1)+t('B / 静态半月',198,805,15,MUTED)
board+=g(symbol('C','black'),710,658,1.1)+t('C / 有方向的跃起',683,805,15,MUTED)
board+=g(symbol('D','black'),1210,658,1.1)+t('D / 内卷的蕉尖',1184,805,15,MUTED)
board+=p(48,857,1504,294)+t('真实尺寸与组合',80,897,15,MUTED)+g(lockup('C'),92,955,1.35)
x=805
for z in [16,24,32,48,64]:
 b64=base64.b64encode((OUT/f'C-{z}.png').read_bytes()).decode();board+=f'<image x="{x}" y="{1006-z/2}" width="{z}" height="{z}" href="data:image/png;base64,{b64}"/>'+t(str(z)+' px',x,1080,13,MUTED);x+=135
board+=t('C更适合作主标；D辨识更活泼，但卷尾在小图中更复杂。均为评审稿，未替换生产资源。',64,1198,16,MUTED)
write('review-board.svg',a.svg(board,1600,1240,PAPER));render('review-board',1600,1240)
m={'status':'gesture-study-not-deployed','files':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in OUT.iterdir() if p.suffix in ['.svg','.png']}};write('manifest.json',json.dumps(m,indent=2)+'\n');print('Rendered',len(m['files']),'gesture artifacts')
