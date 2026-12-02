"""ZH: 实际源码逐行精读与可核查覆盖清单。EN: Source-bound close-reading ledger."""
from pathlib import Path
import sys,json,re,hashlib,zipfile
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'Tools/Learning'))
from common import owned,TOKEN,functions
from close_reading_notes import NOTES
OUT=ROOT/'Docs/CloseReading'

def cleaned(text):
    return TOKEN.sub(lambda m: ''.join('\n' if c=='\n' else ' ' for c in m[0]) if m[0].startswith(('//','/*')) else m[0],text)

def scope():
    paths=set(owned())
    for base in ['ESP32','Tools/Learning']:
        paths.update(p for p in (ROOT/base).rglob('*') if p.suffix in ('.c','.h','.py') and '__pycache__' not in p.parts)
    # These are documentation generators rather than firmware, but their own code remains visible.
    paths.update(p for p in (ROOT/'Tools').glob('*.py'))
    for p in sorted(paths):yield p,None
    for base in ['Core','USB_DEVICE']:
        for p in sorted((ROOT/base).rglob('*')):
            if p.suffix not in ('.c','.h'):continue
            text=p.read_text(encoding='utf-8-sig');allowed=set()
            for m in re.finditer(r'/\* USER CODE BEGIN ([^*]+)\*/([\s\S]*?)/\* USER CODE END [^*]+\*/',text):
                start=text.count('\n',0,m.start())+1;stop=text.count('\n',0,m.end())+1
                allowed.update(range(start,stop+1))
            if allowed:yield p,allowed

def main():
    OUT.mkdir(parents=True,exist_ok=True)
    binding=OUT/'note_bindings.json'
    if not binding.exists():
        binding.write_text(json.dumps({p:hashlib.sha256((ROOT/p).read_bytes()).hexdigest() for p in NOTES},indent=2),encoding='utf-8')
    hashes=json.loads(binding.read_text(encoding='utf-8'))
    files=[];index={};counts={'code_lines':0,'explained_lines':0,'structural_lines':0,'pending_lines':0,'data_lines':0}
    for p,allowed in scope():
        rel=p.relative_to(ROOT).as_posix();text=p.read_text(encoding='utf-8-sig');lines=text.splitlines();raw=cleaned(text).splitlines()
        digest=hashlib.sha256(p.read_bytes()).hexdigest();bound=rel in NOTES and hashes.get(rel)==digest
        notes=NOTES.get(rel,{}) if bound else {};rows=[];fc=dict.fromkeys(counts,0)
        fs=functions(text) if p.suffix in ('.c','.h') else []
        for f in fs:index.setdefault(f['name'],[]).append([len(files),f['line']])
        for n,line in enumerate(lines,1):
            if allowed is not None and n not in allowed:continue
            code=raw[n-1].strip() if n<=len(raw) else ''
            note=notes.get(n,'');kind='comment'
            if p.suffix=='.py' and code.startswith('#'):code=''
            if code:
                fc['code_lines']+=1
                if note:kind='explained';fc['explained_lines']+=1
                elif p.suffix=='.inc':kind='data';fc['data_lines']+=1;note='数据行尚未逐项解释；不把自动生成的字模/模型参数算作已精读。'
                elif code in ('{','}','};',');',']','else'):
                    kind='structural';fc['structural_lines']+=1
                    owner=next((f['name'] for f in fs if f['line']<=n<=text.count('\n',0,f['end'])+1),'当前声明')
                    note=f'{owner}内的结构边界：{code}。结合相邻已解释条件阅读；本行不冒充独立业务解释。'
                else:kind='pending';fc['pending_lines']+=1;note='尚未完成针对本行的精读。此前通用语法提示不计入完成。'
            elif note:kind='correction'
            elif line.strip():note='原有注释，保留原文；不自动等同于已经核实。'
            else:note='排版空行，没有运行期动作。'
            rows.append([n,line,note,kind])
        for k,v in fc.items():counts[k]+=v
        if not any(r[3] not in ('comment',) for r in rows):continue
        files.append({'path':rel,'rows':rows,'counts':fc,'sha256':digest,'bound':bound,'stale':rel in NOTES and not bound})
    # Rebuild function targets after empty user blocks were omitted.
    index={}
    for i,f in enumerate(files):
        p=ROOT/f['path']
        if p.suffix not in ('.c','.h'):continue
        visible={r[0] for r in f['rows']}
        for fun in functions(p.read_text(encoding='utf-8-sig')):
            if fun['line'] in visible:index.setdefault(fun['name'],[]).append([i,fun['line']])
    report={'date':'2026-10-18','complete':counts['pending_lines']==0 and counts['data_lines']==0,
            'scope':'User-owned C/H/Python, data arrays, CubeMX USER regions only; vendor/generated bodies excluded',
            'counts':counts,'files':[{'path':f['path'],**f['counts'],'sha256':f['sha256'],'notes_stale':f['stale']} for f in files]}
    assert all(1<=n<=len((ROOT/p).read_text(encoding='utf-8-sig').splitlines()) for p,notes in NOTES.items() for n in notes)
    assert not any(f['stale'] for f in files), 'Source changed: review notes and explicitly rebind hashes, do not silently attach stale notes.'
    data=json.dumps({'files':files,'index':index,'report':report},ensure_ascii=False,separators=(',',':')).replace('<','\\u003c')
    page=(ROOT/'Tools/Learning/close_reading_template.html').read_text(encoding='utf-8').replace('/*PAYLOAD*/',data)
    (OUT/'index.html').write_text(page,encoding='utf-8')
    (OUT/'coverage.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
    # Read-only annotated companions; .txt prevents accidental compilation or overwriting user code.
    textroot=OUT/'逐行旁注'
    for f in files:
        if not f['counts']['explained_lines']:continue
        target=textroot/(f['path']+'.txt');target.parent.mkdir(parents=True,exist_ok=True)
        content=[f"源文件：{f['path']}",f"源文件SHA256：{f['sha256']}",
                 f"未完成具体代码行：{f['counts']['pending_lines']}；不是替代源码，不参与编译。",
                 '每行先列原代码及原行号，紧随其后列解释。空行和原注释原样保留。','']
        for n,source,note,kind in f['rows']:
            content.append(f'{n:5d} | {source}')
            if kind!='comment':content.append(f'      ↳ {note}')
        target.write_text('\n'.join(content)+'\n',encoding='utf-8-sig')
    print(json.dumps({'files':len(files),**counts,'complete':report['complete']},ensure_ascii=False))

if __name__=='__main__':main()
