# @learning ZH: test_companion 工程工具，在电脑运行。
# EN: Project tool: test_companion, executed on the host.
from pathlib import Path
import importlib.util, tempfile, zlib
ROOT=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('companion',ROOT/'Tools/device_companion.py');m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
# ZH: 类 Fake；所属工具 test_companion。
# EN: Fake
class Fake(m.Device):
    # ZH: 函数 __init__；所属工具 test_companion。
    # EN: init
    def __init__(self):self.commands=[];self.data=b'hello'*40;self.bad=False
    # ZH: 函数 require；所属工具 test_companion。
    # EN: require
    def require(self,s):
        self.commands.append(s)
        if s.startswith('file begin '):return 'OK 0'
        if s.startswith('file chunk '):
            _,_,off,chunk=s.split();return f'OK {int(off)+len(bytes.fromhex(chunk))}'
        if s=='file end':return 'OK saved'
        if s.startswith('file read '):
            off=int(s.rsplit(' ',1)[1]);size=len(self.data)+(1 if self.bad and off else 0)
            return f'DATA {size} {off} {self.data[off:off+80].hex()}'.strip()
        raise AssertionError(s)
out=ROOT/'Tests/out';out.mkdir(exist_ok=True)
with tempfile.TemporaryDirectory(dir=out) as td:
    folder=Path(td);p=folder/'test.txt';p.write_bytes(b'hello'*40);d=Fake();d.upload(p)
    assert d.commands[0].endswith(f'{zlib.crc32(p.read_bytes()):08x}')
    assert len([c for c in d.commands if c.startswith('file chunk')])==3
    dest=folder/'result.txt';d.download('test.txt',dest);assert dest.read_bytes()==p.read_bytes()
    try:d.download('test.txt',dest);raise AssertionError('overwrote destination')
    except FileExistsError:pass
    d.bad=True
    try:d.download('test.txt',folder/'changed');raise AssertionError('accepted changed file')
    except RuntimeError:pass
    d.bad=False;d.data=b'';d.download('empty.txt',folder/'empty');assert (folder/'empty').read_bytes()==b''
print('PASS companion tool: chunk offsets/CRC, exact download, empty file, changed source and overwrite rejection')
(out/'companion_result.txt').write_text('PASS companion tool: chunk offsets/CRC, exact download, empty file, changed source and overwrite rejection\n',encoding='utf8')
