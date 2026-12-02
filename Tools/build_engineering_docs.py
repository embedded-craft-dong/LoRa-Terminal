"""ZH: 构建可打印工程文档与可追溯排障册。EN: Build printable engineering guides."""
from pathlib import Path
import json
import html
import hashlib
import zipfile

ROOT = Path(__file__).resolve().parents[1]
DEST = ROOT / 'Docs/Engineering'
STYLE = '''body{font-family:system-ui,"Microsoft YaHei",sans-serif;background:#eef3f6;color:#203344;margin:0;line-height:1.85}main{max-width:1080px;margin:auto;padding:32px;background:white}h1,h2{color:#135a68}h2{margin-top:2em;border-bottom:2px solid #dce9ee}table{border-collapse:collapse;width:100%;margin:18px 0}th,td{border:1px solid #bdcdd4;padding:10px;text-align:left;vertical-align:top}td:empty{height:32px}th{background:#eaf2f5}pre{white-space:pre-wrap;background:#edf5f8;padding:20px;overflow-wrap:anywhere}article{border:1px solid #cbdde3;padding:20px;margin:20px 0;border-radius:8px}.warning{background:#fff3d7;border-left:5px solid #bf8b22;padding:16px}input{font:inherit;width:95%;padding:12px}summary{cursor:pointer;font-weight:bold}a{color:#12676b}button{padding:8px 14px}nav{padding:12px;background:#eaf2f5}small{color:#536c78}@media print{body{background:white}main{padding:0;max-width:none}nav,button,input{display:none}article{break-inside:avoid}h2,h3{break-after:avoid}thead{display:table-header-group}}'''

def wrap(title, body, script=''):
    # ZH: 内容来自受控文档；案例字段另行HTML转义。EN: Escape case fields separately.
    return '<!doctype html><html lang="zh-CN"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>'+title+'</title><style>'+STYLE+'</style><main><nav><a href="01_焊接后检查.html">焊接检查</a> · <a href="02_当前代码精读.html">代码精读</a> · <a href="03_排障案例.html">排障案例</a> <button onclick="window.print()">打印 / 存为PDF</button></nav>'+body+'<footer><small>2026-10-18起维护。实测、审查风险和历史报告分别标注；未测不等于通过。</small></footer></main>'+script+'</html>'

def main():
    for source, name, title in [('assembly_simple.html','01_焊接后检查.html','万用表简单检查'),('reading_current.html','02_当前代码精读.html','当前代码精读')]:
        (DEST/name).write_text(wrap(title,(DEST/source).read_text(encoding='utf-8')),encoding='utf-8')
    records=json.loads((DEST/'records.json').read_text(encoding='utf-8'))
    assert len({r['id'] for r in records})==len(records)
    body='<h1>排障案例册</h1><p>不是编造的完整开发日记：有记录的故障和修订才收录；无法还原首次发现过程的条目明确说明。搜索编号、关键词、模块或状态。未来新证据更新原条目，保留历史。</p><input id="q" placeholder="例如：DMA、IWDG、中文、未闭环"><p id="count"></p>'
    for r in records:
        body+='<article><h2>'+html.escape(r['id']+' · '+r['title'])+'</h2><p><b>状态：</b>'+html.escape(r['status'])+'</p>'
        for key,label in [('evidence','证据来源'),('symptom','现象 / 怎样发现'),('investigation','怎样排查'),('cause','原因与证据边界'),('solution','具体处理'),('verification','如何验证 / 还缺什么'),('lesson','下次怎么避免')]:
            body+='<h3>'+label+'</h3><p>'+html.escape(r[key])+'</p>'
        body+='</article>'
    body+='<h2>新增案例规则</h2><p>在records.json追加唯一DBG编号，填写现象、假设、证据、根因、修改、验证和限制；然后运行python Tools/build_engineering_docs.py。不要运行旧Migration修订脚本来重演故障：它们是历史证据，可能覆盖当前代码。AGENTS.md已经记录后续维护规则。</p><p>IWDG依据：<a href="https://www.st.com/resource/en/reference_manual/dm00031020-stm32f405-415-stm32f407-417-stm32f427-437-and-stm32f429-439-advanced-arm-based-32-bit-mcus-stmicroelectronics.pdf">ST RM0090</a>及工程内ST F4 HAL源码。</p>'
    script='''<script>const q=document.getElementById('q'),items=[...document.querySelectorAll('article')];function filter(){let n=0;for(const a of items){a.hidden=!a.textContent.toLowerCase().includes(q.value.toLowerCase());if(!a.hidden)n++}document.getElementById('count').textContent=`显示 ${n} / ${items.length} 条`}q.addEventListener('input',filter);filter();</script>'''
    (DEST/'03_排障案例.html').write_text(wrap('工程排障案例',body,script),encoding='utf-8')
    files=[DEST/n for n in ['01_焊接后检查.html','02_当前代码精读.html','03_排障案例.html','README.txt','records.json']]
    manifest={p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in files}
    (DEST/'SHA256.json').write_text(json.dumps(manifest,indent=2,ensure_ascii=False),encoding='utf-8')
    with zipfile.ZipFile(DEST/'发给焊接人员_检查指南.zip','w',zipfile.ZIP_DEFLATED) as z:
        # ZH: 独立页不依赖教程导航目标。EN: Remove links outside the assembly handoff.
        page=(DEST/'01_焊接后检查.html').read_text(encoding='utf-8')
        begin=page.index('<nav>');end=page.index('</nav>',begin)+len('</nav>')
        z.writestr('焊接后检查.html',page[:begin]+'<button onclick="window.print()">打印 / 存为PDF</button>'+page[end:])
        z.writestr('先读我.txt','打开HTML即可阅读或打印。先确认实际生产PCB版本；按顺序检查并填写实测。此包没有固件，未测项交回项目负责人验收。')
    with zipfile.ZipFile(DEST/'发给焊接人员_检查指南.zip') as z: assert z.testzip() is None
    print('Built 3 offline guides,',len(records),'evidence-labelled cases and assembly handoff ZIP.')

if __name__=='__main__':
    main()
