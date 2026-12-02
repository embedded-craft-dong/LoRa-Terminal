"""Desktop composition of the firmware-exported launcher; unknown layouts fall back."""
import json
from pathlib import Path
from PIL import Image

def state_fields(line):
    if not line.startswith('OK HOME '): return {}
    return dict(p.split('=',1) for p in line.split() if '=' in p)

class HomeScene:
    def __init__(self, directory=None):
        directory=Path(directory or Path(__file__).with_name('assets'))
        self.profiles={};self.glyphs={}
        try:
            self.font=json.loads((directory/'font.json').read_text())
            for key,g in self.font['glyphs'].items():
                if g['w'] and g['h']: self.glyphs[key]=Image.open(directory/f'glyph_{key}.png').convert('RGBA')
            for mode in range(2):
                p=json.loads((directory/f'home_{mode}.json').read_text())
                p['base']=Image.open(directory/f'home_{mode}_base.png').convert('RGB')
                p['atlas']=Image.open(directory/f'home_{mode}_atlas.png').convert('RGB')
                p['scrollbar']=Image.open(directory/f'home_{mode}_scrollbar.png').convert('RGB')
                p['focus']=[Image.open(directory/f'home_{mode}_focus_{i}.png').convert('RGB') for i in range(27)]
                self.profiles[(str(p['w']),str(p['h']),p['id'])]=p
        except (OSError,ValueError,KeyError): self.profiles.clear()

    def profile(self,s):
        if s.get('P')!='0': return None
        p=self.profiles.get((s.get('W'),s.get('H'),s.get('ID')))
        if p is None or int(s['MAX'])!=p['max']: return None
        for field in ('C','T'):
            text='' if s[field]=='-' else bytes.fromhex(s[field]).decode('ascii')
            if any(str(ord(c)) not in self.font['glyphs'] for c in text): return None
        return p

    def text_image(self,text,width,center=False):
        im=Image.new('RGBA',(width,self.font['line_height']))
        advance=[]
        for i,c in enumerate(text):
            g=self.font['glyphs'][str(ord(c))]
            advance.append(g['kern'].get(str(ord(text[i+1])),g['advance']) if i+1<len(text) else g['advance'])
        x=(width-sum(advance))//2 if center else 0
        for c,a in zip(text,advance):
            k=str(ord(c));g=self.font['glyphs'][k]
            if k in self.glyphs: im.alpha_composite(self.glyphs[k],(x+g['x'],g['y']))
            x+=a
        return im

    def at_position(self,s,y):
        p=self.profile(s);out=dict(s);out['Y']=str(round(y))
        if p is not None and 'bar_start' in p:
            x,top,w,h=p['bar_start'];end=p['bar_end'][1]
            top+=round((end-top)*max(0,min(p['max'],y))/max(1,p['max']))
            out['SB']=f'{x},{top},{w},{h}'
        return out

    def render(self,s):
        p=self.profile(s)
        if p is None: return None
        y=int(s['Y']);focus=int(s['F'],16);bx,by,bw,bh=p['body']
        # Crop one cached long image. Never allocate a firmware framebuffer.
        body=Image.new('RGB',(bw,bh),tuple(p['background']))
        lo=max(0,y);hi=min(p['atlas'].height,y+bh)
        if hi>lo: body.paste(p['atlas'].crop((0,lo,bw,hi)),(0,lo-y))
        for i,(x,cy,w,h) in enumerate(p['cards']):
            if focus&(1<<i) and cy+h>y and cy<y+bh: body.paste(p['focus'][i],(x,cy-y))
        text=lambda k: '' if s[k]=='-' else bytes.fromhex(s[k]).decode('ascii')
        cx,cy=p['clock'];clock=self.text_image(text('C'),bw-cx)
        body.paste(clock,(cx,cy-y),clock)
        im=p['base'].copy();im.paste(body,(bx,by))
        fx,fy,fw,fh=p['footer'];footer=self.text_image(text('T'),fw,True);im.paste(footer,(fx,fy),footer)
        x,sy,w,h=map(int,s['SB'].split(','))
        if w>0 and h>0:
            # The scrollbar is purely visual; actual scroll/input stays owned by LVGL.
            bar=p['scrollbar'];cap=min(w,h//2,bar.height//2)
            if h==bar.height and w==bar.width: im.paste(bar,(x,sy))
            else:
                im.paste(bar.crop((0,0,bar.width,cap)).resize((w,cap)),(x,sy))
                if h>2*cap: im.paste(bar.crop((0,cap,bar.width,cap+1)).resize((w,h-2*cap)),(x,sy+cap))
                if cap: im.paste(bar.crop((0,bar.height-cap,bar.width,bar.height)).resize((w,cap)),(x,sy+h-cap))
        return im
