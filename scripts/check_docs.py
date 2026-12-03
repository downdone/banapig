"""Validate repository Markdown file links and navigation coverage, without network access."""
from pathlib import Path
import re
import json
import subprocess
import sys
from urllib.parse import unquote

ROOT=Path(__file__).resolve().parents[1]


def targets(text):
    text=re.sub(r'(?ms)^\s*(```|~~~).*?^\s*\1\s*$', '', text)
    text=re.sub(r'`[^`\n]+`','',text)
    inline=re.findall(r'\]\(\s*(<[^>]+>|[^\s()]+)(?:\s+"[^"]*")?\s*\)',text)
    references=re.findall(r'(?m)^\[[^\n\]]+\]:\s*(\S+)',text)
    return [t.strip('<>') for t in inline+references]


def resolve(source,target,root=ROOT):
    if not target or target.startswith('#') or re.match(r'[A-Za-z][\w+.-]*:',target):
        return None
    path=unquote(target.split('#',1)[0].split('?',1)[0])
    if not path:return None
    return (root/path.lstrip('/') if path.startswith('/') else source.parent/path).resolve()


def heading_anchors(text):
    # Match generated Markdown anchors; duplicate headings receive GitHub's numeric suffix.
    text=re.sub(r'(?ms)^\s*(```|~~~).*?^\s*\1\s*$', '', text)
    anchors=set(re.findall(r"<a\s+(?:name|id)=[\"']([^\"']+)",text));counts={}
    for line in text.splitlines():
        if not re.match(r'^#{1,6} ',line):continue
        title=re.sub(r'!?(\[[^\]]+\])\([^)]*\)',lambda m:m[1][1:-1],line.lstrip('# ').strip()).lower()
        title=re.sub(r'[^\w\-\s\u3400-\u9fff]','',title);title=re.sub(r'\s','-',title)
        count=counts.get(title,0);counts[title]=count+1
        anchors.add(title+('-'+str(count) if count else ''))
    return anchors


def check(root,names):
    root=root.resolve()
    markdown={root/name for name in names if name.endswith('.md') and (root/name).is_file()}
    graph={};errors=[]
    for source in sorted(markdown):
        neighbors=[]
        for target in targets(source.read_text(encoding='utf-8-sig')):
            dest=source if target.startswith('#') else resolve(source,target,root)
            if dest is None:continue
            if not dest.is_relative_to(root) or not dest.exists():
                errors.append((source.relative_to(root).as_posix(),'broken file link: '+target))
            else:
                if dest in markdown:neighbors.append(dest)
                if dest.suffix=='.md' and '#' in target:
                    anchor=unquote(target.split('#',1)[1])
                    if anchor and anchor not in heading_anchors(dest.read_text(encoding='utf-8-sig')):
                        errors.append((source.relative_to(root).as_posix(),'broken heading link: '+target))
        graph[source]=neighbors
    reached=set();pending=[root/'README.md',root/'docs/README.md']
    while pending:
        path=pending.pop()
        if path in reached:continue
        reached.add(path);pending.extend(graph.get(path,[]))
    for source in sorted(markdown):
        if source.is_relative_to(root/'docs') and source not in reached:
            errors.append((source.relative_to(root).as_posix(),'not reachable from documentation navigation'))
    return len(markdown),errors


def catalog_errors(root):
    """登记只约束归属/生命周期；不假装自动理解自然语言规则冲突。"""
    root=Path(root).resolve();path=root/'docs/documentation.json'
    if not path.exists():return []  # Isolated link-check fixtures need no project catalog.
    errors=[]
    def fail(message):errors.append(('docs/documentation.json',message))
    try:
        catalog=json.loads(path.read_text(encoding='utf-8'))
        if catalog.get('schema')!=1:raise ValueError('invalid catalog schema')
        entries=catalog['documents'];owners=catalog['owners'];retired=catalog['retired']
        if not all(isinstance(items,list) for items in (entries,owners,retired)):raise ValueError('invalid catalog lists')
        kinds={};allowed={'index','baseline','decision','contract','proposal','reference','evidence','history','template','status'}
        for entry in entries:
            name=entry['path'];kind=entry['kind']
            if name in kinds:fail('duplicate document: '+name)
            if kind not in allowed:fail('invalid document kind: '+str(kind))
            kinds[name]=kind
            if not name.startswith('docs/') or not (root/name).resolve().is_relative_to(root/'docs'):fail('invalid document path: '+name)
        actual={p.relative_to(root).as_posix() for p in (root/'docs').rglob('*.md')}
        for name in sorted(actual-set(kinds)):fail('unregistered document: '+name)
        for name in sorted(set(kinds)-actual):fail('catalog document missing: '+name)
        topics=set()
        for entry in owners:
            topic=entry['topic'];name=entry['path']
            if topic in topics:fail('duplicate topic owner: '+topic)
            topics.add(topic)
            if kinds.get(name) not in {'baseline','decision','contract','proposal','evidence','status'}:fail('topic owner is not authoritative: '+name)
        retired_names=set()
        for entry in retired:
            name=entry['path'];replacement=entry['replacement']
            if name in retired_names:fail('duplicate retired path: '+name)
            retired_names.add(name)
            if (root/name).exists() or name in kinds:fail('retired document restored: '+name)
            if replacement not in kinds:fail('retired replacement missing: '+replacement)
        # A CONTRACT is a living boundary: its spec cannot silently become history.
        for source in (root/'src').rglob('*'):
            if source.suffix not in {'.h','.cpp'}:continue
            for spec in re.findall(r'//\s*spec:\s*(docs/[^\s#]+\.md)',source.read_text(encoding='utf-8-sig')):
                if kinds.get(spec) not in {'contract','baseline','decision'}:errors.append((source.relative_to(root).as_posix(),'CONTRACT spec is not current: '+spec))
    except (ValueError,KeyError,TypeError,AttributeError) as error:
        fail('invalid catalog: '+str(error))
    return errors


def self_test() -> int:
    """自检：故意造一个坏链接与一个不可达文档，确认校验器会报。"""
    import tempfile
    root = Path(tempfile.mkdtemp(prefix="banapig-docs-"))
    (root/"docs").mkdir()
    (root/"docs"/"README.md").write_text("[ok](ok.md)\n[bad](missing.md)\n", encoding="utf-8")
    (root/"docs"/"ok.md").write_text("fine\n", encoding="utf-8")
    (root/"docs"/"orphan.md").write_text("no inbound link\n", encoding="utf-8")
    files = ["docs/README.md", "docs/ok.md", "docs/orphan.md"]
    _, errors = check(root, files)
    kinds = {message for _, message in errors}
    if not any("broken file link" in m for m in kinds):
        print("self-test: 未发现坏链接", file=sys.stderr)
        return 1
    if not any("not reachable" in m for m in kinds):
        print("self-test: 未发现不可达文档", file=sys.stderr)
        return 1
    print("Document links self-test: OK")
    return 0


def main():
    if "--self-test" in sys.argv[1:]:
        return self_test()
    unknown = [a for a in sys.argv[1:] if not a.startswith("-")]
    if unknown:
        print(f"未知参数：{' '.join(unknown)}", file=sys.stderr)
        return 2
    names=subprocess.check_output(
        ['git', 'ls-files', '--cached', '--others', '--exclude-standard', '-z'], cwd=ROOT
    ).decode().split('\0')
    count,errors=check(ROOT,names)
    errors.extend(catalog_errors(ROOT))
    for name,error in errors:print(f'{name}: {error}',file=sys.stderr)
    print(f'Document links/navigation: {count} Markdown files, {len(errors)} findings')
    return int(bool(errors))


if __name__=='__main__':raise SystemExit(main())
