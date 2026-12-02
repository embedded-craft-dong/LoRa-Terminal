"""Build and verify both linked SD upgrade packages: --version N.

Does not access the board. Uses the existing signing key only inside the local
signing helper; private material is never included in the delivery directory.
"""
from pathlib import Path
import argparse, sys, subprocess, datetime, json, hashlib

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'Diagnostics/SdUpdate_20261030'))
import build_release as b

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--version',type=int,required=True)
    args=parser.parse_args()
    if not 0<args.version<2**32:parser.error('Version must be a positive uint32')
    stamp=datetime.datetime.now(datetime.timezone.utc).strftime('%Y%m%dT%H%M%SZ')
    run=ROOT/'Build/SdUpgrades'/f'v{args.version}_{stamp}'
    run.mkdir(parents=True,exist_ok=False)
    before=b.inputs();before['sd_builder']=b.sha(__file__)
    b.save(run/'source_inputs.json',before)
    for name in ['test_boot.py','test_release.py','test_ui.py']:
        with (run/(name+'.log')).open('w',encoding='utf8') as log:
            subprocess.run([sys.executable,str(ROOT/'Tools'/name)],cwd=ROOT,
                           stdout=log,stderr=log,check=True,timeout=300)
    images=[b.build_slot(run,slot,args.version) for slot in ['A','B']]
    now=b.inputs();now['sd_builder']=b.sha(__file__)
    if now!=before:raise RuntimeError('Sources changed during verification/build')
    seed=(ROOT/'.private/ota_seed.bin').read_bytes()
    records=[]
    for image in images:
        data=Path(image['image']).read_bytes()
        if hashlib.sha256(data).hexdigest()!=image['sha256']:raise RuntimeError('Image changed')
        pkg=b.release_tool.package(data,args.version,int(image['base'],16),seed)
        info=b.release_tool.inspect(pkg)
        dest=run/('Target_'+image['slot'])/'update.ltu';dest.parent.mkdir()
        dest.write_bytes(pkg)
        records.append({**info,'file':str(dest),'sha256':b.sha(dest)})
    del seed
    b.save(run/'manifest.json',{'version':args.version,'source_inputs':before,'packages':records,
                               'hardware_tested':False,'private_key_included':False})
    (run/'复制说明.txt').write_text(
        '在板子“更新”页面查看当前分区。当前A选Target_B/update.ltu；当前B选Target_A/update.ltu。\n'
        '版本必须高于当前版本。直烧版需先装引导程序，不能直接更新。\n'
        '复制update.ltu到SD根目录，Windows安全弹出，等板子重新接管SD。\n'
        '停止音乐/录音，保持USB供电；点检查更新包，校验通过后安装。\n'
        '安装完成后正常重新开机，再确认版本和基本功能。不要中途主动断电。\n'
        '此目录通过电脑测试、编译与签名校验；不代表已完成新版本实板验收。\n',encoding='utf8')
    print('Verified SD packages:',run)

if __name__=='__main__':main()
