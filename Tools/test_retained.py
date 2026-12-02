# @learning ZH: test_retained 工程工具，在电脑运行。
# EN: Project tool: test_retained, executed on the host.
from pathlib import Path
import subprocess, shutil
root=Path(__file__).resolve().parents[1];out=root/'Tests/out';out.mkdir(exist_ok=True)
compiler=shutil.which('gcc');include=root/'Application/Domain/include';source=root/'Application/Domain/src'
suites=[('product_v5_test',['power_policy','audio_envelope','shortcut_config','key_mapping'],[]),
        ('tinyml_test',['audio_insight','digit_model'],[str(root/'Tests/digit_vectors.bin')])]
lines=[]
for name,modules,args in suites:
 subprocess.run([compiler,'-std=c99','-Wall','-Wextra','-O2','-I'+str(include),str(root/'Tests'/(name+'.c')),
                 *[str(source/(m+'.c')) for m in modules],'-o',str(out/(name+'.exe'))],check=True)
 r=subprocess.run([str(out/(name+'.exe')),*args],check=True,capture_output=True,text=True)
 print(r.stdout,end='');lines.append(r.stdout)
(out/'retained_result.txt').write_text(''.join(lines),encoding='utf8')
