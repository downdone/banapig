"""Original banapig/pig vector masters and reproducible VI exports. Authoring only."""
import argparse, json, hashlib, struct, subprocess, base64
from pathlib import Path

ROOT=Path(__file__).resolve().parent.parent
OUT=ROOT/'docs/design/banapig-assets'
PINK='#F3B3C9'; DEEP='#C8376D'; CREAM='#FFF8E7'; INK='#29252C'; BANANA='#FFD66E'; PRIMARY='#006CDE'
CHANGED=set()

def svg(body,w=128,h=128,bg=''):
    return f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}" role="img" aria-label="banapig">'+(f'<rect width="{w}" height="{h}" fill="{bg}"/>' if bg else '')+body+'</svg>'

def mascot(mono=None,small=False):
    body=mono or BANANA; edge=mono or '#D49C2F'; head=mono or PINK; head_edge=mono or '#D66C90'; detail='#75334F'
    result=f'<path d="M28 29 C25 49 38 73 60 81 C80 88 98 79 108 64 C107 89 88 108 64 107 C34 106 14 83 14 53 C14 43 17 34 22 28 Z" fill="{body}" stroke="{edge}" stroke-width="3.5" stroke-linejoin="round"/>'
    result+=f'<path d="M105 65 Q111 59 113 63 Q115 67 108 71" fill="{edge}"/>'
    if not mono and not small:
        result+='<path d="M24 49 C25 72 39 93 61 99" fill="none" stroke="#FFF0B9" stroke-width="5" stroke-linecap="round"/>'
    # One pig head at the banapig tip; the body stays free of a second face.
    result+=f'<path d="M13 17 L11 7 Q12 2 17 6 L25 15 M33 14 L39 5 Q43 2 45 8 L44 21" fill="{head}" stroke="{head_edge}" stroke-width="3" stroke-linejoin="round"/>'
    result+=f'<ellipse cx="28" cy="28" rx="20" ry="18" fill="{head}" stroke="{head_edge}" stroke-width="3"/>'
    features='<circle cx="20" cy="25" r="2.3"/><circle cx="36" cy="25" r="2.3"/>'
    features+='<ellipse cx="28" cy="34" rx="9.5" ry="7"/>'
    if mono:
        holes=f'<g fill="black">{features}</g><ellipse cx="24.5" cy="34" rx="1.6" ry="2" fill="white"/><ellipse cx="31.5" cy="34" rx="1.6" ry="2" fill="white"/>'
        return f'<defs><mask id="face" maskUnits="userSpaceOnUse" x="0" y="0" width="128" height="128"><rect width="128" height="128" fill="white"/>{holes}</mask></defs><g mask="url(#face)">{result}</g>'
    result+=f'<circle cx="20" cy="25" r="2.3" fill="{detail}"/><circle cx="36" cy="25" r="2.3" fill="{detail}"/>'
    result+='<ellipse cx="28" cy="34" rx="9.5" ry="7" fill="#FBD5E2"/>'
    result+=f'<ellipse cx="24.5" cy="34" rx="1.6" ry="2" fill="{DEEP}"/><ellipse cx="31.5" cy="34" rx="1.6" ry="2" fill="{DEEP}"/>'
    if not small:
        result+='<ellipse cx="13.5" cy="33" rx="3" ry="2" fill="#EB7DA2" opacity=".55"/><ellipse cx="42.5" cy="33" rx="3" ry="2" fill="#EB7DA2" opacity=".55"/>'
    return result

def wordmark(color=INK):
    # Original rounded lowercase banapig, with matched bowls and short descenders.
    shapes='<path d="M10 61 V9 M10 44 C10 20 44 20 44 44 C44 69 10 69 10 44"/>'
    def a(x):return f'<path d="M{x+34} 61 V29 M{x+34} 44 C{x+34} 20 {x} 20 {x} 44 C{x} 69 {x+34} 69 {x+34} 44"/>'
    def n(x):return f'<path d="M{x} 61 V29 M{x} 43 C{x} 21 {x+34} 21 {x+34} 43 V61"/>'
    shapes+=a(64)+n(118)+a(172)
    shapes+='<path d="M226 81 V29 M226 44 C226 20 260 20 260 44 C260 69 226 69 226 44"/>'
    shapes+='<path d="M280 32 V61"/><circle cx="280" cy="14" r="4.5" fill="'+color+'" stroke="none"/>'
    shapes+='<path d="M336 29 V66 Q336 82 319 82 Q309 82 304 77 M336 44 C336 20 302 20 302 44 C302 69 336 69 336 44"/>'
    return f'<g fill="none" stroke="{color}" stroke-width="9" stroke-linecap="round" stroke-linejoin="round">{shapes}</g>'

def write(name,text):
    target=OUT/name
    if not target.exists() or target.read_text(encoding='utf-8')!=text:
        target.write_text(text,encoding='utf-8'); CHANGED.add(name)

def main():
    parser=argparse.ArgumentParser();parser.add_argument('--renderer',type=Path,required=True);parser.add_argument('--screenshot',type=Path);args=parser.parse_args()
    OUT.mkdir(parents=True,exist_ok=True)
    write('banapig-symbol.svg',svg(mascot()))
    write('banapig-symbol-mono.svg',svg(mascot(INK)))
    write('banapig-symbol-white.svg',svg(mascot('#FFFFFF')))
    base=mascot()
    eyes=['<circle cx="20" cy="25" r="2.3" fill="#75334F"/>','<circle cx="36" cy="25" r="2.3" fill="#75334F"/>']
    wink=base.replace(eyes[1],'<path d="M32 25 Q36 21 40 25" fill="none" stroke="#75334F" stroke-width="2.5" stroke-linecap="round"/>')
    resting=base.replace(eyes[0],'<path d="M16 25 Q20 28 24 25" fill="none" stroke="#75334F" stroke-width="2.5" stroke-linecap="round"/>').replace(eyes[1],'<path d="M32 25 Q36 28 40 25" fill="none" stroke="#75334F" stroke-width="2.5" stroke-linecap="round"/>')
    focus=base+'<path d="M16 18 L23 20 M33 20 L40 18" fill="none" stroke="#75334F" stroke-width="2" stroke-linecap="round"/>'
    for name,art in [('wink',wink),('resting',resting),('focus',focus)]:write(f'banapig-mascot-{name}.svg',svg(art))
    family=''.join(f'<g transform="translate({24+i*154} 18)">{art}</g><text x="{28+i*154}" y="174" font-family="Segoe UI" font-size="16" fill="{INK}">{name}</text>' for i,(name,art) in enumerate([('Standard',base),('Wink',wink),('Rest',resting),('Focus',focus)]))
    write('banapig-expression-family.svg',svg(family,660,200,'#F7F8FA'))
    tile=f'<rect x="4" y="4" width="120" height="120" rx="32" fill="{CREAM}"/>'
    write('banapig-app-icon.svg',svg(tile+mascot()))
    write('banapig-app-icon-small.svg',svg(tile+mascot(small=True)))
    for name,c in [('dark',INK),('white','#FFFFFF'),('pink',DEEP)]:write(f'banapig-wordmark-{name}.svg',svg(wordmark(c),350,92))
    for name,c in [('light',INK),('dark','#FFFFFF')]:
        write(f'banapig-lockup-{name}.svg',svg(f'<g transform="translate(0 0)">{mascot()}</g><g transform="translate(142 5) scale(1.25)">{wordmark(c)}</g>',600,128))
        write(f'banapig-stacked-{name}.svg',svg(f'<g transform="translate(100 0)">{mascot()}</g><g transform="translate(0 150)">{wordmark(c)}</g>',350,250))
    pattern=''.join(f'<g transform="translate({x} {y}) scale(.38)" opacity=".16">{mascot()}</g>' for y in range(0,400,80) for x in range(-20,640,80))
    write('banapig-pattern.svg',svg(pattern,640,400,CREAM))
    # Neutral product-first campaign: one small mascot, a real UI capture when supplied.
    word=f'<g transform="translate(76 52)">{wordmark()}</g>'
    hero=word+f'<text x="80" y="185" font-family="Microsoft YaHei UI" font-size="21" fill="#626269">Banapig · 双链路网络助手</text>'
    hero+=f'<text x="78" y="270" font-family="Microsoft YaHei UI" font-size="42" font-weight="600" fill="{INK}">代理与隧道</text><text x="78" y="330" font-family="Microsoft YaHei UI" font-size="42" font-weight="600" fill="{INK}">一个窗口管好</text>'
    hero+=f'<g transform="translate(84 368) scale(1.55)">{mascot()}</g><path d="M278 572 Q640 460 1110 570" fill="none" stroke="{BANANA}" stroke-width="12" stroke-linecap="round"/>'
    if args.screenshot:
        encoded=base64.b64encode(args.screenshot.read_bytes()).decode()
        hero+=f'<rect x="552" y="120" width="604" height="426" rx="18" fill="white" stroke="#D5D5DA"/><image x="564" y="132" width="580" height="400" preserveAspectRatio="xMidYMid meet" href="data:image/png;base64,{encoded}"/><text x="568" y="570" font-family="Microsoft YaHei UI" font-size="14" fill="#626269">界面示例 · 隔离合成数据</text>'
    else:
        hero+=f'<rect x="552" y="120" width="604" height="426" rx="18" fill="white" stroke="#D5D5DA"/><text x="690" y="340" font-family="Microsoft YaHei UI" font-size="22" fill="#626269">放置真实产品截图</text>'
    write('banapig-release-cover.svg',svg(hero,1200,630,'#F7F8FA'))
    download=f'<g transform="translate(50 45) scale(.95)">{wordmark()}</g><text x="54" y="185" font-family="Microsoft YaHei UI" font-size="20" fill="#626269">双链路网络助手 · Windows x64</text><text x="52" y="254" font-family="Microsoft YaHei UI" font-size="30" fill="{INK}">代理与隧道，一处管理</text><rect x="52" y="310" width="224" height="60" rx="12" fill="{PRIMARY}"/><text x="75" y="349" font-family="Microsoft YaHei UI" font-size="22" fill="white">获取 Banapig</text><g transform="translate(485 105) scale(2)">{mascot()}</g>'
    write('banapig-download-card.svg',svg(download,800,440,'#F7F8FA'))
    business=f'<g transform="translate(52 55) scale(1.05)">{mascot()}</g><g transform="translate(210 72) scale(1.1)">{wordmark()}</g><text x="216" y="220" font-family="Microsoft YaHei UI" font-size="24" fill="#626269">代理与隧道，一个窗口管好。</text><path d="M56 306 H842" stroke="#D5D5DA"/><text x="60" y="380" font-family="Microsoft YaHei UI" font-size="24" fill="{INK}">姓名 / 职位</text><text x="60" y="428" font-family="Microsoft YaHei UI" font-size="19" fill="#626269">团队 / 联系方式</text>'
    write('banapig-business-card.svg',svg(business,900,500,'#FFFFFF'))
    board=f'<text x="56" y="63" font-family="Segoe UI" font-size="24" fill="{INK}">banapig / VI 01</text>'
    board+=f'<g transform="translate(40 100) scale(2.2)">{mascot()}</g><g transform="translate(355 174) scale(1.12)">{wordmark()}</g>'
    board+=f'<text x="365" y="293" font-family="Microsoft YaHei UI" font-size="19" fill="#746772">香蕉黄身体 · 浅粉猪脑袋 · 原创 banapig 字标</text>'
    for i,c in enumerate([INK,PRIMARY,BANANA,PINK,CREAM]):
        board+=f'<rect x="{56+i*148}" y="380" width="130" height="82" rx="16" fill="{c}"/><text x="{56+i*148}" y="490" font-family="Segoe UI" font-size="17" fill="{INK}">{c}</text>'
    board+=f'<rect x="40" y="535" width="380" height="230" rx="24" fill="white"/><g transform="translate(62 570) scale(1.1)">{mascot()}</g><g transform="translate(215 619) scale(.56)">{wordmark()}</g>'
    board+=f'<rect x="440" y="535" width="380" height="230" rx="24" fill="{INK}"/><g transform="translate(458 570) scale(1.1)">{mascot()}</g><g transform="translate(615 619) scale(.56)">{wordmark("#FFFFFF")}</g>'
    board+='<text x="56" y="821" font-family="Segoe UI" font-size="22" fill="#29252C">Small sizes / clear silhouette</text>'
    for i,size in enumerate([16,24,32,48,64,96]):
        board+=f'<g transform="translate({66+i*124} {950-size}) scale({size/128})">{tile}{mascot(small=size<=24)}</g><text x="{66+i*124}" y="985" font-family="Segoe UI" font-size="16" fill="#746772">{size}px</text>'
    board+='<text x="56" y="1050" font-family="Segoe UI" font-size="17" fill="#746772">Friendly identity. Neutral UI. Clear network states.</text>'
    write('banapig-brand-board.svg',svg(board,860,1100,'#F7F8FA'))
    for f in sorted(OUT.glob('*.svg')):
        if f.name=='banapig-app-icon-small.svg':continue
        if f.with_suffix('.png').exists() and f.name not in CHANGED:continue
        import xml.etree.ElementTree as ET
        root=ET.fromstring(f.read_text(encoding="utf-8")); w=int(root.attrib['width']);h=int(root.attrib['height'])
        scale=2 if w<600 else 1
        subprocess.run([str(args.renderer.resolve()),str(f),str(f.with_suffix('.png')),str(w*scale),str(h*scale)],check=True)
    frames=[]
    for size in [16,20,24,32,48,64,128,256,512,1024]:
        source=OUT/('banapig-app-icon-small.svg' if size<=24 else 'banapig-app-icon.svg');target=OUT/f'banapig-icon-{size}.png'
        if not target.exists() or source.name in CHANGED:
            subprocess.run([str(args.renderer.resolve()),str(source),str(target),str(size),str(size)],check=True)
        if size<=256:frames.append((size,target.read_bytes()))
    header=struct.pack('<HHH',0,1,len(frames));offset=6+16*len(frames);entries=b'';data=b''
    for size,png in frames:
        entries+=struct.pack('<BBBBHHII',size%256,size%256,0,0,1,32,len(png),offset);data+=png;offset+=len(png)
    ico=OUT/'banapig-app-icon.ico'
    if not ico.exists() or ico.read_bytes()!=header+entries+data:ico.write_bytes(header+entries+data)
    assets={p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(OUT.iterdir()) if p.is_file() and p.name!='manifest.json'}
    (OUT/'manifest.json').write_text(json.dumps({'schema':1,'creator':'Original banapig visual identity','files':assets},ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    print('Generated',len(assets),'brand assets')
if __name__=='__main__':main()
