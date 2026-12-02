"""VI 2.0 review artwork only; never modifies deployed Banapig assets."""
from pathlib import Path
import os,subprocess,json,hashlib,base64
ROOT=Path(__file__).resolve().parent.parent
OUT=ROOT/'docs/design/banapig-logo-v2'
INK='#26282C';GOLD='#EFC34A';PAPER='#F6F5F1';MUTED='#74767B';WHITE='#FFFFFF'
# A single silhouette: two restrained ears turn into the thick banana terminal.
CONTOUR='M28 25 C22 19 15 16 13 20 C11 24 15 32 18 36 C10 47 10 60 13 73 C20 100 42 117 68 116 C94 115 113 96 116 73 C117 67 114 66 111 71 C100 86 85 92 70 88 C54 84 43 73 43 62 C43 58 47 56 52 56 L57 56 C61 56 63 53 63 49 L63 44 C63 40 60 38 56 38 L52 38 C50 33 47 30 43 28 L47 21 C49 17 46 15 42 18 L34 25 C32 25 30 25 28 25 Z'
COUNTERS='M50 44 C50 42 53.5 42 53.5 44 V48 C53.5 50 50 50 50 48 Z M57 44 C57 42 60.5 42 60.5 44 V48 C60.5 50 57 50 57 48 Z'

def symbol(color=INK):return f'<path fill="{color}" fill-rule="evenodd" d="{CONTOUR} {COUNTERS}"/>'
def wordmark(color=INK):
 def bowl(x):return f'M{x} 44 C{x} 33 {x+6} 26 {x+15} 26 C{x+25} 26 {x+30} 33 {x+30} 44 C{x+30} 55 {x+25} 62 {x+15} 62 C{x+6} 62 {x} 55 {x} 44'
 def a(x):return f'M{x+30} 27 V62 M{x+30} 44 C{x+30} 33 {x+24} 26 {x+15} 26 C{x+5} 26 {x} 33 {x} 44 C{x} 55 {x+5} 62 {x+15} 62 C{x+24} 62 {x+30} 55 {x+30} 44'
 paths=[f'M10 10 V62 {bowl(10)}',a(58),'M106 27 V62 M106 42 C106 21 136 21 136 42 V62',a(154),f'M202 27 V79 {bowl(202)}','M251 28 V62',f'{bowl(273)} M303 27 V65 C303 76 297 81 287 81 C281 81 276 79 272 76']
 return f'<g fill="none" stroke="{color}" stroke-width="6.8" stroke-linecap="butt" stroke-linejoin="round">'+''.join(f'<path d="{p}"/>' for p in paths)+f'</g><rect x="247.6" y="10" width="6.8" height="6.8" rx="2.4" fill="{color}"/>'
def svg(body,w=128,h=128,bg=None):return f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}">'+(f'<rect width="{w}" height="{h}" fill="{bg}"/>' if bg else '')+body+'</svg>'
def write(name,body): (OUT/name).write_text(body,encoding='utf-8')
def group(body,x,y,scale=1):return f'<g transform="translate({x} {y}) scale({scale})">{body}</g>'
def text(t,x,y,size=16,color=INK,weight=400):return f'<text x="{x}" y="{y}" font-family="Microsoft YaHei UI,Segoe UI,sans-serif" font-size="{size}" font-weight="{weight}" fill="{color}">{t}</text>'
def lockup(color=INK,mark=INK):return group(symbol(mark),0,0,.76)+group(wordmark(color),120,3,1)
def app():return f'<rect x="4" y="4" width="120" height="120" rx="30" fill="{INK}"/>'+group(symbol(GOLD),9,8,.86)
def panel(x,y,w,h,bg=WHITE):return f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="18" fill="{bg}"/>'
def main():
 OUT.mkdir(exist_ok=True)
 for name,color in [('black',INK),('gold',GOLD),('white',WHITE)]:write(f'symbol-{name}.svg',svg(symbol(color)))
 write('wordmark.svg',svg(wordmark(),318,92))
 for name,c,m in [('black',INK,INK),('gold',INK,GOLD),('white',WHITE,WHITE)]:write('lockup-'+name+'.svg',svg(lockup(c,m),440,100))
 write('app-icon.svg',svg(app()))
 env=os.environ.copy();env['PATH']='D:/Qt6/Tools/mingw1310_64/bin;D:/Qt6/6.10.2/mingw_64/bin;'+env['PATH'];env['QT_QPA_PLATFORM']='offscreen';env['QT_QPA_FONTDIR']=os.environ.get('SystemRoot','C:/Windows')+'/Fonts'
 def render(stem,w,h):
  p=subprocess.run([str(ROOT/'build/render-brand-svg.exe'),str(OUT/(stem+'.svg')),str(OUT/(stem+'.png')),str(w),str(h)],env=env,capture_output=True,text=True)
  if p.returncode:raise RuntimeError(p.stderr)
 for name in ['black','gold','white']:render('symbol-'+name,512,512)
 render('wordmark',1272,368)
 for name in ['black','gold','white']:render('lockup-'+name,1320,300)
 render('app-icon',512,512)
 for size in [16,20,24,32,48,64,128]:write(f'icon-{size}.svg',svg(app()));render(f'icon-{size}',size,size)
 # Review board: honest monochrome and actual-pixel tests, no merchandising scenery.
 b=text('banapig / VI 2.0',64,65,22,INK,600)+text('一体符号 · 主方案评审稿',64,105,34,INK,600)+text('一个轮廓，两种记忆。先看结构，再看颜色。',64,139,16,MUTED)
 b+=text('DESIGN STUDY / NOT DEPLOYED',1205,65,12,MUTED)
 b+=panel(48,175,950,330)+panel(1022,175,530,330,INK)
 b+=text('01  主组合 / 黑白优先',76,211,14,MUTED)+group(lockup(),175,275,1.56)
 b+=text('02  应用图标',1050,211,14,'#AAAEB4')+group(app(),1190,247,1.48)
 b+=panel(48,529,478,286)+panel(550,529,478,286)+panel(1052,529,500,286,INK)
 b+=text('03  暖金 / 单一品牌色',76,566,14,MUTED)+group(symbol(GOLD),202,595,1.27)
 b+=text('04  单色 / 轮廓检验',578,566,14,MUTED)+group(symbol(),704,595,1.27)
 b+=text('05  反白 / 结构不变',1080,566,14,'#AAAEB4')+group(symbol(WHITE),1202,595,1.27)
 b+=panel(48,839,950,255)+text('06  实际像素 / 不放大伪装细节',76,878,14,MUTED)
 x=96
 for size in [16,20,24,32,48,64]:
  encoded=base64.b64encode((OUT/f'icon-{size}.png').read_bytes()).decode()
  b+=f'<image x="{x}" y="{956-size/2}" width="{size}" height="{size}" href="data:image/png;base64,{encoded}"/>'+text(str(size)+' px',x,1025,13,MUTED);x+=136
 b+=panel(1022,839,530,255)+text('07  组合规则',1050,878,14,MUTED)
 for i,t in enumerate(['连续外轮廓，不叠圆猪头。','不画表情、腮红、果皮和高光。','主标仅黑 / 白 / 暖金三种用法。','粉色留在辅助插画，不参与主标。']):b+=text(t,1050,921+i*36,17,INK)
 b+=text('原创矢量草案 · 待评审 / 当前应用资源不变',64,1140,14,MUTED)
 write('review-board.svg',svg(b,1600,1180,PAPER));render('review-board',1600,1180)
 # Context specimens, not screenshots or claims of implementation.
 c=text('VI 2.0 / 软件使用样板',64,69,30,INK,600)+text('布局示意，非已实现界面。观察身份在常用尺寸下是否克制、清楚。',64,106,16,MUTED)
 c+=panel(48,148,350,660,'#EEEDE8')+group(lockup(),80,188,.65)+text('总览',96,315,20)+text('代理    隧道',96,387,18)+text('运行',96,463,18)+text('配置',96,531,18)+text('连接',96,599,18)+text('日志',96,667,18)
 c+=panel(422,148,1130,246)+group(lockup(INK,GOLD),482,198,1.55)+text('代理与隧道，一个窗口管好。',482,358,20,MUTED)
 c+=panel(422,418,550,390)+text('桌面图标',454,462,16,MUTED)+group(app(),610,501,1.65)+text('banapig',657,763,18)
 c+=panel(996,418,556,390,INK)+text('深色品牌组合',1028,462,16,'#AAAEB4')+group(lockup(WHITE,GOLD),1044,566,1.04)
 c+=text('主符号、字标和留白保持同一套规则；不把功能卡片染成品牌色。',64,868,17,MUTED)
 write('context-study.svg',svg(c,1600,920,PAPER));render('context-study',1600,920)
 manifest={'status':'design-review-not-deployed','vi':'docs/design/banapig-vi.md#13','files':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(OUT.iterdir()) if p.suffix in ['.svg','.png']}}
 write('manifest.json',json.dumps(manifest,ensure_ascii=False,indent=2)+'\n')
 print('Rendered',len(manifest['files']),'review files to',OUT)
if __name__=='__main__':main()
