"""Validate repository Markdown file links and navigation coverage, without network access."""
from pathlib import Path
import re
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


def check(root,names):
    root=root.resolve()
    markdown={root/name for name in names if name.endswith('.md') and (root/name).is_file()}
    graph={};errors=[]
    for source in sorted(markdown):
        neighbors=[]
        for target in targets(source.read_text(encoding='utf-8-sig')):
            dest=resolve(source,target,root)
            if dest is None:continue
            if not dest.is_relative_to(root) or not dest.exists():
                errors.append((source.relative_to(root).as_posix(),'broken file link: '+target))
            elif dest in markdown:neighbors.append(dest)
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
    for name,error in errors:print(f'{name}: {error}',file=sys.stderr)
    print(f'Document links/navigation: {count} Markdown files, {len(errors)} findings')
    return int(bool(errors))


if __name__=='__main__':raise SystemExit(main())
