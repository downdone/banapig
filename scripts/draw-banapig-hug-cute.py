"""E concept: a plump pig actually holding a banana. Design-only SVG artwork."""
from pathlib import Path
import importlib.util,os,subprocess,base64,json,hashlib,argparse
parser=argparse.ArgumentParser();parser.add_argument("--large-banana",action="store_true");LARGE=True
ROOT=Path(__file__).resolve().parent.parent
s=importlib.util.spec_from_file_location('a',ROOT/'scripts/draw-banapig-logo-v2.py');a=importlib.util.module_from_spec(s);s.loader.exec_module(a)
OUT=ROOT/'docs/design/banapig-logo-v2'/'hug-cute-study';OUT.mkdir(exist_ok=True)
INK=a.INK;GOLD=a.GOLD;PAPER=a.PAPER;WHITE=a.WHITE;MUTED=a.MUTED;ROSE='#EDB6C4'
# Head and plump body share a silhouette. Ears and feet are not pasted discs.
PIG='M35 27 C29 20 25 10 31 10 C39 10 47 19 49 21 C59 18 70 18 80 22 C85 16 95 8 99 12 C103 16 98 26 95 31 C106 42 111 59 111 77 C111 96 102 110 88 115 L88 119 Q88 123 80 123 L72 123 Q68 123 67 119 L58 119 Q56 123 51 123 L43 123 Q36 123 37 118 L37 115 C22 110 16 95 17 78 C18 55 22 39 35 27 Z'
BANANA='M23 78 C43 92 79 88 102 63 L105 56 C106 53 108 53 110 55 L114 58 C116 59 115 62 112 65 C108 93 88 111 65 110 C43 109 25 97 20 85 C18 81 19 77 23 78 Z'

if LARGE:
 BANANA='M6 66 C26 91 76 107 110 58 L112 45 C112 42 115 40 118 42 L123 45 C125 46 125 49 122 51 L120 60 C116 90 96 114 70 116 C40 118 13 100 4 77 C1 70 1 65 6 66 Z'

def symbol(tone='main'):
 pig,fruit,face=('#F2C4C3',GOLD,INK) if tone=='main' else ('#EDB6C4',GOLD,INK) if tone=='rose' else (INK,PAPER,PAPER) if tone=='mono' else (WHITE,INK,INK)
 colored=tone in ['main','rose']
 # Broad soft ears belong to the same contour as the round cheeks.
 body='M31 32 C23 25 22 12 28 11 C36 10 43 17 46 21 C56 17 71 17 81 21 C87 14 96 9 101 13 C106 18 103 28 98 34 C109 45 113 61 110 76 C109 91 100 102 91 108 L88 117 Q86 123 78 122 Q72 122 70 117 L57 117 Q54 123 46 122 Q39 122 38 116 L35 108 C22 102 15 88 16 73 C14 57 20 41 31 32 Z'
 b=f'<path d="{body}" fill="{pig}"/>'
 if colored:
  b+='<path d="M29 17 Q36 19 39 25 Q32 28 29 17 M96 18 Q90 20 88 26 Q96 27 96 18" fill="#DB959F"/>'
 # Low-set eyes, wide cheeks and a soft filled muzzle instead of a severe outline.
 b+=f'<ellipse cx="46" cy="47" rx="3.3" ry="4.2" fill="{face}"/><ellipse cx="78" cy="47" rx="3.3" ry="4.2" fill="{face}"/>'
 snout='#E8A1AC' if colored else face
 nostril='#8B4F5B' if colored else pig
 b+=f'<rect x="46" y="54" width="33" height="23" rx="11.5" fill="{snout}"/><ellipse cx="56" cy="65" rx="2.4" ry="3" fill="{nostril}"/><ellipse cx="69" cy="65" rx="2.4" ry="3" fill="{nostril}"/>'
 b+=f'<path d="M58 81 Q63 85 68 81" fill="none" stroke="{face}" stroke-width="2.3" stroke-linecap="round"/>'
 b+=f'<path d="{BANANA}" fill="{fruit}"/>'
 if colored:
  b+='<path d="M112 46 L119 49" stroke="#9E7332" stroke-width="4" stroke-linecap="round"/>'
  b+='<path d="M10 79 C32 105 72 119 100 87" fill="none" stroke="#D3A331" stroke-width="1.8" stroke-linecap="round"/>'
 b+=f'<path d="M26 73 Q31 85 41 89 M99 69 Q95 82 85 88" fill="none" stroke="{pig}" stroke-width="12" stroke-linecap="round"/>'
 return b

def lockup(tone='main'):
 c=WHITE if tone=='white' else INK
 return a.group(symbol(tone),0,-3,.76)+a.group(a.wordmark(c),120,3)
def app(tone='main'):
 bg=PAPER if tone in ['main','rose'] else INK
 return f'<rect x="4" y="4" width="120" height="120" rx="30" fill="{bg}"/>'+a.group(symbol(tone),7,3,.88)
def write(n,b):(OUT/n).write_text(b,encoding='utf-8')
env=os.environ.copy();env['PATH']='D:/Qt6/Tools/mingw1310_64/bin;D:/Qt6/6.10.2/mingw_64/bin;'+env['PATH'];env['QT_QPA_PLATFORM']='offscreen';env['QT_QPA_FONTDIR']=os.environ.get('SystemRoot','C:/Windows')+'/Fonts'
def render(stem,w,h):
 p=subprocess.run([str(ROOT/'build/render-brand-svg.exe'),str(OUT/(stem+'.svg')),str(OUT/(stem+'.png')),str(w),str(h)],env=env,capture_output=True,text=True)
 if p.returncode:raise RuntimeError(p.stderr)
for tone in ['main','rose','mono','white']:
 write('symbol-'+tone+'.svg',a.svg(symbol(tone)));render('symbol-'+tone,640,640)
 write('lockup-'+tone+'.svg',a.svg(lockup(tone),440,100));render('lockup-'+tone,1320,300)
write('app-icon.svg',a.svg(app()));render('app-icon',512,512)
for z in [16,24,32,48,64]:write(f'icon-{z}.svg',a.svg(app()));render(f'icon-{z}',z,z)
p=a.panel;g=a.group;t=a.text
b=t('BANAPIG / SOFT PIG STUDY · F' if LARGE else 'BANAPIG / NEW DIRECTION · E',64,58,18,MUTED)+t('圆一点，软一点，抱紧一点。' if LARGE else '胖猪猪，抱住一根香蕉。',64,108,35,INK,600)+t('大脸颊、软耳朵、小短手，让猪本身变得可爱。' if LARGE else '不再把身体硬变成香蕉，用一个自然的抱持动作连接两种形象。',64,143,17,MUTED)
b+=p(48,180,980,355)+t('01  主组合 / 杏粉猪＋暖金蕉',80,222,16,MUTED)+g(lockup(),150,282,1.75)
b+=p(1052,180,500,355)+t('02  温柔色样 / 同一造型',1084,222,16,MUTED)+g(symbol('rose'),1190,258,1.65)
b+=p(48,559,480,323)+t('03  抱持关系',80,601,16,MUTED)+g(symbol(),186,631,1.55)
b+=p(552,559,480,323)+t('04  单色 / 负形香蕉',584,601,16,MUTED)+g(symbol('mono'),690,631,1.55)
b+=p(1056,559,496,323,INK)+t('05  反白',1088,601,16,'#B5B7BB')+g(symbol('white'),1195,631,1.55)
b+=p(48,906,980,232)+t('06  实际大小 / 先看整体，再校正细节',80,948,16,MUTED)
x=126
for z in [16,24,32,48,64]:
 encoded=base64.b64encode((OUT/f'icon-{z}.png').read_bytes()).decode();b+=f'<image x="{x}" y="{1020-z/2}" width="{z}" height="{z}" href="data:image/png;base64,{encoded}"/>'+t(str(z)+' px',x,1094,13,MUTED);x+=170
b+=p(1052,906,500,232)+t('造型判断',1084,948,18,INK,600)+t('大圆脸、低眼位、饱满鼻吻。' if LARGE else '圆胖身体，宽耳，正面眼鼻。',1084,991,17)+t('小短手向内抱，香蕉两端外露。' if LARGE else '两手覆盖果身，明确“抱住”。',1084,1029,17)+t('不加衣服、腮红、光泽或果皮纹。',1084,1067,16)
b+=t('设计探索 / 尚未替换生产Logo。小尺寸面部与抱持关系仍需光学校正。',64,1183,15,MUTED)
write('review-board.svg',a.svg(b,1600,1220,PAPER));render('review-board',1600,1220)
m={'status':'hugging-pig-study-not-deployed','files':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in OUT.iterdir() if p.suffix in ['.svg','.png']}};write('manifest.json',json.dumps(m,indent=2)+'\n');print('Hug study rendered:',len(m['files']))
