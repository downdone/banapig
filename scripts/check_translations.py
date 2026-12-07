"""Validate Qt catalogs and prevent new unmigrated display-text debt."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import sys
import tempfile
import xml.etree.ElementTree as ET

ROOT=Path(__file__).resolve().parents[1]
BASELINE=ROOT/'scripts/translation-debt.json'
RAW_STRING=r'(?:u8|u|U|L)?R"(?P<delimiter>[^\s()\\]{0,16})\([\s\S]*?\)(?P=delimiter)"'
TOKENS=re.compile(r'//[^\n]*|/\*.*?\*/|'+RAW_STRING+r'|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\\r\n])+\'',re.S)
RAW_PREFIX=re.compile(r'(?:u8|u|U|L)?R"')
HAN=re.compile(r'[\u3400-\u9fff]')
PLACEHOLDERS=re.compile(r'%(?:L?\d+|L?n)')
CPP_STRING=r'"(?:\\.|[^"\\])*"'
MARKED_TEXT=re.compile(r'\b(?:localized|QCoreApplication::translate|QT_TRANSLATE_NOOP)\s*\(\s*('+CPP_STRING+r')\s*,\s*('+CPP_STRING+r')')

def strings(source):
    # Character quotes must not swallow later errors; raw CSS is one candidate, not fragments.
    return [m.group() for m in TOKENS.finditer(source) if (m.group().startswith('"') or RAW_PREFIX.match(m.group())) and HAN.search(m.group())]

def migration_category(path):
    for prefix,category in (
        ('src/ui/MainWindow','ui_composition'),('src/ui/','ui_components'),
        ('src/app/AppController','controller_receipts'),('src/app/','application_services'),
        ('src/profile/','profile_storage'),('src/platform/','platform_permissions'),
        ('src/core/','core_sessions')):
        if path.startswith(prefix):return category
    return 'entry_and_other'

def inventory_report(root=ROOT):
    groups={};unique=set();total=0;files=0
    for path in sorted((root/'src').rglob('*')):
        if path.suffix not in {'.cpp','.h'}:continue
        values=set(strings(path.read_text(encoding='utf-8-sig')))
        if not values:continue
        name=path.relative_to(root).as_posix();count=len(values)
        group=groups.setdefault(migration_category(name),{'candidates':0,'files':[]})
        group['candidates']+=count;group['files'].append({'path':name,'candidates':count})
        unique.update(values);total+=count;files+=1
    for group in groups.values():group['files'].sort(key=lambda item:(-item['candidates'],item['path']))
    return {'schema':1,'scope':'lexical candidates, not confirmed UI tasks or completion evidence',
            'file_local_candidates':total,'files':files,'unique_literals':len(unique),
            'cross_file_duplicates':total-len(unique),'categories':groups}

def inventory(root=ROOT):
    result={}
    for path in sorted((root/'src').rglob('*')):
        if path.suffix not in {'.cpp','.h'}: continue
        values=strings(path.read_text(encoding='utf-8-sig'))
        if values:result[path.relative_to(root).as_posix()]=sorted({hashlib.sha256(v.encode()).hexdigest()[:16] for v in values})
    return result

def catalog_errors(root):
    errors=[];seen=set()
    for context in root.findall('context'):
        for message in context.findall('message'):
            source=message.findtext('source','');key=(context.findtext('name'),source,message.findtext('comment'))
            if key in seen:errors.append('Duplicate Qt translation key')
            seen.add(key)
            translation=message.find('translation')
            if HAN.search(source):errors.append('Translation source must use English')
            if translation is None or translation.get('type') in {'unfinished','vanished','obsolete'}:errors.append('Incomplete translation');continue
            values=translation.findall('numerusform') or [translation]
            for value in values:
                if not value.text:errors.append('Empty translation')
                elif sorted(PLACEHOLDERS.findall(source))!=sorted(PLACEHOLDERS.findall(value.text)):errors.append('Translation placeholders differ')
    return errors

def marked_keys(source):
    # Ignore commented-out calls; Qt owns extraction of QObject tr() contexts.
    source=TOKENS.sub(lambda match:match.group() if match.group().startswith('"') else ' ',source)
    return {(json.loads(match[1]),json.loads(match[2])) for match in MARKED_TEXT.finditer(source)}

def source_catalog_errors(catalogs,source_root=ROOT):
    keys={(context.findtext('name'),message.findtext('source')) for root in catalogs for context in root.findall('context') for message in context.findall('message')}
    errors=[]
    for path in sorted((source_root/'src').rglob('*')):
        if path.suffix not in {'.cpp','.h'}:continue
        missing=marked_keys(path.read_text(encoding='utf-8-sig'))-keys
        if missing:errors.append(f'Marked source missing from Qt catalog: {path.relative_to(source_root).as_posix()} ({len(missing)} keys)')
    return errors

def vendor_errors(root=ROOT):
    directory=root/'resources/i18n/qt6'
    manifest=json.loads((directory/'manifest.json').read_text(encoding='utf-8'))
    source=directory/'qtbase_zh_CN.ts'
    errors=[]
    expected='e63a70eedd900438ec1c63877c525bcda5c8292803bf0e228995de09fb9ddeb7'
    if manifest.get('version')!='6.10.2' or manifest.get('license')!='BSD-3-Clause':errors.append('Qt catalog provenance mismatch')
    if manifest.get('source_sha256')!=expected or hashlib.sha256(source.read_bytes()).hexdigest()!=expected:errors.append('Qt catalog integrity mismatch')
    license=root/'licenses/qttranslations-BSD.txt'
    if hashlib.sha256(license.read_bytes()).hexdigest()!=manifest.get('license_sha256'):errors.append('Qt catalog license integrity mismatch')
    if ET.parse(source).getroot().get('language')!='zh_CN':errors.append('Qt catalog language mismatch')
    return errors

def main():
    parser=argparse.ArgumentParser();parser.add_argument('--inventory',action='store_true');parser.add_argument('--report',action='store_true');parser.add_argument('--self-test',action='store_true');args=parser.parse_args()
    if args.self_test:
        assert strings('// "中文注释"\na="界面"; /* "忽略" */ b="English";')==['"界面"']
        quoted="char quote='\"'; auto error=\"协议错误\"; auto css=R\"css(a[role=\"x\"] { /* 中文注释 */ })css\";"
        assert strings(quoted)==['"协议错误"','R"css(a[role="x"] { /* 中文注释 */ })css"']
        assert not marked_keys('auto text=R"x(localized("Fake","Not a call"))x";')
        root=ET.fromstring('<TS><context><name>X</name><message><source>Count %1</source><translation>数量 %2</translation></message></context></TS>')
        assert 'Translation placeholders differ' in catalog_errors(root)
        assert marked_keys('localized("X","Count %1"); // localized("Ignored","Comment")\nQCoreApplication::translate("Y","Line\\nnext");')=={('X','Count %1'),('Y','Line\nnext')}
        with tempfile.TemporaryDirectory() as temporary:
            fixture=Path(temporary);(fixture/'src').mkdir();unit=fixture/'src/Unit.cpp'
            unit.write_text('localized("X","Count %1");',encoding='utf-8');assert not source_catalog_errors([root],fixture)
            unit.write_text('localized("WrongContext","Count %1");',encoding='utf-8');assert len(source_catalog_errors([root],fixture))==1
            unit.write_text(quoted,encoding='utf-8');report=inventory_report(fixture)
            assert report['file_local_candidates']==2 and report['unique_literals']==2 and report['files']==1
            assert migration_category('src/ui/MainWindowHome.cpp')=='ui_composition'
            assert migration_category('src/app/AppControllerRuntime.cpp')=='controller_receipts'
        with tempfile.TemporaryDirectory() as temporary:
            fixture=Path(temporary);(fixture/'resources/i18n/qt6').mkdir(parents=True);(fixture/'licenses').mkdir()
            vendor=fixture/'resources/i18n/qt6';data=(ROOT/'resources/i18n/qt6/qtbase_zh_CN.ts').read_bytes()
            (vendor/'qtbase_zh_CN.ts').write_bytes(data);(vendor/'manifest.json').write_bytes((ROOT/'resources/i18n/qt6/manifest.json').read_bytes())
            (fixture/'licenses/qttranslations-BSD.txt').write_bytes((ROOT/'licenses/qttranslations-BSD.txt').read_bytes())
            assert not vendor_errors(fixture)
            (vendor/'qtbase_zh_CN.ts').write_bytes(data+b' ');assert 'Qt catalog integrity mismatch' in vendor_errors(fixture)
            (fixture/'licenses/qttranslations-BSD.txt').write_text('changed');assert 'Qt catalog license integrity mismatch' in vendor_errors(fixture)
        print('Translation checker self-test: OK');return 0
    if args.report:print(json.dumps(inventory_report(),ensure_ascii=False,indent=2));return 0
    current=inventory()
    if args.inventory:print(json.dumps(current,indent=2));return 0
    baseline=json.loads(BASELINE.read_text())['remaining_literals'];errors=[]
    for path,values in current.items():
        if set(values)-set(baseline.get(path,[])):errors.append('New unmigrated text: '+path)
    catalogs=[ET.parse(path).getroot() for path in sorted((ROOT/"resources/i18n").glob("*.ts"))]
    for root in catalogs:errors.extend(catalog_errors(root))
    errors.extend(source_catalog_errors(catalogs))
    errors.extend(vendor_errors())
    for error in errors:print(error,file=sys.stderr)
    print(f'Translation catalog: {sum(len(root.findall(".//message")) for root in catalogs)} messages; remaining source debt: {sum(map(len,current.values()))} file-local literals; {len(errors)} findings')
    return bool(errors)

if __name__=='__main__':sys.exit(main())
