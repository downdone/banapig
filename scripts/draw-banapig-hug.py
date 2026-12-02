"""E concept: a plump pig actually holding a banana. Design-only SVG artwork."""
from pathlib import Path
import importlib.util,os,subprocess,base64,json,hashlib,argparse
parser=argparse.ArgumentParser();parser.add_argument("--large-banana",action="store_true");LARGE=parser.parse_args().large_banana
ROOT=Path(__file__).resolve().parent.parent
s=importlib.util.spec_from_file_location('a',ROOT/'scripts/draw-banapig-logo-v2.py');a=importlib.util.module_from_spec(s);s.loader.exec_module(a)
OUT=ROOT/'docs/design/banapig-logo-v2'/('hug-large-banana' if LARGE else 'hug-study');OUT.mkdir(exist_ok=True)
INK=a.INK;GOLD=a.GOLD;PAPER=a.PAPER;WHITE=a.WHITE;MUTED=a.MUTED;ROSE='#EDB6C4'
# Head and plump body share a silhouette. Ears and feet are not pasted discs.
PIG='M35 27 C29 20 25 10 31 10 C39 10 47 19 49 21 C59 18 70 18 80 22 C85 16 95 8 99 12 C103 16 98 26 95 31 C106 42 111 59 111 77 C111 96 102 110 88 115 L88 119 Q88 123 80 123 L72 123 Q68 123 67 119 L58 119 Q56 123 51 123 L43 123 Q36 123 37 118 L37 115 C22 110 16 95 17 78 C18 55 22 39 35 27 Z'
BANANA='M23 78 C43 92 79 88 102 63 L105 56 C106 53 108 53 110 55 L114 58 C116 59 115 62 112 65 C108 93 88 111 65 110 C43 109 25 97 20 85 C18 81 19 77 23 78 Z'

if LARGE:
 BANANA='M6 66 C26 91 76 107 110 58 L112 45 C112 42 115 40 118 42 L123 45 C125 46 125 49 122 51 L120 60 C116 90 96 114 70 116 C40 118 13 100 4 77 C1 70 1 65 6 66 Z'

def symbol(tone='main'):
 pig,fruit,face=(INK,GOLD,PAPER) if tone=='main' else (ROSE,GOLD,INK) if tone=='rose' else (INK,PAPER,PAPER) if tone=='mono' else (WHITE,INK,INK)
 b=('<g transform="translate(6 0) scale(.92 1)">' if LARGE else '')+f'<path d="{PIG}" fill="{pig}"/>'
 if LARGE:
  b+=f'<path d="M45 41 Q49 35 53 41 M74 41 Q78 35 82 41" fill="none" stroke="{face}" stroke-width="2.8" stroke-linecap="round"/>'
 else:
  b+=f'<ellipse cx="49" cy="40" rx="2.8" ry="3.4" fill="{face}"/><ellipse cx="78" cy="40" rx="2.8" ry="3.4" fill="{face}"/>'
 b+=f'<rect x="48" y="48" width="32" height="20" rx="10" fill="none" stroke="{face}" stroke-width="3"/><ellipse cx="58" cy="58" rx="2.4" ry="3.2" fill="{face}"/><ellipse cx="70" cy="58" rx="2.4" ry="3.2" fill="{face}"/>'
 if LARGE:b+=f'<path d="M57 73 Q64 80 71 73" fill="none" stroke="{face}" stroke-width="2.8" stroke-linecap="round"/>'
 if LARGE:b+='</g>'
 b+=f'<path d="{BANANA}" fill="{fruit}"/>'
 if LARGE and tone in ['main','rose']:
  b+=f'<path d="M112 46 L119 49" stroke="{pig}" stroke-width="4" stroke-linecap="round"/>'
 # Small arms are in the foreground of the fruit, so the pose reads as holding.
 left,right,width=('M28 72 Q31 85 41 94','M102 64 Q99 81 88 91',9) if LARGE else ('M26 68 Q30 76 39 85','M103 60 Q98 70 89 78',12)
 b+=f'<path d="{left}" fill="none" stroke="{pig}" stroke-width="{width}" stroke-linecap="round"/><path d="{right}" fill="none" stroke="{pig}" stroke-width="{width}" stroke-linecap="round"/>'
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
b=t('BANAPIG / HUG STUDY · E2' if LARGE else 'BANAPIG / NEW DIRECTION · E',64,58,18,MUTED)+t('香蕉放大，抱持更清楚。' if LARGE else '胖猪猪，抱住一根香蕉。',64,108,35,INK,600)+t('果形超出猪身，两端和果柄完整露出，减少手臂遮挡。' if LARGE else '不再把身体硬变成香蕉，用一个自然的抱持动作连接两种形象。',64,143,17,MUTED)
b+=p(48,180,980,355)+t('01  主组合 / 石墨猪＋暖金蕉',80,222,16,MUTED)+g(lockup(),150,282,1.75)
b+=p(1052,180,500,355)+t('02  温柔色样 / 同一造型',1084,222,16,MUTED)+g(symbol('rose'),1190,258,1.65)
b+=p(48,559,480,323)+t('03  抱持关系',80,601,16,MUTED)+g(symbol(),186,631,1.55)
b+=p(552,559,480,323)+t('04  单色 / 负形香蕉',584,601,16,MUTED)+g(symbol('mono'),690,631,1.55)
b+=p(1056,559,496,323,INK)+t('05  反白',1088,601,16,'#B5B7BB')+g(symbol('white'),1195,631,1.55)
b+=p(48,906,980,232)+t('06  实际大小 / 先看整体，再校正细节',80,948,16,MUTED)
x=126
for z in [16,24,32,48,64]:
 encoded=base64.b64encode((OUT/f'icon-{z}.png').read_bytes()).decode();b+=f'<image x="{x}" y="{1020-z/2}" width="{z}" height="{z}" href="data:image/png;base64,{encoded}"/>'+t(str(z)+' px',x,1094,13,MUTED);x+=170
b+=p(1052,906,500,232)+t('造型判断',1084,948,18,INK,600)+t('大猪身＋笑眼，香蕉约为身宽1.4倍。' if LARGE else '圆胖身体，宽耳，正面眼鼻。',1084,991,17)+t('双手搭住果身，保留完整两端。' if LARGE else '两手覆盖果身，明确“抱住”。',1084,1029,17)+t('不加衣服、腮红、光泽或果皮纹。',1084,1067,16)
b+=t('设计探索 / 尚未替换生产Logo。小尺寸面部与抱持关系仍需光学校正。',64,1183,15,MUTED)
write('review-board.svg',a.svg(b,1600,1220,PAPER));render('review-board',1600,1220)
m={'status':'hugging-pig-study-not-deployed','files':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in OUT.iterdir() if p.suffix in ['.svg','.png']}};write('manifest.json',json.dumps(m,indent=2)+'\n');print('Hug study rendered:',len(m['files']))
