"""Verify production brand input closure without Qt or platform tools."""
from pathlib import Path
import hashlib,json,struct
ROOT=Path(__file__).resolve().parent.parent
SIZES=(16,20,24,32,48,64,128,256)
NAMES={f'banapig-icon-{size}.png' for size in SIZES}|{'banapig-symbol.png','banapig-wordmark-dark.png','banapig-wordmark-white.png','banapig-app-icon.ico','banapig-wordmark-dark.svg','banapig-wordmark-white.svg'}
def master_hashes(path):
 # Source line endings vary by checkout; retain legacy CRLF provenance without accepting code edits.
 canonical=path.read_bytes().replace(b'\r\n',b'\n')
 return tuple(hashlib.sha256(data).hexdigest() for data in (canonical,canonical.replace(b'\n',b'\r\n')))

def verify(root=ROOT):
 directory=root/'resources/brand';record=json.loads((directory/'manifest.json').read_text(encoding='utf-8'))
 sha=lambda path:hashlib.sha256(path.read_bytes()).hexdigest()
 if record.get('schema')!=1 or record.get('master')!='scripts/banapig_brand_art.py':raise ValueError('Invalid brand source contract')
 if record['master_sha256'] not in master_hashes(root/record['master']):raise ValueError('Brand master changed; regenerate exports')
 if set(record['files'])!=NAMES:raise ValueError('Runtime brand asset set differs')
 for name,digest in record['files'].items():
  file=directory/name
  if sha(file)!=digest:raise ValueError('Modified runtime asset: '+name)
  if file.read_bytes()!=(root/'docs/design/banapig-assets'/name).read_bytes():raise ValueError('Runtime and VI export differ: '+name)
 import xml.etree.ElementTree as ET
 import banapig_brand_art as art
 for tone,color in [('dark',art.INK),('white',art.WHITE)]:
  raw=(directory/('banapig-wordmark-'+tone+'.svg')).read_text(encoding='utf-8')
  if raw!=art.svg(art.wordmark(color),318,92):raise ValueError('SVG differs from approved wordmark master')
  if any(node.tag.rsplit('}',1)[-1] not in {'svg','g','path','rect'} for node in ET.fromstring(raw).iter()):raise ValueError('Wordmark must contain geometry only')
 for size in SIZES:
  data=(directory/f'banapig-icon-{size}.png').read_bytes()
  if data[:8]!=b'\x89PNG\r\n\x1a\n' or struct.unpack('>II',data[16:24])!=(size,size):raise ValueError('Invalid optical PNG size')
 if struct.unpack('<HHH',(directory/'banapig-app-icon.ico').read_bytes()[:6])!=(0,1,8):raise ValueError('Invalid ICO frame set')
 if 'docs/' in (root/'resources/brand.qrc').read_text(encoding='utf-8'):raise ValueError('Runtime QRC must not depend on documentation')
 return len(NAMES)
if __name__=='__main__':
 try:print('Runtime brand closure:',verify(),'assets verified')
 except (ValueError,OSError,KeyError) as error:raise SystemExit(str(error))
