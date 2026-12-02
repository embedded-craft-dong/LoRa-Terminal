"""ZH: 只增加自写代码双语注释，并验证词法/AST不变。EN: Add bilingual comments with semantic guards."""
import sys,re,ast,json,zipfile,hashlib
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent/'Learning'))
from common import *
OUT=ROOT/'Docs/Learning';OUT.mkdir(exist_ok=True,parents=True)
BACKUP=ROOT/'Migration/comments_before_20261007.zip'

def ccomment(lines):
    return '/** @learning 双语阅读注释 / Bilingual reading notes\n'+''.join(' * '+line.replace('*/','* /')+'\n' for line in lines)+' */\n'

def function_note(f,p,text):
    zh,en=purpose(f,p);body=masked(text[f['brace']:f['end']])
    calls=list(dict.fromkeys(re.findall(r'\b([A-Za-z_]\w*)\s*\(',body)))
    calls=[x for x in calls if x not in ('if','for','while','switch','sizeof','return') and x!=f['name']]
    args=' '.join(f['args'].split())
    lines=['ZH: '+zh,'EN: '+en]
    if args and args!='void':lines+=['参数 / Parameters: '+args]
    lines+=['返回类型 / Return type: '+f['ret'].replace('static ','')]
    if calls:lines+=['阅读下游调用 / Follow calls: '+', '.join(calls[:10])+(' ...' if len(calls)>10 else '')]
    if 'osMutexAcquire' in calls:lines+=['并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.']
    if 'app_storage_submit' in calls:lines+=['异步 / Async: 入队成功不是磁盘成功；后续取回复才知道结果。 / Enqueue success is not disk completion; consume the reply.']
    if '(uint32_t)' in body and re.search(r'\w+\s*-\s*\w+',body):lines+=['计时 / Timing: 留意无符号差值与回绕；单位以变量后缀和调用约定为准。 / Observe unsigned differences, wraparound and declared units.']
    return ccomment(lines)

def annotate_c(p,text):
    m=module(p);own=OWNERS.get(layer(p),('用户代码。','Owned code.'))
    inserts=[(0,ccomment(['文件 / File: '+p.relative_to(ROOT).as_posix(),'ZH: '+m[0]+'。'+m[2],'EN: '+m[1]+'.', '上下文 / Context: '+own[0]+' / '+own[1], '学习入口 / Guide: Docs/Learning/index.html']))]
    fs=functions(text)
    for f in fs:inserts.append((f['start'],function_note(f,p,text)))
    # A header may expose declarations without bodies. Add a short API reading note.
    if p.suffix=='.h':
        s=masked(text)
        pat=re.compile(r'(?m)^[ \t]*(?:extern\s+)?(?:const\s+)?(?:unsigned\s+)?[A-Za-z_]\w*(?:[ \t]+|[ \t]*\*+[ \t]*)([A-Za-z_]\w*)[ \t]*\([^;{}]*\)[ \t]*;')
        for a in pat.finditer(s):
            name=a[1];fake={'name':name}
            zh,en=purpose(fake,p)
            inserts.append((a.start(),ccomment(['ZH: '+zh,'EN: '+en,'声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.'])))
    for at,comment in sorted(inserts,reverse=True):text=text[:at]+comment+text[at:]
    return text,len(fs)

def annotate_python(p,text):
    tree=ast.parse(text);lines=text.splitlines(keepends=True);inserts=[]
    for n in ast.walk(tree):
        if isinstance(n,(ast.FunctionDef,ast.AsyncFunctionDef,ast.ClassDef)):
            at=min([n.lineno]+[d.lineno for d in getattr(n,'decorator_list',[])])-1
            indent=' '*n.col_offset
            purpose_text=ast.get_docstring(n) or n.name.replace('_',' ')
            purpose_text=' '.join(purpose_text.split())[:180]
            inserts.append((at,indent+'# ZH: '+('类' if isinstance(n,ast.ClassDef) else '函数')+' '+n.name+'；所属工具 '+p.stem+'。\n'+indent+'# EN: '+purpose_text+'\n'))
    for at,comment in sorted(inserts,reverse=True):lines.insert(at,comment)
    result=''.join(lines);header='# @learning ZH: '+module(p)[0]+'，在电脑运行。\n# EN: '+module(p)[1]+', executed on the host.\n'
    if result.startswith('#!'):
        first,rest=result.split('\n',1);return first+'\n'+header+rest,len(inserts)
    return header+result,len(inserts)

def main():
    files=owned();protected={}
    for base in ['Core','Drivers','Middlewares','KPS','USB_DEVICE','ThirdParty','Bootloader/Inc']:
        for p in (ROOT/base).rglob('*'):
            if p.is_file():protected[p.relative_to(ROOT).as_posix()]=digest(p)
    if not BACKUP.exists():
        with zipfile.ZipFile(BACKUP,'w',zipfile.ZIP_DEFLATED) as z:
            for p in files:z.write(p,p.relative_to(ROOT).as_posix())
    reports=[]
    for p in files:
        before=p.read_text(encoding='utf-8-sig')
        if '@learning' in before[:800]:continue
        if p.suffix=='.py':
            after,count=annotate_python(p,before)
            assert ast.dump(ast.parse(before))==ast.dump(ast.parse(after)),p
        else:
            after,count=annotate_c(p,before)
            assert tokens(before)==tokens(after),p
        p.write_text(after,encoding='utf8');reports.append({'file':p.relative_to(ROOT).as_posix(),'functions':count,'semantics_unchanged':True})
    assert all(digest(ROOT/n)==d for n,d in protected.items()),'Generated/vendor code changed'
    (OUT/'comment_audit.json').write_text(json.dumps({'scope':'owned source and host tools/tests; generated/vendor files unchanged','files':reports,'protected_file_count':len(protected),'protected_unchanged':True,'backup':BACKUP.relative_to(ROOT).as_posix()},ensure_ascii=False,indent=2),encoding='utf8')
    print('Commented',len(reports),'files;',sum(x['functions'] for x in reports),'definitions; protected',len(protected),'files unchanged; tokens/AST unchanged')
if __name__=='__main__':main()
