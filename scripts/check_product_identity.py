"""Reject retired brand names in product code, resources and delivery tooling."""
from pathlib import Path
import re, sys
root=Path(__file__).resolve().parent.parent
errors=[]
for folder in ['src','scripts','tests','resources','.github']:
 for p in (root/folder).rglob('*'):
  if not p.is_file() or '__pycache__' in p.parts: continue
  if re.search('m'+'lash',p.name,re.I):errors.append(str(p.relative_to(root)))
  try: content=p.read_text(encoding='utf-8')
  except UnicodeError:continue
  if re.search('m'+'lash',content,re.I):errors.append(str(p.relative_to(root)))
for name in ['CMakeLists.txt','CMakePresets.json']:
 if re.search('m'+'lash',(root/name).read_text(encoding='utf-8'),re.I):errors.append(name)
if errors:print('Retired identity: '+', '.join(sorted(set(errors))));sys.exit(1)
print('Product identity: Banapig only')
