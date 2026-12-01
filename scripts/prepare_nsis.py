"""Extract the pinned official NSIS portable toolchain under build/_deps only."""
from pathlib import Path
import hashlib,json,zipfile
from prepare_open_qt import ROOT,download

def main():
 lock=json.loads((ROOT/'dependencies.lock.json').read_text(encoding='utf-8'))['nsis']
 cache=ROOT/'build/_deps/nsis';cache.mkdir(parents=True,exist_ok=True)
 archive=cache/('nsis-'+lock['version']+'.zip')
 download(lock['archive_url'],archive,lock['archive_sha256'])
 assert hashlib.sha256(archive.read_bytes()).hexdigest()==lock['archive_sha256']
 with zipfile.ZipFile(archive) as z:
  for i in z.infolist():
   dest=(cache/i.filename).resolve()
   if not dest.is_relative_to(cache.resolve()) or (i.external_attr>>16)&0o170000==0o120000:raise ValueError('Unsafe NSIS archive member')
  z.extractall(cache)
 compiler=cache/('nsis-'+lock['version'])/'makensis.exe'
 if not compiler.is_file():raise ValueError('NSIS compiler missing')
 print(compiler)
 return compiler
if __name__=='__main__':main()
