"""Validate the source-bound reading artifact without executing the firmware."""
import ast
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'Tools'))
from close_reading_notes import NOTES


def main():
    out = ROOT / 'Docs/CloseReading'
    tree = ast.parse((ROOT / 'Tools/close_reading_notes.py').read_text(encoding='utf-8'))
    for node in ast.walk(tree):
        if isinstance(node, ast.Dict):
            keys = [key.value for key in node.keys if isinstance(key, ast.Constant)]
            assert len(keys) == len(set(keys)), f'Duplicate note key near line {node.lineno}'
    page = (out / 'index.html').read_text(encoding='utf-8')
    marker = '<script>const DATA='
    data, _ = json.JSONDecoder().raw_decode(page[page.index(marker) + len(marker):])
    report = json.loads((out / 'coverage.json').read_text(encoding='utf-8'))
    assert report == data['report']
    hashes = json.loads((out / 'note_bindings.json').read_text(encoding='utf-8'))
    sums = dict.fromkeys(report['counts'], 0)
    annotated = []
    for f in data['files']:
        source = ROOT / f['path']
        raw = source.read_bytes()
        assert hashlib.sha256(raw).hexdigest() == f['sha256'], f['path']
        lines = raw.decode('utf-8-sig').splitlines()
        for n, text, note, kind in f['rows']:
            assert text == lines[n - 1], (f['path'], n)
            if kind in ('explained', 'correction'):
                assert NOTES[f['path']][n] == note
        for key, value in f['counts'].items():
            sums[key] += value
        if f['path'] in NOTES:
            assert hashes[f['path']] == f['sha256']
            assert f['counts']['pending_lines'] == 0, f['path']
            companion = out / '逐行旁注' / (f['path'] + '.txt')
            assert companion.exists(), str(companion)
            annotated.append(f['path'])
    assert sums == report['counts']
    assert sums['code_lines'] == sum(sums[k] for k in ('explained_lines', 'structural_lines', 'pending_lines', 'data_lines'))
    assert report['complete'] == (sums['pending_lines'] == 0 and sums['data_lines'] == 0)
    scripts = re.findall(r'<script>(.*?)</script>', page, re.S)
    assert len(scripts) == 1
    check = out / 'validation_script.js'
    check.write_text(scripts[0], encoding='utf-8')
    result = subprocess.run(['node', '--check', str(check)], capture_output=True, text=True)
    assert result.returncode == 0, result.stderr
    # Delete only this known temporary validation file, never a directory tree.
    check.unlink()
    verification = {
        'source_lines_preserved': True,
        'note_keys_unique': True,
        'source_hash_bindings_match': True,
        'html_payload_matches_coverage': True,
        'javascript_syntax_checked': True,
        'rendered_visual_check': False,
        'firmware_tests_run': False,
        'complete': report['complete'],
        'counts': sums,
        'files_with_all_substantive_lines_explained': annotated,
        'html_sha256': hashlib.sha256((out / 'index.html').read_bytes()).hexdigest(),
    }
    (out / 'validation.json').write_text(json.dumps(verification, ensure_ascii=False, indent=2), encoding='utf-8')
    print(json.dumps({'annotated_files': len(annotated), **sums, 'complete': report['complete']}, ensure_ascii=False))


if __name__ == '__main__':
    main()
