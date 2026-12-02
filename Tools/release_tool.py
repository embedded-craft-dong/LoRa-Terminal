# @learning ZH: release_tool 工程工具，在电脑运行。
# EN: Project tool: release_tool, executed on the host.
"""Signed A/B packages and ST-LINK HEX. No option-byte access, no device flashing.
Private key: .private/ota_seed.bin (never included by make_delivery.py).
The bundled Monocypher is compiled locally; no Python crypto dependency required.
"""
from pathlib import Path
import ctypes as c, hashlib, struct, subprocess, shutil, secrets, argparse, json, re
ROOT=Path(__file__).resolve().parents[1]
A=0x08020000; B=0x08120000; MAX=0xDFF00; BOARD=0x427D0001

# ZH: 函数 crypto；所属工具 release_tool。
# EN: crypto
def crypto(mode,data):
    src=ROOT/'ThirdParty/Monocypher'; out=ROOT/'Build/Tools'; out.mkdir(parents=True,exist_ok=True)
    exe=out/'signing_helper.exe'; inputs=[src/'monocypher.c',src/'monocypher-ed25519.c',ROOT/'Tools/signing_helper.c']
    if not exe.exists() or any(p.stat().st_mtime>exe.stat().st_mtime for p in inputs):
        subprocess.run([shutil.which('gcc'),'-O2','-I'+str(src),*[str(p) for p in inputs],'-o',str(exe)],check=True)
    result=subprocess.run([str(exe),mode],input=data,capture_output=True)
    if result.returncode:raise ValueError('Signature operation rejected')
    return result.stdout

# ZH: 函数 public_key；所属工具 release_tool。
# EN: public key
def public_key():
    text=(ROOT/'Shared/update_public_key.h').read_text(encoding='utf8')
    values=re.findall(r'0x([0-9a-fA-F]{2})\b',text)
    if len(values)!=32:raise ValueError('Public key header malformed')
    return bytes(int(v,16) for v in values)

# ZH: 函数 keygen；所属工具 release_tool。
# EN: keygen
def keygen():
    private=ROOT/'.private/ota_seed.bin'
    if private.exists():raise FileExistsError('Existing signing key preserved; never overwrite it')
    private.parent.mkdir(exist_ok=True)
    seed=secrets.token_bytes(32); public=crypto("public",seed)
    with private.open('xb') as f:f.write(seed)
    header=ROOT/'Shared/update_public_key.h'
    (ROOT/'Migration/previous_update_public_key.h').write_bytes(header.read_bytes())
    header.write_text('#ifndef UPDATE_PUBLIC_KEY_H\n#define UPDATE_PUBLIC_KEY_H\n#include <stdint.h>\n'
        '/* Public verification key only. Private seed is excluded from delivery. */\n'
        'static const uint8_t update_public_key[32] = {'+','.join('0x%02X'%v for v in public)+'};\n#endif\n',encoding='utf8')
    print('Created project signing key. Back up .private separately. Rebuild bootloader and both slots.')

# ZH: 函数 vectors；所属工具 release_tool。
# EN: vectors
def vectors(blob,base):
    if len(blob)<8:raise ValueError('Short image')
    sp,pc=struct.unpack_from('<II',blob)
    if sp%8 or not 0x20000000<sp<=0x20030000 or not pc&1 or not base<=pc&~1<base+len(blob):
        raise ValueError('Image vectors do not match target slot')

# ZH: 函数 package；所属工具 release_tool。
# EN: package
def package(blob,version,base,seed):
    vectors(blob,base)
    if base not in (A,B) or not 8<=len(blob)<=MAX or not 0<version<2**32:raise ValueError('Invalid image/version')
    prefix=b'LTOYUPD1'+struct.pack('<6I',1,BOARD,version,len(blob),base,0)+hashlib.sha512(blob).digest()
    public=crypto("public",seed)
    if public!=public_key():raise ValueError('Signing key does not match firmware')
    sig=crypto("sign",seed+prefix)
    return prefix+sig+bytes(96)+blob

# ZH: 函数 inspect；所属工具 release_tool。
# EN: inspect
def inspect(data):
    if len(data)<264 or data[:8]!=b'LTOYUPD1':raise ValueError('Invalid package')
    fmt,board,version,size,base,reserved=struct.unpack_from('<6I',data,8)
    if (fmt,board,reserved)!=(1,BOARD,0) or base not in (A,B) or not version or not 8<=size<=MAX or len(data)!=size+256 or any(data[160:256]):
        raise ValueError('Invalid package metadata')
    crypto("verify",public_key()+data[96:160]+data[:96])
    if hashlib.sha512(data[256:]).digest()!=data[32:96]:raise ValueError('Image hash rejected')
    vectors(data[256:],base)
    return {'version':version,'base':hex(base),'image_bytes':size,'signature_verified':True}

# ZH: 函数 record；所属工具 release_tool。
# EN: record
def record(addr,kind,data):
    b=bytes([len(data)])+struct.pack('>H',addr)+bytes([kind])+data
    return ':'+(b+bytes([-sum(b)&255])).hex().upper()

# ZH: 函数 hex_data；所属工具 release_tool。
# EN: hex data
def hex_data(segments):
    rows=[];high=None;last=0
    for base,blob in sorted(segments):
        if base<last:raise ValueError('Overlapping segments')
        last=base+len(blob)
        if base<0x08000000 or last>0x08200000:raise ValueError('Only application flash addresses allowed')
        for offset in range(0,len(blob),16):
            address=base+offset
            if address>>16!=high:
                high=address>>16;rows.append(record(0,4,struct.pack('>H',high)))
            rows.append(record(address&65535,0,blob[offset:offset+16]))
    return '\n'.join(rows+[':00000001FF'])+'\n'

# ZH: 函数 factory；所属工具 release_tool。
# EN: factory
def factory(boot,pkg):
    info=inspect(pkg)
    if int(info['base'],16)!=A or not 8<=len(boot)<=0x10000:raise ValueError('Factory needs boot + slot A')
    vectors(boot,0x08000000)
    meta=pkg[:256]+struct.pack('<4I',0x594F544C,0xffffffff,0x434F4E46,0xffffffff)
    # Explicit blank B metadata prevents a stale higher version from being selected.
    # A full chip erase before programming remains required; HEX writes cannot turn 0 bits into 1.
    return hex_data([(0x08000000,boot),(0x08010000,meta),(A,pkg[256:]),(0x08110000,bytes([255])*272)])

# ZH: 函数 build；所属工具 release_tool。
# EN: build
def build():
    from source_fingerprint import fingerprint
    report=json.loads((ROOT/'Tests/verification_summary.json').read_text(encoding='utf8'))
    if report.get('verification_state')!='passed' or report.get('source_sha256')!=fingerprint():
        raise ValueError('Run verify_project.py on unchanged sources before packaging')
    hashes=report.get('artifact_hashes',{})
    required=['Bootloader/Output/boot.bin','Build/Slots/A/application_A.bin','Build/Slots/B/application_B.bin','MDK-ARM/Lora_terminal/Lora_terminal.hex']
    for name in required:
        if hashes.get(name)!=hashlib.sha256((ROOT/name).read_bytes()).hexdigest():
            raise ValueError('Unverified/stale artifact: '+name)
    version=int(re.search(r'#define PRODUCT_VERSION (\d+)U',(ROOT/'Shared/update_format.h').read_text())[1])
    out=ROOT/'Build/Release';out.mkdir(parents=True,exist_ok=True)
    seed=(ROOT/'.private/ota_seed.bin').read_bytes();entries=[]
    for slot,base in [('A',A),('B',B)]:
        blob=(ROOT/f'Build/Slots/{slot}/application_{slot}.bin').read_bytes()
        pkg=package(blob,version,base,seed);info=inspect(pkg)
        path=out/f'update_target_{slot}_v{version}.ltu';path.write_bytes(pkg)
        entries.append(dict(file=path.name,sha256=hashlib.sha256(pkg).hexdigest(),**info))
        if slot=='A':
            (out/'factory_stlink.hex').write_text(factory((ROOT/'Bootloader/Output/boot.bin').read_bytes(),pkg),encoding='ascii')
    shutil.copy2(ROOT/'MDK-ARM/Lora_terminal/Lora_terminal.hex',out/'development_stlink.hex')
    (out/'manifest.json').write_text(json.dumps({'version':version,'packages':entries,'private_key_included':False,'option_bytes_modified':False},indent=2)+'\n',encoding='utf8')
    print('Built signed A/B packages, factory and development HEX. No chip has been programmed.')

if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('action',choices=['keygen','build','inspect']);ap.add_argument('path',nargs='?',type=Path)
    args=ap.parse_args()
    if args.action=='keygen':keygen()
    elif args.action=='build':build()
    else:print(json.dumps(inspect(args.path.read_bytes()),indent=2))
