"""F2 brand refinement with size-specific optical artwork; no deployed assets modified."""
from pathlib import Path
import importlib.util,os,subprocess,base64,json,hashlib
LARGE=True
ROOT=Path(__file__).resolve().parent.parent
s=importlib.util.spec_from_file_location('a',ROOT/'scripts/draw-banapig-logo-v2.py');a=importlib.util.module_from_spec(s);s.loader.exec_module(a)
OUT=ROOT/'docs/design/banapig-logo-v2'/'hug-refined';OUT.mkdir(exist_ok=True)
INK=a.INK;GOLD=a.GOLD;PAPER=a.PAPER;WHITE=a.WHITE;MUTED=a.MUTED;ROSE='#EDB6C4'
from banapig_brand_art import symbol,wordmark

def lockup(tone='main'):
 c=WHITE if tone=='white' else INK
 return a.group(symbol(tone),0,-3,.76)+a.group(wordmark(c),117,3)
def app(tone='main',size=128):
 # Small raster uses an optically simplified, larger unplated silhouette.
 if size<=32:return a.group(symbol(tone,size),1,-1,.99)
 bg=PAPER if tone in ['main','rose'] else INK
 return f'<rect x="4" y="4" width="120" height="120" rx="30" fill="{bg}"/>'+a.group(symbol(tone,size),7,3,.88)

def write(n,b):(OUT/n).write_text(b,encoding='utf-8')
env=os.environ.copy();env['PATH']='D:/Qt6/Tools/mingw1310_64/bin;D:/Qt6/6.10.2/mingw_64/bin;'+env['PATH'];env['QT_QPA_PLATFORM']='offscreen';env['QT_QPA_FONTDIR']=os.environ.get('SystemRoot','C:/Windows')+'/Fonts'
def render(stem,w,h):
 p=subprocess.run([str(ROOT/'build/render-brand-svg.exe'),str(OUT/(stem+'.svg')),str(OUT/(stem+'.png')),str(w),str(h)],env=env,capture_output=True,text=True)
 if p.returncode:raise RuntimeError(p.stderr)
def main():
 for tone in ['main','rose','mono','white']:
  write('symbol-'+tone+'.svg',a.svg(symbol(tone)));render('symbol-'+tone,640,640)
  write('lockup-'+tone+'.svg',a.svg(lockup(tone),440,100));render('lockup-'+tone,1320,300)
 write('app-icon.svg',a.svg(app()));render('app-icon',512,512)
 for z in [16,20,24,32,48,64]:write(f'icon-{z}.svg',a.svg(app(size=z)));render(f'icon-{z}',z,z)
 p=a.panel;g=a.group;t=a.text
 b=t('BANAPIG / REFINED BRAND · F2' if LARGE else 'BANAPIG / NEW DIRECTION · E',64,58,18,MUTED)+t('蕉小猪，轻轻抱住。' if LARGE else '胖猪猪，抱住一根香蕉。',64,108,35,INK,600)+t('保留圆胖角色，收敛香蕉曲线、表情与小尺寸细节。' if LARGE else '不再把身体硬变成香蕉，用一个自然的抱持动作连接两种形象。',64,143,17,MUTED)
 b+=p(48,180,980,355)+t('01  主组合 / 杏粉猪＋暖金蕉',80,222,16,MUTED)+g(lockup(),150,282,1.75)
 b+=p(1052,180,500,355)+t('02  温柔色样 / 同一造型',1084,222,16,MUTED)+g(symbol('rose'),1190,258,1.65)
 b+=p(48,559,480,323)+t('03  抱持关系',80,601,16,MUTED)+g(symbol(),186,631,1.55)
 b+=p(552,559,480,323,PAPER)+t('04  纸白底 / 单色样板',584,601,16,MUTED)+g(symbol('mono'),690,631,1.55)
 b+=p(1056,559,496,323,INK)+t('05  反白',1088,601,16,'#B5B7BB')+g(symbol('white'),1195,631,1.55)
 b+=p(48,906,980,232)+t('06  实际大小 / 先看整体，再校正细节',80,948,16,MUTED)
 x=126
 for z in [16,20,24,32,48,64]:
  encoded=base64.b64encode((OUT/f'icon-{z}.png').read_bytes()).decode();b+=f'<image x="{x}" y="{1020-z/2}" width="{z}" height="{z}" href="data:image/png;base64,{encoded}"/>'+t(str(z)+' px',x,1094,13,MUTED);x+=142
 b+=p(1052,906,500,232)+t('造型判断',1084,948,18,INK,600)+t('大圆脸、低眼位、饱满鼻吻。' if LARGE else '圆胖身体，宽耳，正面眼鼻。',1084,991,17)+t('小短手向内抱，香蕉两端外露。' if LARGE else '两手覆盖果身，明确“抱住”。',1084,1029,17)+t('小图独立校正，不机械缩小插画。',1084,1067,16)
 b+=t('设计收敛稿 / 尚未替换生产Logo。16–24px使用独立光学细节；单色样板按指定底色使用。',64,1183,15,MUTED)
 write('review-board.svg',a.svg(b,1600,1220,PAPER));render('review-board',1600,1220)
 hero=p(0,0,1200,430,PAPER)+g(lockup(),116,90,2.2)
 write('brand-preview.svg',a.svg(hero,1200,430));render('brand-preview',1200,430)
 context=p(0,0,1200,430,PAPER)+t('侧栏比例 / 图形约40px、组合约180px',48,52,19,MUTED)
 context+=p(48,82,300,286,'#EEEDE8')+g(lockup(),76,120,.41)+t('总览',84,214,18)+t('代理   隧道',84,269,18)+t('运行',84,324,18)
 context+=p(372,82,780,286,INK)+g(lockup('white'),416,154,1.5)
 write('context-study.svg',a.svg(context,1200,430));render('context-study',1200,430)
 m={'status':'hugging-pig-study-not-deployed','files':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in OUT.iterdir() if p.suffix in ['.svg','.png']}};write('manifest.json',json.dumps(m,indent=2)+'\n');print('Hug study rendered:',len(m['files']))

if __name__=="__main__":main()
