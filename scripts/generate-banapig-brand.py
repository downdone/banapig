"""Reproducible exports of the user-approved F2 identity. Authoring only."""
from pathlib import Path
import argparse,base64,hashlib,json,os,struct,subprocess,shutil
import banapig_brand_art as art
from check_brand_assets import master_hashes
ROOT=Path(__file__).resolve().parent.parent
OUT=ROOT/'docs/design/banapig-assets'
def main():
 parser=argparse.ArgumentParser();parser.add_argument('--renderer',type=Path,required=True);parser.add_argument('--screenshot',type=Path);args=parser.parse_args()
 OUT.mkdir(parents=True,exist_ok=True)
 env=os.environ.copy();env.setdefault('QT_QPA_PLATFORM','offscreen');env.setdefault('QT_QPA_FONTDIR',os.environ.get('SystemRoot','C:/Windows')+'/Fonts')
 def write(name,body,w=128,h=128,bg=None):
  path=OUT/(name+'.svg');path.write_text(art.svg(body,w,h,bg),encoding='utf-8')
  scale=2 if w<600 else 1
  subprocess.run([str(args.renderer.resolve()),str(path),str(path.with_suffix('.png')),str(w*scale),str(h*scale)],env=env,check=True)
 def text(t,x,y,size=20,c=art.INK):return f'<text x="{x}" y="{y}" font-family="Microsoft YaHei UI,Segoe UI,sans-serif" font-size="{size}" fill="{c}">{t}</text>'
 g=art.group
 write('banapig-symbol',art.symbol())
 write('banapig-symbol-mono',art.symbol('mono'),bg=art.PAPER)
 write('banapig-symbol-white',art.symbol('white'),bg=art.INK)
 for name in ['wink','resting','focus']:write('banapig-mascot-'+name,art.symbol())
 write('banapig-expression-family',g(art.symbol(),38,20)+text('固定主表情 · 不随状态改脸',202,92),660,180,art.PAPER)
 write('banapig-app-icon',art.app())
 write('banapig-app-icon-small',art.app(16))
 for name,c in [('dark',art.INK),('white',art.WHITE),('pink','#8C4055')]:write('banapig-wordmark-'+name,art.wordmark(c),318,92)
 for name,tone in [('light','main'),('dark','white')]:
  write('banapig-lockup-'+name,art.lockup(tone),440,100)
  write('banapig-stacked-'+name,g(art.symbol(tone),95,0)+g(art.wordmark(art.WHITE if tone=='white' else art.INK),0,148),318,242)
 pattern=''.join(g(art.symbol(),x,y,.34) for y in range(0,400,100) for x in range(0,640,106))
 write('banapig-pattern','<g opacity=".12">'+pattern+'</g>',640,400,art.PAPER)
 hero=g(art.lockup(),65,50,1.3)+text('代理与隧道，一个窗口管好。',76,250,35)+g(art.symbol(),78,310,1.65)
 if args.screenshot:
  data=base64.b64encode(args.screenshot.read_bytes()).decode();hero+=f'<image x="400" y="300" width="720" height="440" href="data:image/png;base64,{data}"/>'
 else:hero+=text('Banapig · 双链路网络助手',400,430,27)+text('Windows',400,483,19,art.MUTED)
 write('banapig-release-cover',hero,1200,800,art.PAPER)
 write('banapig-download-card',g(art.lockup(),40,36,1.05)+text('Banapig · Windows',40,227,25),600,300,art.PAPER)
 write('banapig-business-card',g(art.lockup(),36,45,1.05)+text('代理与隧道，一个窗口管好。',40,235,22),600,320,art.PAPER)
 board=g(art.lockup(),50,48,1.6)+g(art.symbol(),68,270,1.7)+g(art.symbol('mono'),440,270,1.7)+g(art.symbol('white'),812,270,1.7)
 board+='<rect x="790" y="245" width="320" height="275" rx="20" fill="'+art.INK+'"/>'+g(art.symbol('white'),850,270,1.7)
 board+=text('杏粉角色 / 暖金香蕉 / 石墨字标 / 中性界面',60,590,24)
 for i,z in enumerate([16,20,24,32,48,64]):board+=g(art.app(z),72+i*155,670-z/2,z/128)+text(str(z)+'px',64+i*155,742,17)
 write('banapig-brand-board',board,1200,800,art.PAPER)
 frames=[]
 for size in [16,20,24,32,48,64,128,256,512,1024]:
  name=f'banapig-icon-{size}';source=OUT/(name+'.svg');target=OUT/(name+'.png');source.write_text(art.svg(art.app(size)),encoding='utf-8')
  subprocess.run([str(args.renderer.resolve()),str(source),str(target),str(size),str(size)],env=env,check=True)
  if size<=256:frames.append((size,target.read_bytes()))
 data=b'';entries=b'';offset=6+16*len(frames)
 for size,png in frames:
  entries+=struct.pack('<BBBBHHII',size%256,size%256,0,0,1,32,len(png),offset);data+=png;offset+=len(png)
 (OUT/'banapig-app-icon.ico').write_bytes(struct.pack('<HHH',0,1,len(frames))+entries+data)
 assets={p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(OUT.iterdir()) if p.suffix in ('.svg','.png','.ico')}
 (OUT/'manifest.json').write_text(json.dumps({'schema':1,'identity':'Banapig-F2-approved','creator':'Original Banapig VI 2.0','files':assets},ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
 runtime=ROOT/'resources/brand';runtime.mkdir(parents=True,exist_ok=True)
 names=[f'banapig-icon-{z}.png' for z in [16,20,24,32,48,64,128,256]]+['banapig-symbol.png','banapig-wordmark-dark.png','banapig-wordmark-white.png','banapig-app-icon.ico','banapig-wordmark-dark.svg','banapig-wordmark-white.svg']
 for name in names:shutil.copyfile(OUT/name,runtime/name)
 record={'schema':1,'master':'scripts/banapig_brand_art.py','master_sha256':master_hashes(ROOT/'scripts/banapig_brand_art.py')[0],'files':{name:hashlib.sha256((runtime/name).read_bytes()).hexdigest() for name in names}}
 (runtime/'manifest.json').write_text(json.dumps(record,indent=2)+'\n',encoding='utf-8')
 print('Generated',len(assets),'brand exports and',len(names),'runtime assets')
if __name__=='__main__':main()
