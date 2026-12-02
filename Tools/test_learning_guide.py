"""ZH: 检查离线教程数据、源码一致性和脚本语法。EN: Validate guide data and script syntax."""
import hashlib
import json
import re
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
page = (ROOT / 'Docs/Learning/index.html').read_text(encoding='utf-8')
payload = page.split('<script>const DATA=', 1)[1]
data, end = json.JSONDecoder().raw_decode(payload)
assert payload[end:].startswith(';let current=')
assert len(data['chapters']) == 12
assert sum(len(f['source']) for f in data['files']) == data['lines']
critical = 0
for item in data['files']:
    path = ROOT / item['path'].split(' [USER blocks only]')[0]
    assert hashlib.sha256(path.read_bytes()).hexdigest() == item['sha256'], path
    assert len(item['source']) == len(item['notes'])
    assert all(item['notes'])
    if '[USER blocks only]' not in item['path']:
        assert path.read_text(encoding='utf-8-sig').splitlines() == item['source']
    for function in item['functions']:
        assert 1 <= function['line'] <= function['end'] <= len(item['source'])
    critical += sum('关键设计：' in note for note in item['notes'])
for name, entries in data['index'].items():
    for file_id, line in entries:
        assert name in data['files'][file_id]['source'][line - 1]
assert critical > 20
assert not re.search(r'<(?:script|link)[^>]+(?:src|href)=["\']https?://', page)
script = ROOT / 'Tests/out/learning_script.js'
script.write_text(page.split('<script>', 1)[1].split('</script>', 1)[0], encoding='utf-8')
subprocess.run(['node', '--check', str(script)], check=True)
result = {'files': len(data['files']), 'lines': data['lines'], 'critical_notes': critical,
          'source_hashes': 'passed', 'indices': 'passed', 'javascript_syntax': 'passed',
          'browser_visual_check': 'not performed: local URL rejected by tool policy'}
(ROOT / 'Docs/Learning/validation.json').write_text(json.dumps(result, indent=2), encoding='utf-8')
print(json.dumps(result))
