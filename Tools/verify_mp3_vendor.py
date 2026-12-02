"""Verify the pinned decoder differs only by the documented local adaptations."""
from pathlib import Path
import hashlib, json, difflib

ROOT = Path(__file__).resolve().parents[1]
upstream = (ROOT / 'Diagnostics/MainlineMusicUI_20261029/Upstream/minimp3.h').read_text(encoding='utf-8')
actual = (ROOT / 'ThirdParty/minimp3/minimp3.h').read_text(encoding='utf-8')
replacement = '#ifdef MINIMP3_SCRATCH_PTR\n    /* Local adaptation: owner-provided, aligned workspace; never shared during decode. */\n    mp3dec_scratch_t *scratch = (mp3dec_scratch_t *)MINIMP3_SCRATCH_PTR;\n#elif defined(MINIMP3_STATIC_SCRATCH)\n    static mp3dec_scratch_t scratch_storage;\n    mp3dec_scratch_t *scratch = &scratch_storage;\n#else\n    mp3dec_scratch_t scratch_storage;\n    mp3dec_scratch_t *scratch = &scratch_storage;\n#endif\n    /* Initialize every decode, including malformed/truncated reservoir paths (#141). */\n    memset(scratch, 0, sizeof(*scratch));'
assert upstream.count('    mp3dec_scratch_t scratch;') == 1
expected = upstream.replace('    mp3dec_scratch_t scratch;', replacement)
start = expected.index('int mp3dec_decode_frame(mp3dec_t *dec', expected.index('int mp3dec_decode_frame(mp3dec_t *dec')+1)
end = expected.index('\n#ifdef MINIMP3_FLOAT_OUTPUT', start)
body = expected[start:end].replace('&scratch,', 'scratch,').replace('&scratch);', 'scratch);').replace('scratch.', 'scratch->')
expected = expected[:start] + body + expected[end:]
expected = expected.replace('32766.5)', '32766.5f)', 1).replace('-32767.5)', '-32767.5f)', 1)
assert expected == actual, ''.join(difflib.unified_diff(expected.splitlines(True), actual.splitlines(True)))
result = {
    'repository': 'https://github.com/lieff/minimp3',
    'commit': 'ea99364f61c14656440e8d77e9c233ccf3124633',
    'upstream_lf_sha256': hashlib.sha256(upstream.encode()).hexdigest(),
    'local_lf_sha256': hashlib.sha256(actual.encode()).hexdigest(),
    'verified_local_changes': ['owner-provided scratch or static/stack fallback', 'clear scratch each decode', 'float saturation constants'],
}
(ROOT / 'ThirdParty/minimp3/provenance.json').write_text(json.dumps(result, indent=2), encoding='utf-8')
print(json.dumps(result, indent=2))
