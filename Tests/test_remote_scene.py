"""Exercise packet corruption, content changes, bounded caches and delayed USB state."""
from pathlib import Path
import collections, json, sys, time
from PIL import Image

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'Tools/RemotePanel'))
from scroll_scene import Atlas,AtlasCache,ScrollScene,RGB565,decode_rows,scene_fields,mix565,recolor_text
from remote_panel import Board


def state(key=123,y=0):
    return scene_fields(f'OK SCENE P=4 W=240 H=320 K={key:08X} Y={y} MAX=300 B=10,50,220,200 N=500 BG=4292 MC=40311 AC=26230 HL=-1,0 SB=0,0,0,0 T=0')


def reject(fn):
    try:fn()
    except (ValueError,IndexError):return
    raise AssertionError('Malformed input accepted')


a=Atlas(state())
for y in range(0,500,4):
    n=min(4,500-y)
    data=b''.join(bytes((1,220,(y+j)&255,(y+j)>>8)) for j in range(n))
    header=f'RATL 0000007B 220 {y} {n} {len(data)} {sum(data)&65535}'
    a.packet(header,data)
assert a.complete and a.next_row() is None
assert a.image.getpixel((2,499))==tuple(RGB565[499])
before=a.image.tobytes()
reject(lambda:a.packet('RATL 0000007B 220 499 2 8 0',b'\x01'*8))
reject(lambda:a.packet('RATL 0000007C 220 0 1 4 0',b'\x00'*4))
reject(lambda:decode_rows(b'\x01\x00\x00\x00',220,1))
reject(lambda:decode_rows(b'\x02',220,1))
assert a.image.tobytes()==before

# Hardware prioritizes prepared binary data over the textual acknowledgement.
tile=b'\x01\xdc\x00\x00';header=f'RATL 0000007B 220 0 1 4 {sum(tile)}'
for replies in [[('atlas',(header,tile)),('line','OK R TILE')],
                [('line','OK R TILE'),('atlas',(header,tile))]]:
    board=Board.__new__(Board);sent=[];board.send=sent.append
    stream=iter(replies);board.message=lambda:next(stream)
    sample=Atlas(state());board.atlas_tile(sample,0)
    assert sample.count==1 and sent==['R SCENE TILE 0000007B 0']
for response in [('line','RADONE 0000007B 1'),('line','RERR SCENE_CHANGED')]:
    sample=Atlas(state());board=Board.__new__(Board);board.send=lambda line:None
    replies=iter([('line','OK R ATLAS'),('atlas',(header,tile)),response]);board.message=lambda:next(replies)
    if 'RERR' in response[1]:
        try:board.atlas_block(sample,0,1)
        except RuntimeError:pass
        else:raise AssertionError('Changed scene committed')
        assert sample.count==0
    else:
        board.atlas_block(sample,0,1);assert sample.count==1

base=Image.new('RGB',(240,320),'#112233')
s=ScrollScene();s.accept(state(),a,base,now=10)
s.wheel(-120,now=10);s.wheel(-120,now=10)
assert s.animation[1]==184
commands=collections.deque()
def enqueue(line,move=False):
    if move and commands:commands[-1]=line
    else:commands.append(line)
for i in range(13):s.step(enqueue,now=10+i*.016)
assert round(s.y)==184 and commands[-1]=='R SCENE POS 0000007B 184'
s.accept(state(y=0),a,base,now=10.21)
assert round(s.y)==184 and s.pending==184 # A delayed state must not undo local animation.
s.accept(state(y=184),a,base,now=10.22);assert s.pending is None
s.accept(state(y=250),a,base,now=10.26)
s.step(enqueue,now=10.35);assert s.y==250 and len(commands)==1 # Physical updates are not echoed.
im=s.render();assert im.getpixel((20,60))==tuple(RGB565[260])
assert im.getpixel((0,0))==base.getpixel((0,0))
s.wheel(-120,now=11);s.step(enqueue,now=11.2)
s.accept(state(y=70),a,base,now=12.5);assert s.pending is None and s.y==70
s.accept(state(key=124),Atlas(state(key=124)),base,now=13)
assert s.y==0 and s.animation is None
s.clear();assert s.render() is None

cache=AtlasCache(limit=220*500*6*2)
for k in range(1,40):cache.get(state(key=k))
assert len(cache.entries)==2 and cache.get(state(key=39)).key==39
reject(lambda:scene_fields('OK SCENE P=4 W=240 H=320 K=1 Y=0 MAX=300 B=10,50,221,300 N=600 BG=0 MC=0 AC=0 HL=0,0 SB=0,0,0,0 T=0'))

# Every one of the renderer's 33 antialiasing levels must match RGB565 blending.
bg,muted,accent=0x10c4,0x9d77,0x6676
neutral=Image.frombytes('RGB',(33,1),b''.join(RGB565[mix565(muted,bg,n)] for n in range(33)))
colored=recolor_text(neutral,bg,muted,accent)
assert colored.tobytes()==b''.join(RGB565[mix565(accent,bg,n)] for n in range(33))

s.accept(state(),a,base)
times=[]
for i in range(500):
    s.y=i%301;t=time.perf_counter();s.render();times.append((time.perf_counter()-t)*1000)
assert max(times)<50
result={'passed':True,'checked':'packets, corruption, cache eviction, delayed ACK, physical scroll, key change, glyph blend, chrome preservation',
        'render_500_mean_ms':sum(times)/len(times),'render_500_max_ms':max(times)}
print(json.dumps(result,indent=2))
(ROOT/'Diagnostics/RemoteScenes_20261031/pc_tests.json').write_text(json.dumps(result,indent=2),encoding='utf-8')
