"""Desktop gestures stay immediate despite delayed serial acknowledgements."""
from pathlib import Path
import sys,collections,threading,time,json
from types import SimpleNamespace as N
ROOT=Path(__file__).resolve().parents[1];sys.path.insert(0,str(ROOT/'Tools/RemotePanel'))
from remote_panel import Panel
from home_scene import HomeScene,state_fields
p=Panel.__new__(Panel);p.scene=HomeScene();p.home_state=None;p.home_y=0;p.home_drag=None
p.home_pending=None;p.home_animation=None;p.home_last_state=0;p.home_last_sent=0
p.commands=collections.deque();p.lock=threading.Lock();p.paint=lambda:None
p.canvas=N(focus_set=lambda:None);p.origin=(0,0);p.scale=1;p.drag=False;p.wheeling=False
s=state_fields((ROOT/'Tests/out/home_0_ref_4.txt').read_text());p.accept_home(s)
p.down(N(x=120,y=280));p.move(N(x=120,y=95));assert p.home_y==185
p.up(N(x=120,y=95));assert p.commands[-1][0]=='R HOME POS 185'
assert all(not cmd.startswith('R TOUCH') and not cmd.startswith('R OPEN') for cmd,_ in p.commands)
p.accept_home(s);assert p.home_y==185 and p.home_pending==185 # stale USB state must not snap back
p.accept_home({**s,'Y':'185'});assert p.home_pending is None
p.set_home_y(556,True,True);p.down(N(x=193,y=252));p.up(N(x=193,y=252))
assert list(p.commands)[-2:]==[('R HOME POS 556',True),('R OPEN 27',False)]
p.commands.clear();p.accept_home(None);assert p.home_state is None and p.home_pending is None
p.accept_home(s);p.wheel(N(x=120,y=180,delta=-120));assert p.home_animation[1]==92
p.wheel(N(x=120,y=180,delta=-120));assert p.home_animation[1]==184
p.home_animation=None
times=[]
for i in range(300):
    t=time.perf_counter();p.set_home_y((i*3)%557,True);times.append((time.perf_counter()-t)*1000)
assert len(p.commands)<=1 # coalescing cannot create a backlog of stale positions
print(json.dumps({'drag_no_touch_packets':True,'stale_state_no_snapback':True,'scroll_before_open':True,
 'repeated_wheel_accumulates':True,'coalesced_queue':len(p.commands),'render_300_max_ms':max(times)},indent=2))
