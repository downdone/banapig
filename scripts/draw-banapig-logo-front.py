"""Front-facing full-bodied Banapig B study. Retains A and production artwork."""
from pathlib import Path
import importlib.util,os,subprocess,base64,json,hashlib
ROOT=Path(__file__).resolve().parent.parent
spec=importlib.util.spec_from_file_location('a',ROOT/'scripts/draw-banapig-logo-v2.py');a=importlib.util.module_from_spec(spec);spec.loader.exec_module(a)
OUT=ROOT/'docs/design/banapig-logo-v2/front-study';OUT.mkdir(exist_ok=True)
INK=a.INK;GOLD=a.GOLD;PAPER=a.PAPER;WHITE=a.WHITE;MUTED=a.MUTED
# Cheeks continue into the banana belly. No independent circular head exists.
CONTOUR='M25 23 C19 18 10 12 8 17 C6 22 12 31 15 34 C7 43 7 59 11 74 C18 104 41 121 68 120 C98 119 118 98 121 73 C122 67 118 65 115 71 C104 88 88 92 72 85 C59 79 54 69 58 61 C63 55 67 49 66 40 C65 34 62 29 58 27 C64 24 72 17 67 14 C62 12 52 19 47 23 C39 18 32 19 25 22 Z'
def symbol(color=GOLD,small=False):
 detail=INK if color==GOLD else PAPER if color==INK else INK
 b=f'<path d="{CONTOUR}" fill="{color}"/>'
 if not small and color==GOLD:
  b+=f'<path d="M13 20 L21 27 L15 28 Z M62 19 L53 27 L62 25 Z" fill="{detail}" opacity=".24"/>'
 b+=f'<ellipse cx="26" cy="36" rx="2.8" ry="3.3" fill="{detail}"/><ellipse cx="51" cy="36" rx="2.8" ry="3.3" fill="{detail}"/>'
 b+=f'<rect x="23" y="43" width="32" height="20" rx="10" fill="none" stroke="{detail}" stroke-width="2.8"/>'
 b+=f'<ellipse cx="33" cy="53" rx="2.4" ry="3.3" fill="{detail}"/><ellipse cx="45" cy="53" rx="2.4" ry="3.3" fill="{detail}"/>'
 return b
svg=a.svg;g=a.group;t=a.text;panel=a.panel

def lockup(c=INK,m=GOLD):return g(symbol(m),0,0,.76)+g(a.wordmark(c),120,3)
def app(small=False):return f'<rect x="4" y="4" width="120" height="120" rx="30" fill="{INK}"/>'+g(symbol(GOLD,small),8,5,.86)
def write(name,body): (OUT/name).write_text(body,encoding='utf-8')
env=os.environ.copy();env['PATH']='D:/Qt6/Tools/mingw1310_64/bin;D:/Qt6/6.10.2/mingw_64/bin;'+env['PATH'];env['QT_QPA_PLATFORM']='offscreen';env['QT_QPA_FONTDIR']=os.environ.get('SystemRoot','C:/Windows')+'/Fonts'
def render(stem,w,h):
 r=subprocess.run([str(ROOT/'build/render-brand-svg.exe'),str(OUT/(stem+'.svg')),str(OUT/(stem+'.png')),str(w),str(h)],env=env,capture_output=True,text=True)
 if r.returncode:raise RuntimeError(r.stderr)
for n,c in [('gold',GOLD),('black',INK),('white',WHITE)]:write('symbol-'+n+'.svg',svg(symbol(c)));render('symbol-'+n,640,640)
for n,c,m in [('gold',INK,GOLD),('black',INK,INK),('white',WHITE,WHITE)]:write('lockup-'+n+'.svg',svg(lockup(c,m),440,100));render('lockup-'+n,1320,300)
write('app-icon.svg',svg(app()));render('app-icon',512,512)
for size in [16,20,24,32,48,64]:write(f'icon-{size}.svg',svg(app(size<=24)));render(f'icon-{size}',size,size)
b=t('BANAPIG / VI 2.0 · B',64,58,18,MUTED)+t('更饱满，更像一只猪。',64,108,35,INK,600)+t('正面耳、眼、鼻；头与香蕉仍是一个轮廓。',64,143,17,MUTED)
b+=panel(48,180,980,350)+t('01  正面主方案',80,220,15,MUTED)+g(lockup(),161,285,1.75)
b+=panel(1052,180,500,350,INK)+t('02  应用图标',1084,220,15,'#B5B7BB')+g(app(),1192,256,1.63)
b+=panel(48,554,724,306)+t('03  轮廓对照 · A → B',80,594,15,MUTED)+g(a.symbol(INK),161,624,1.35)+g(symbol(INK),489,619,1.35)+t('A / 侧面、轻量',151,831,15,MUTED)+t('B / 正面、饱满',486,831,15,MUTED)
b+=panel(796,554,362,306)+t('04  单色',826,594,15,MUTED)+g(symbol(INK),889,625,1.42)
b+=panel(1182,554,370,306,INK)+t('05  反白',1212,594,15,'#B5B7BB')+g(symbol(WHITE),1278,625,1.42)
b+=panel(48,884,980,240)+t('06  实际像素 · 小图省略耳内细节',80,926,15,MUTED)
x=105
for size in [16,20,24,32,48,64]:
 encoded=base64.b64encode((OUT/f'icon-{size}.png').read_bytes()).decode();b+=f'<image x="{x}" y="{1000-size/2}" width="{size}" height="{size}" href="data:image/png;base64,{encoded}"/>'+t(str(size)+' px',x,1082,13,MUTED);x+=145
b+=panel(1052,884,500,240)+t('本轮只调整形态',1084,926,17,INK,600)+t('腹弧增厚，头端加宽。',1084,973,18)+t('保留克制的眼、耳和椭圆鼻。',1084,1013,18)+t('不加独立圆脸、嘴、腮红和光泽。',1084,1053,17)
b+=t('设计评审稿 / 尚未替换应用资源',64,1171,14,MUTED)
write('review-board.svg',svg(b,1600,1210,PAPER));render('review-board',1600,1210)
manifest={'status':'front-study-not-deployed','files':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in OUT.iterdir() if p.suffix in ['.svg','.png']}};write('manifest.json',json.dumps(manifest,indent=2)+'\n')
print('Rendered front study:',len(manifest['files']),'files')
