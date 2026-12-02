"""Apply reviewed notes beside source lines without changing code tokens or line numbers."""
from pathlib import Path
import hashlib
import json
import sys
import zipfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'Tools/Learning'))
from common import TOKEN, tokens
from close_reading_notes import NOTES


def main():
    out = ROOT / 'Docs/CloseReading'
    bindings_path = out / 'note_bindings.json'
    bindings = json.loads(bindings_path.read_text(encoding='utf-8'))
    manifest_path = out / 'inline_manifest.json'
    previous = json.loads(manifest_path.read_text(encoding='utf-8')) if manifest_path.exists() else {'files': {}}
    plans = []
    for name, notes in NOTES.items():
        path = ROOT / name
        raw = path.read_bytes()
        digest = hashlib.sha256(raw).hexdigest()
        if name in previous['files'] and previous['files'][name]['after_sha256'] == digest:
            existing = raw.decode('utf-8-sig').splitlines()
            assert all(note in existing[n - 1] for n, note in notes.items()), f'Notes changed; review {name}'
            continue
        assert digest == bindings[name], f'Review source edits before applying notes: {name}'
        assert name not in previous['files'], f'Annotated file changed; manual review required: {name}'
        bom = raw.startswith(b'\xef\xbb\xbf')
        text = raw.decode('utf-8-sig')
        lines = text.splitlines(keepends=True)
        # Refuse continuation lines and multi-line comments crossing the insertion position.
        offset = 0
        comments = [m for m in TOKEN.finditer(text) if m[0].startswith('/*')]
        for n, line in enumerate(lines, 1):
            content = line.rstrip('\r\n')
            end = offset + len(content)
            if n in notes:
                assert not content.rstrip().endswith('\\'), (name, n, 'continuation')
                in_comment = any(m.start() < end < m.end() for m in comments)
                note = notes[n]
                assert '\n' not in note and '*/' not in note and '\\' not in note
                suffix = line[len(content):]
                annotation = ' 【' + note + '】' if in_comment else ' /* ' + note + ' */'
                lines[n - 1] = content + annotation + suffix
            offset += len(line)
        changed = ''.join(lines)
        assert tokens(text) == tokens(changed), f'Code tokens changed: {name}'
        assert len(text.splitlines()) == len(changed.splitlines())
        for before, after in zip(text.splitlines(), changed.splitlines()):
            assert after == before or after.startswith(before + ' /* ') or after.startswith(before + ' 【')
        encoded = (b'\xef\xbb\xbf' if bom else b'') + changed.encode('utf-8')
        plans.append((name, raw, encoded, len(notes)))
    if not plans:
        print('Reviewed inline notes already applied; no changes.')
        return
    backup = out / '源码行旁注_修改前备份.zip'
    batch = 1
    while backup.exists():
        batch += 1
        backup = out / f'源码行旁注_修改前备份_{batch:03d}.zip'
    with zipfile.ZipFile(backup, 'w', zipfile.ZIP_DEFLATED) as z:
        for name, raw, _, _ in plans:
            z.writestr(name, raw)
    for name, before, after, count in plans:
        assert (ROOT / name).read_bytes() == before, f'Concurrent source edit: {name}'
        (ROOT / name).write_bytes(after)
        new_hash = hashlib.sha256(after).hexdigest()
        bindings[name] = new_hash
        previous['files'][name] = {
            'before_sha256': hashlib.sha256(before).hexdigest(),
            'after_sha256': new_hash, 'inline_notes': count,
            'code_tokens_unchanged': True, 'line_numbers_unchanged': True,
        }
    previous['complete_project_annotation'] = False
    previous['binding_update_reason'] = 'Explicit annotation-only transformation verified against original code tokens and exact line preservation.'
    manifest_path.write_text(json.dumps(previous, ensure_ascii=False, indent=2), encoding='utf-8')
    bindings_path.write_text(json.dumps(bindings, indent=2), encoding='utf-8')
    print(json.dumps({'changed_files': len(plans), 'inline_notes': sum(p[3] for p in plans)}, ensure_ascii=False))


if __name__ == '__main__':
    main()
