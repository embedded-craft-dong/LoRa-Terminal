"""Extract only calculator glyphs from the vendored Montserrat 24 (LVGL/MIT)."""
from pathlib import Path
import re
ROOT=Path(__file__).resolve().parents[1]
source=(ROOT/'KPS/ThirdParty/LVGL/src/font/lv_font_montserrat_24.c').read_text(encoding='utf8')
bitmap=source.split('glyph_bitmap[] = {',1)[1].split('};',1)[0]
bitmap=re.sub(r'/\*.*?\*/','',bitmap,flags=re.S)
data=bytes(int(x,16) for x in re.findall(r'0x([0-9a-fA-F]+)',bitmap))
dsc=source.split('glyph_dsc[] = {',1)[1].split('};',1)[0]
records=[list(map(int,re.findall(r'=\s*(-?\d+)',line))) for line in dsc.splitlines() if '.bitmap_index' in line]
chars=' %+-./0123456789=ACex';packed=bytearray();glyphs=[]
for char in chars:
    offset,advance,w,h,x,y=records[ord(char)-31]
    glyphs.append((ord(char),len(packed),(advance+8)//16,w,h,x,y))
    packed+=data[offset:offset+(w*h+1)//2]
out=['/* Calculator subset of LVGL Montserrat 24; same license as the vendored font. */',
 'static const uint8_t calc_font_bits[] = {']
out+=[' '+','.join(f'0x{x:02x}' for x in packed[i:i+24])+',' for i in range(0,len(packed),24)]
out+=['};','static const struct {uint16_t code,offset;uint8_t advance,w,h;int8_t x,y;} calc_glyphs[] = {']
out+=[' {'+','.join(map(str,g))+'},' for g in glyphs];out+=['};']
(ROOT/'Application/Presentation/src/app_ui_calc_font.inc').write_text('\n'.join(out)+'\n',encoding='ascii')
print('Calculator font bytes:',len(packed),'glyphs:',len(glyphs))
# Keep the function menu usable while the removable SD is absent or owned by USB.
fixed=ROOT/'Application/Presentation/src/app_ui_cjk16.inc'
text=fixed.read_text(encoding='utf8');present=set(int(x,16) for x in re.findall(r'\{0x([0-9A-F]+)U,',text))
needed=set(map(ord,'基础科学单位换算进制转换日期差电阻色环错误输入无效或超出范围结果'))-present
font=(ROOT/'Assets/Fonts/cjk16.bin').read_bytes();assert len(font)==681488
rows=[]
for c in sorted(needed):
    assert 0x4e00<=c<=0x9fff
    glyph=font[16+(c-0x4e00)*32:16+(c-0x4e00+1)*32]
    rows.append('    {0x%04XU, {'%c+','.join('0x%02X'%b for b in glyph)+'}}, /* '+chr(c)+' */')
if rows:
    end=text.rfind('};');assert end>=0
    fixed.write_text(text[:end]+'\n'.join(rows)+'\n'+text[end:],encoding='utf8')
print('Added fixed calculator/menu characters:',len(rows))
