"""Run Tests/out/test_ui.exe --export-home first; export and verify cached scenes."""
import json
from pathlib import Path
from PIL import Image, ImageChops
from home_scene import HomeScene,state_fields
ROOT=Path(__file__).resolve().parents[2];source=ROOT/'Tests/out';dest=Path(__file__).with_name('assets');dest.mkdir(exist_ok=True)
for mode in range(2):
    p=json.loads((source/f'home_{mode}.json').read_text())
    p['bar_start']=list(map(int,state_fields((source/f'home_{mode}_ref_4.txt').read_text())['SB'].split(',')))
    p['bar_end']=list(map(int,state_fields((source/f'home_{mode}_ref_7.txt').read_text())['SB'].split(',')))
    base=Image.open(source/f'home_{mode}_base.ppm').convert('RGB');p['background']=list(base.getpixel((0,0)))
    Image.open(source/f'home_{mode}_scrollbar.ppm').save(dest/f'home_{mode}_scrollbar.png')
    atlas=Image.new('RGB',(p['body'][2],p['body'][3]+p['max']),tuple(p['background']))
    covered=0
    for i,y in enumerate(p['tiles']):
        tile=Image.open(source/f'home_{mode}_tile_{i}.ppm').convert('RGB')
        if y<covered:
            overlap=min(covered-y,tile.height)
            assert ImageChops.difference(atlas.crop((0,y,tile.width,y+overlap)),tile.crop((0,0,tile.width,overlap))).getbbox() is None
        atlas.paste(tile,(0,y));covered=max(covered,y+tile.height)
    base.save(dest/f'home_{mode}_base.png');atlas.save(dest/f'home_{mode}_atlas.png')
    for i in range(27): Image.open(source/f'home_{mode}_focus_{i}.ppm').save(dest/f'home_{mode}_focus_{i}.png')
    (dest/f'home_{mode}.json').write_text(json.dumps(p,indent=2))
font=json.loads((source/'home_font.json').read_text());background=tuple(p['background'])
for k,g in font['glyphs'].items():
    if g['w'] and g['h']:
        im=Image.open(source/f'home_glyph_{k}.ppm').convert('RGBA')
        im.putdata([(*pixel[:3],0 if pixel[:3]==background else 255) for pixel in im.getdata()]);im.save(dest/f'glyph_{k}.png')
(dest/'font.json').write_text(json.dumps(font,separators=(',',':')))
scene=HomeScene();results=[]
for mode in range(2):
    for i in range(8):
        s=state_fields((source/f'home_{mode}_ref_{i}.txt').read_text())
        im=scene.render(s);expected=Image.open(source/f'home_{mode}_ref_{i}.ppm').convert('RGB')
        diff=ImageChops.difference(im,expected);bounds=diff.getbbox()
        im.save(source/f'home_{mode}_composite_{i}.png')
        if bounds: diff.save(source/f'home_{mode}_diff_{i}.png')
        results.append({'mode':mode,'position':s['Y'],'difference':bounds})
        assert bounds is None,results[-1]
assert scene.render({**s,'ID':'00000000'}) is None
assert scene.render({**s,'P':'1'}) is None
print(json.dumps({'exact_pixel_reference_frames':results,'fallback_layout_and_page':True},indent=2))
