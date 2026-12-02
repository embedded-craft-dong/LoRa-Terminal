# @learning ZH: prepare_sd 工程工具，在电脑运行。
# EN: Project tool: prepare_sd, executed on the host.
"""Stage SD assets inside this project; never formats or writes a removable drive."""
from pathlib import Path
import shutil,hashlib,json
root=Path(__file__).resolve().parents[1]
target=root/'Build/SD_Card'
for name in ['fonts','books','photos','voice','logic','logs','inbox']:(target/name).mkdir(parents=True,exist_ok=True)
source=root/'Assets/Fonts/cjk16.bin'
assert len(source.read_bytes())==681488
shutil.copy2(source,target/'fonts/cjk16.bin')
shutil.copy2(root/'Assets/Fonts/OFL.txt',target/'fonts/OFL.txt')
(target/'books/READ_ME.txt').write_text('Lora Terminal\nUTF-8 text reader.\n支持中文。左右按钮翻段，上下滑动阅读。\n',encoding='utf8')
(target/'COPY_TO_SD.txt').write_text('将本文件夹内的fonts、books等目录复制到SD卡根目录。不要将整个SD_Card作为一层目录。\n中文字库必须是fonts/cjk16.bin；缺少时英文仍显示，中文显示方框。\n无需格式化SD，不要覆盖已有录音和照片。\n',encoding='utf8')
(target/'assets_manifest.json').write_text(json.dumps({'fonts/cjk16.bin':hashlib.sha256(source.read_bytes()).hexdigest()},indent=2),encoding='utf8')
print(target)
