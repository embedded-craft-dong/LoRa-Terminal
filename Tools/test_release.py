# @learning ZH: test_release 工程工具，在电脑运行。
# EN: Project tool: test_release, executed on the host.
"""Package tool uses a public test key override; never reads the real private seed."""
import release_tool as r
import struct
seed=bytes(range(32));pub=r.crypto('public',seed);r.public_key=lambda:pub
blob=struct.pack('<II',0x20010000,r.A+9)+bytes(range(256))*8
pkg=r.package(blob,12,r.A,seed);assert r.inspect(pkg)['version']==12
for pos in [0,8,12,16,20,24,28,32,95,96,159,160,255,256,len(pkg)-1]:
    bad=bytearray(pkg);bad[pos]^=1
    try:r.inspect(bytes(bad))
    except ValueError:pass
    else:raise AssertionError(('accepted tamper',pos))
boot=struct.pack('<II',0x20010000,0x08000009)+bytes(100)
text=r.factory(boot,pkg);memory={};high=0
for line in text.splitlines():
    row=bytes.fromhex(line[1:]);assert sum(row)%256==0
    count=row[0];address=int.from_bytes(row[1:3],'big');kind=row[3];data=row[4:-1];assert len(data)==count
    if kind==4:high=int.from_bytes(data,'big')<<16
    elif kind==0:
        for i,b in enumerate(data):
            assert high+address+i not in memory;memory[high+address+i]=b
assert bytes(memory[r.A+i] for i in range(len(blob)))==blob
assert bytes(memory[0x08110000+i] for i in range(272))==bytes([255])*272
assert int.from_bytes(bytes(memory[0x08010108+i] for i in range(4)),'little')==0x434f4e46
assert all(0x08000000<=a<0x08200000 for a in memory)
print('PASS release: independent test key, signed header/hash/vector tampering rejection, Intel HEX checksum/segments/blank B metadata, no option-byte addresses')
