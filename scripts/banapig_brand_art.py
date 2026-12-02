"""Approved Banapig F2 vector artwork. Pure geometry; no files or rendering side effects."""
INK='#26282C'; GOLD='#EFC34A'; PAPER='#F6F5F1'; WHITE='#FFFFFF'; MUTED='#74767B'
def wordmark(color=INK):
 def bowl(x):return f'M{x} 44 C{x} 33 {x+6} 26 {x+15} 26 C{x+25} 26 {x+30} 33 {x+30} 44 C{x+30} 55 {x+25} 62 {x+15} 62 C{x+6} 62 {x} 55 {x} 44'
 def a(x):return f'M{x+30} 27 V62 M{x+30} 44 C{x+30} 33 {x+24} 26 {x+15} 26 C{x+5} 26 {x} 33 {x} 44 C{x} 55 {x+5} 62 {x+15} 62 C{x+24} 62 {x+30} 55 {x+30} 44'
 paths=[f'M10 10 V62 {bowl(10)}',a(58),'M106 27 V62 M106 42 C106 21 136 21 136 42 V62',a(154),f'M202 27 V79 {bowl(202)}','M251 28 V62',f'{bowl(273)} M303 27 V65 C303 76 297 81 287 81 C281 81 276 79 272 76']
 return f'<g fill="none" stroke="{color}" stroke-width="6.8" stroke-linecap="butt" stroke-linejoin="round">'+''.join(f'<path d="{p}"/>' for p in paths)+f'</g><rect x="247.6" y="10" width="6.8" height="6.8" rx="2.4" fill="{color}"/>'
BANANA='M8 64 C27 87 74 99 108 59 L111 46 Q112 42 115 43 L121 46 Q124 48 120 51 L118 60 C114 89 95 112 70 114 C43 117 17 101 7 80 Q1 68 5 64 Q6 62 8 64 Z'

def symbol(tone='main',size=128):
 tiny=size<=20
 small=size<=24
 pig,fruit,face=('#F2C4C3',GOLD,INK) if tone=='main' else ('#EDB6C4',GOLD,INK) if tone=='rose' else (INK,PAPER,PAPER) if tone=='mono' else (WHITE,INK,INK)
 colored=tone in ['main','rose']
 # Broad soft ears belong to the same contour as the round cheeks.
 body='M31 32 C23 25 22 12 28 11 C36 10 43 17 46 21 C56 17 71 17 81 21 C87 14 96 9 101 13 C106 18 103 28 98 34 C109 45 113 61 110 76 C109 91 100 102 91 108 L88 117 Q86 123 78 122 Q72 122 70 117 L57 117 Q54 123 46 122 Q39 122 38 116 L35 108 C22 102 15 88 16 73 C14 57 20 41 31 32 Z'
 b=f'<path d="{body}" fill="{pig}"/>'
 if colored and not tiny:
  b+='<path d="M29 17 Q36 19 39 25 Q32 28 29 17 M96 18 Q90 20 88 26 Q96 27 96 18" fill="#DE99A5"/>'
 # Low-set eyes, wide cheeks and a soft filled muzzle instead of a severe outline.
 b+=f'<ellipse cx="46" cy="47" rx="{4 if tiny else 3.3}" ry="{4.4 if tiny else 4.2}" fill="{face}"/><ellipse cx="78" cy="47" rx="{4 if tiny else 3.3}" ry="{4.4 if tiny else 4.2}" fill="{face}"/>'
 snout='#DE99A5' if colored else face
 nostril='#8B4F5B' if colored else pig
 b+=f'<rect x="45" y="53" width="35" height="24" rx="12" fill="{snout}"/>'
 if not tiny:
  b+=f'<ellipse cx="56" cy="65" rx="2.4" ry="3" fill="{nostril}"/><ellipse cx="69" cy="65" rx="2.4" ry="3" fill="{nostril}"/>'
 else:
  b+=f'<path d="M55 62 V67 M69 62 V67" stroke="{nostril}" stroke-width="3.6" stroke-linecap="round"/>'
 if not tiny:
  b+=f'<path d="M56 78 Q63 84 71 77" fill="none" stroke="{face}" stroke-width="2.4" stroke-linecap="round"/>'
 b+=f'<path d="{BANANA}" fill="{fruit}"/>'
 if colored:
  b+='<path d="M112 46 L119 49" stroke="#9E7332" stroke-width="4" stroke-linecap="round"/>'
  if not small:b+='<path d="M10 79 C32 105 72 119 100 87" fill="none" stroke="#D3A331" stroke-width="1.8" stroke-linecap="round"/>'
 b+=f'<path d="M26 73 Q31 85 41 89 M99 69 Q95 82 85 88" fill="none" stroke="{pig}" stroke-width="12" stroke-linecap="round"/>'
 return b

def svg(body,w=128,h=128,bg=None):
 return f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}">'+(f'<rect width="{w}" height="{h}" fill="{bg}"/>' if bg else '')+body+'</svg>'
def group(body,x,y,scale=1):return f'<g transform="translate({x} {y}) scale({scale})">{body}</g>'
def lockup(tone='main'):
 return group(symbol(tone),0,-3,.76)+group(wordmark(WHITE if tone=='white' else INK),117,3)
def app(size=128):
 if size<=32:return group(symbol(size=size),1,-1,.99)
 return f'<rect x="4" y="4" width="120" height="120" rx="30" fill="{PAPER}"/>'+group(symbol(size=size),7,3,.88)
