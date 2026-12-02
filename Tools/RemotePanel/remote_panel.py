"""USB panel: firmware-matched local launcher composition and real app pixel deltas."""
from __future__ import annotations
import argparse, collections, json, queue, sys, threading, time
from pathlib import Path
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / 'vendor'))
import serial
from serial.tools import list_ports
from PIL import Image, ImageTk
from home_scene import HomeScene, state_fields
from scroll_scene import AtlasCache, ScrollScene, scene_fields, RGB565

def find_port():
    ports = [p.device for p in list_ports.comports() if p.vid == 0x0483 and p.pid == 0x5740
             and 'BOOT' not in (p.serial_number or '').upper()]
    if len(ports) != 1:
        raise RuntimeError('请连接主板 USB；需要唯一的主程序串口。可用 --port COM18 指定。')
    return ports[0]

class Frame:
    def __init__(self):
        self.sequence = None
        self.width = self.height = self.next_y = 0
        self.rgb = bytearray()
        self.full = True
        self.changed_pixels = 0

    def begin(self, sequence, width, height, full):
        if (width,height) not in ((240,320),(320,240)): raise ValueError('Invalid geometry')
        if not full and (not self.rgb or (width,height)!=(self.width,self.height)):
            raise ValueError('Delta without matching baseline')
        if (width,height)!=(self.width,self.height): self.rgb=bytearray(width*height*3)
        self.sequence,self.width,self.height,self.next_y=sequence,width,height,0
        self.full=full;self.changed_pixels=0

    def packet(self, header: str, data: bytes):
        fields = header.split()
        if len(fields) != 8 or fields[0] != 'RPIX':
            raise ValueError('Invalid frame header')
        seq, w, h, y, rows, size, checksum = map(int, fields[1:])
        if (w, h) not in ((240, 320), (320, 240)) or not 1 <= rows <= 4:
            raise ValueError('Invalid screen geometry')
        if len(data) != size or size > 1056 or sum(data) & 65535 != checksum:
            raise ValueError('Pixel checksum/size mismatch')
        if y == 0:
            resized = (self.width, self.height) != (w, h)
            self.sequence, self.width, self.height, self.next_y = seq, w, h, 0
            # Retain the last completed rows while the next scan arrives.
            if resized or not self.rgb: self.rgb = bytearray(w * h * 3)
            self.full = True; self.changed_pixels = 0
        if (seq, w, h, y) != (self.sequence, self.width, self.height, self.next_y) or y + rows > h:
            raise ValueError('Out-of-order screen packet')
        at = 0
        for row in range(y, y + rows):
            if at >= len(data): raise ValueError('Missing row')
            mode = data[at]; at += 1
            if mode not in (0, 1): raise ValueError('Unknown pixel encoding')
            x = 0
            while x < w:
                run = 1
                if mode:
                    if at >= len(data): raise ValueError('Short run')
                    run = data[at]; at += 1
                if not run or x + run > w or at + 2 > len(data): raise ValueError('Invalid run')
                color = data[at] | data[at + 1] << 8; at += 2
                pixel = RGB565[color]
                start = (row * w + x) * 3
                self.rgb[start:start + run * 3] = pixel * run
                x += run
        if at != len(data): raise ValueError('Trailing pixel data')
        self.next_y += rows
        self.changed_pixels += w*rows

    def rectangle(self, header, data):
        fields=header.split()
        if len(fields)!=10 or fields[0]!='RREC': raise ValueError('Invalid rectangle header')
        seq,w,h,x,y,width,rows,size,checksum=map(int,fields[1:])
        if self.full or (seq,w,h)!=(self.sequence,self.width,self.height): raise ValueError('Missing delta start')
        if not (0<=x<w and 0<width<=w-x and self.next_y<=y<h and 1<=rows<=4 and y+rows<=h):
            raise ValueError('Invalid rectangle bounds/order')
        if not 0<size<=1056 or len(data)!=size or sum(data)&65535!=checksum:
            raise ValueError('Rectangle checksum/size mismatch')
        at=0; decoded=bytearray()
        for row in range(rows):
            if at>=len(data): raise ValueError('Missing rectangle row')
            mode=data[at];at+=1;col=0
            if mode not in (0,1): raise ValueError('Unknown encoding')
            while col<width:
                run=1
                if mode:
                    if at>=len(data): raise ValueError('Missing run')
                    run=data[at];at+=1
                if not run or col+run>width or at+2>len(data): raise ValueError('Invalid rectangle run')
                color=data[at]|data[at+1]<<8;at+=2
                pixel=RGB565[color]
                decoded.extend(pixel*run);col+=run
        if at!=len(data): raise ValueError('Trailing rectangle data')
        for row in range(rows):
            dest=((y+row)*w+x)*3;source=row*width*3
            self.rgb[dest:dest+width*3]=decoded[source:source+width*3]
        self.next_y=y+rows;self.changed_pixels+=width*rows

    def image(self, complete=False):
        if not self.rgb or (complete and self.full and self.next_y != self.height):
            raise ValueError('Incomplete frame')
        return Image.frombytes('RGB', (self.width, self.height), bytes(self.rgb))

class Board:
    def __init__(self, port=None):
        self.port = port or find_port()
        self.serial = serial.Serial(port=None, baudrate=115200, timeout=0.10, write_timeout=1)
        self.serial.dtr = self.serial.rts = False
        self.serial.port = self.port
        self.serial.open()
        self.buffer = bytearray()
        self.frame = Frame()
        self.last_receive = time.monotonic()
        # Clear an abandoned viewer stream, without resetting the board or touching SD.
        self.serial.write(b'R OFF\n')
        time.sleep(0.25)
        self.serial.reset_input_buffer()
        info=self.command('R INFO')
        self.protocol=int(dict(p.split('=',1) for p in info.split() if '=' in p).get('V','1'))
        self.received_bytes=0

    def close(self):
        if self.serial.is_open:
            try: self.serial.write(b'R OFF\n')
            finally: self.serial.close()

    def send(self, line):
        encoded = line.encode('ascii')
        if len(encoded) > 220 or b'\n' in encoded: raise ValueError('Invalid command length')
        self.serial.write(encoded + b'\n')

    def message(self, timeout=3):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            end = self.buffer.find(b'\n')
            if end >= 0:
                line = bytes(self.buffer[:end]).decode('ascii').strip()
                if line.startswith(('RPIX ','RREC ','RATL ')):
                    fields = line.split()
                    rectangle=fields[0]=='RREC'
                    atlas=fields[0]=='RATL'
                    if len(fields) != (7 if atlas else 10 if rectangle else 8): raise ValueError('Malformed pixel header')
                    n = int(fields[5 if atlas else 8 if rectangle else 6])
                    if not 0 < n <= 1056: raise ValueError('Invalid pixel packet size')
                    if len(self.buffer) >= end + 1 + n:
                        payload = bytes(self.buffer[end + 1:end + 1 + n])
                        del self.buffer[:end + 1 + n]
                        if atlas: return 'atlas', (line,payload)
                        if rectangle: self.frame.rectangle(line,payload)
                        else: self.frame.packet(line, payload)
                        return 'pixels', line
                else:
                    del self.buffer[:end + 1]
                    if line: return 'line', line
            data = self.serial.read(max(1, min(self.serial.in_waiting, 4096)))
            if data:
                self.received_bytes=getattr(self,'received_bytes',0)+len(data)
                self.buffer.extend(data); self.last_receive = time.monotonic()
                if len(self.buffer) > 8192: raise ValueError('USB response lost framing')
        raise TimeoutError('主板暂无响应；STOP 请短按 SW1 唤醒，AOD 请触摸唤醒。')

    def command(self, line):
        self.send(line)
        deadline = time.monotonic() + 4
        while time.monotonic() < deadline:
            kind, reply = self.message()
            if kind != 'line' or reply.startswith('RDONE'): continue
            if reply.startswith('ERR RX_'):
                self.send(line); continue
            if reply.startswith(('ERR', 'RERR')): raise RuntimeError(reply)
            if reply.startswith('OK'): return reply
        raise TimeoutError(line)

    def atlas_tile(self, atlas, row):
        command=f'R SCENE TILE {atlas.key:08X} {row}'
        self.send(command);ack=False;packet=None
        # The prepared binary packet has CDC priority over the console's text
        # acknowledgement. Accept either order, and drain both before another request.
        deadline=time.monotonic()+5
        while time.monotonic()<deadline:
            kind,reply=self.message()
            if kind=='atlas':
                if packet is not None:raise ValueError('Duplicate atlas response')
                packet=reply
            elif kind=='line':
                if reply.startswith('ERR RX_'):self.send(command);continue
                if reply.startswith(('ERR','RERR')):raise RuntimeError(reply)
                if reply=='OK R TILE':ack=True
            if ack and packet is not None:
                atlas.packet(*packet);return
        raise TimeoutError('Atlas acknowledgement timed out')

    def atlas_block(self,atlas,row,count=64):
        self.send(f'R SCENE STREAM {atlas.key:08X} {row} {count}')
        ack=done=False;packets=[];next_row=row;end=min(atlas.height,row+count)
        deadline=time.monotonic()+6
        while time.monotonic()<deadline:
            kind,reply=self.message()
            if kind=='atlas':
                y,rows,_=atlas.validate_packet(*reply)
                if y!=next_row or y+rows>end:raise ValueError('Out-of-order atlas batch')
                next_row+=rows;packets.append(reply)
            elif kind=='line':
                if reply.startswith(('ERR','RERR')):raise RuntimeError(reply)
                if reply=='OK R ATLAS':ack=True
                elif reply.startswith('RADONE '):
                    fields=reply.split()
                    if len(fields)!=3 or int(fields[1],16)!=atlas.key or int(fields[2])!=end or next_row!=end:
                        raise ValueError('Incomplete atlas batch')
                    done=True
            if ack and done:
                # Publish only after the board revalidated the scene's content key.
                for packet in packets:atlas.packet(*packet)
                return
        raise TimeoutError('Atlas batch timed out')

    def snapshot(self, commands=None, on_update=None, on_error=None, delta=False, request=None):
        reply=self.command(request or ('R DIFF' if delta and self.protocol>=2 and self.frame.rgb else 'R VIEW'))
        if 'FRAME=' in reply:
            info=dict(p.split('=',1) for p in reply.split() if '=' in p)
            self.frame.begin(int(info['FRAME']),int(info['W']),int(info['H']),bool(int(info['FULL'])))
        deadline = time.monotonic() + 12
        pending = False
        while time.monotonic() < deadline:
            if commands and not pending:
                command = commands()
                if command: self.send(command); pending = True
            kind, reply = self.message()
            if kind == 'pixels':
                if on_update: on_update(self.frame.image())
            elif reply.startswith('RDONE '):
                if int(reply.split()[1]) != self.frame.sequence: raise ValueError('Wrong frame end')
                if pending:
                    # Consume input acknowledgement before another frame command.
                    while True:
                        kind, reply = self.message()
                        if kind == 'line' and reply.startswith(('OK', 'ERR')):
                            if reply.startswith('ERR') and on_error: on_error(reply)
                            break
                return self.frame.image(complete=True)
            elif reply.startswith(('OK R', 'ERR R')):
                pending = False
                if reply.startswith('ERR') and on_error: on_error(reply)
            elif reply.startswith('RERR'):
                raise RuntimeError(reply)
        raise TimeoutError('Screen transfer timed out')

def text_commands(text):
    chunk = b''
    for char in text:
        data = char.encode('utf8')
        if len(chunk) + len(data) > 80:
            yield 'R TEXT ' + chunk.hex(); chunk = b''
        chunk += data
    if chunk: yield 'R TEXT ' + chunk.hex()

class Panel:
    def __init__(self, port=None):
        import tkinter as tk
        from tkinter import ttk
        self.tk, self.ttk = tk, ttk
        self.root = tk.Tk(); self.root.title('LoRa 终端 · USB 屏幕')
        self.root.geometry('660x850'); self.root.minsize(460, 620)
        self.commands = collections.deque(); self.lock = threading.Lock()
        self.events = queue.Queue(); self.stop = threading.Event()
        self.port = port
        self.drag = False; self.wheeling = False; self.last_point = (0, 0); self.scale = 1; self.origin = (0, 0)
        self.image = None; self.photo = None; self.last_move = 0; self.notice_until = 0
        self.scene=HomeScene();self.home_state=None;self.home_y=0.0;self.home_drag=None
        self.scroll_scene=ScrollScene();self.screen_item=None
        self.home_pending=None;self.home_animation=None;self.home_last_state=0;self.home_last_sent=0
        bar = ttk.Frame(self.root, padding=10); bar.pack(fill='x')
        ttk.Button(bar, text='返回', command=lambda: self.enqueue('R BACK')).pack(side='left')
        ttk.Button(bar, text='应用首页', command=lambda: self.enqueue('R HOME')).pack(side='left', padx=6)
        ttk.Button(bar, text='重新连接', command=self.reconnect).pack(side='left')
        self.status = tk.StringVar(value='正在连接主板 USB…')
        ttk.Label(bar, textvariable=self.status).pack(side='right')
        self.notice = tk.StringVar(value='')
        ttk.Label(self.root, textvariable=self.notice, foreground='#b04b26', wraplength=620).pack(fill='x', padx=12)
        self.canvas = tk.Canvas(self.root, background='#101923', highlightthickness=0, takefocus=True)
        self.canvas.pack(fill='both', expand=True, padx=10)
        self.canvas.bind('<Configure>', lambda e: self.paint())
        self.canvas.bind('<ButtonPress-1>', self.down)
        self.canvas.bind('<B1-Motion>', self.move)
        self.canvas.bind('<ButtonRelease-1>', self.up)
        self.canvas.bind('<KeyPress>', self.key)
        self.canvas.bind('<MouseWheel>', self.wheel)
        entrybar = ttk.Frame(self.root, padding=10); entrybar.pack(fill='x')
        ttk.Label(entrybar, text='中文 / 粘贴：先点板子上的输入框').pack(anchor='w')
        row = ttk.Frame(entrybar); row.pack(fill='x', pady=5)
        self.entry = ttk.Entry(row); self.entry.pack(side='left', fill='x', expand=True)
        self.entry.bind('<Return>', lambda e: self.send_text())
        ttk.Button(row, text='输入到板子', command=self.send_text).pack(side='right', padx=(6, 0))
        ttk.Label(entrybar, text='左键点击、按住拖动；滚轮滑动。长页面自动缓存，本地滚动；内容与实板同步。',
                  wraplength=610).pack(anchor='w')
        self.root.protocol('WM_DELETE_WINDOW', self.close)
        self.root.bind('<Alt-F4>', lambda e: self.close())
        self.thread = threading.Thread(target=self.worker, args=(port,), daemon=True); self.thread.start()
        self.root.after(50, self.tick)

    def enqueue(self, line, move=False):
        with self.lock:
            if move and self.commands and self.commands[-1][1]:
                self.commands[-1] = (line, True)
            elif len(self.commands) < 80 or (line.startswith('R TOUCH ') and line.endswith(' 0')):
                self.commands.append((line, move))

    def next_command(self):
        if self.stop.is_set(): raise InterruptedError('Viewer closed')
        with self.lock:
            return self.commands.popleft()[0] if self.commands else None

    def reconnect(self):
        if self.thread.is_alive(): return
        with self.lock: self.commands.clear()
        self.drag = self.wheeling = False
        self.status.set('正在连接主板 USB…'); self.notice.set('')
        self.thread = threading.Thread(target=self.worker, args=(self.port,), daemon=True)
        self.thread.start()

    def worker(self, port):
        board = None
        try:
            board = Board(port); self.events.put(('status', f'已连接 {board.port}'))
            scene=HomeScene();was_scene=False;previous_state=None
            cache=AtlasCache();active_scroll=None;base=None;last_chrome=0;previous_scroll=None
            last_preview = 0
            def preview(im):
                nonlocal last_preview
                if time.monotonic() - last_preview > 0.04:
                    self.events.put(('image', im)); last_preview = time.monotonic()
            while not self.stop.is_set():
                started = time.monotonic()
                if board.protocol>=3:
                    # Bound command draining so a continuous drag cannot starve scene updates.
                    for _ in range(4):
                        command=self.next_command()
                        if not command: break
                        try: board.command(command)
                        except RuntimeError as e:
                            if command.startswith('R SCENE POS '): self.events.put(('scroll_rejected',None))
                            else: self.events.put(('notice',str(e)))
                    state=state_fields(board.command('R HOME STATE'))
                    try: profile=scene.profile(state)
                    except (ValueError,KeyError,UnicodeError): profile=None
                    if profile is not None:
                        if active_scroll is not None:
                            self.events.put(('scroll',None));active_scroll=None;base=None
                        if state!=previous_state: self.events.put(('home',state))
                        was_scene=True;previous_state=state
                        elapsed=time.monotonic()-started
                        self.events.put(('status',f'{board.port} · 首页本地合成 {elapsed*1000:.0f} ms'))
                        self.stop.wait(max(0.001,0.020-elapsed));continue
                    if was_scene:
                        self.events.put(('home',None))
                        board.frame=Frame() # A full baseline is required after leaving the cached scene.
                        was_scene=False;previous_state=None
                if board.protocol>=4:
                    current=scene_fields(board.command('R SCENE STATE'))
                    if current is not None:
                        if (current['T'] and previous_scroll is not None and active_scroll==previous_scroll['identity'] and
                            all(current[k]==previous_scroll[k] for k in ('P','W','H','B','N','MAX')) and
                            cache.get(previous_scroll).complete):
                            # Pressed/focused button paint may change during a drag. Keep
                            # the settled atlas until release, but follow actual scroll Y.
                            old=cache.get(previous_scroll)
                            transient={**current,'key':old.key,'identity':old.identity}
                            self.events.put(('scroll',(transient,old,base)))
                            self.stop.wait(.02);continue
                        atlas=cache.get(current)
                        try:
                            if active_scroll!=current['identity']:
                                self.events.put(('scroll',None))
                                board.frame=Frame()
                                base=board.snapshot(self.next_command,preview)
                                check=scene_fields(board.command('R SCENE STATE'))
                                if check is None or check['identity']!=current['identity']: continue
                                current=check;active_scroll=current['identity'];last_chrome=time.monotonic()
                                self.events.put(('image',base))
                            if not atlas.complete:
                                # Short tile transactions let clicks/releases preempt cache construction.
                                for _ in range(1 if board.protocol>=5 else 8):
                                    command=self.next_command()
                                    if command:
                                        try: board.command(command)
                                        except RuntimeError as e: self.events.put(('notice',str(e)))
                                        break
                                    row=atlas.next_row(current['Y'])
                                    if row is None: break
                                    if board.protocol>=5:board.atlas_block(atlas,row)
                                    else:board.atlas_tile(atlas,row)
                                self.events.put(('status',f'{board.port} · 缓存长页面 {atlas.count*100//atlas.height}%'))
                                continue
                            if time.monotonic()-last_chrome>.4:
                                base=board.snapshot(self.next_command,delta=True,
                                    request=f'R SCENE CHROME {current["key"]:08X}')
                                last_chrome=time.monotonic()
                                check=scene_fields(board.command('R SCENE STATE'))
                                if check is None or check['identity']!=current['identity']: continue
                                current=check
                            self.events.put(('scroll',(current,atlas,base)))
                            previous_scroll=current
                            elapsed=time.monotonic()-started
                            self.events.put(('status',f'{board.port} · 页面本地滚动 {elapsed*1000:.0f} ms'))
                            self.stop.wait(max(.001,.020-elapsed));continue
                        except RuntimeError as e:
                            if 'SCENE_' in str(e): continue
                            raise
                    if active_scroll is not None:
                        self.events.put(('scroll',None));active_scroll=None;base=None
                        board.frame=Frame()
                try: im = board.snapshot(self.next_command, preview,
                    lambda error: self.events.put(('notice', '操作未接受：请先点击输入框，或等待板子当前操作结束。')),delta=True)
                except RuntimeError as e:
                    if 'ROTATED' in str(e): continue
                    raise
                if board.frame.changed_pixels: self.events.put(('image', im))
                elapsed=time.monotonic()-started
                label='整屏' if board.frame.full else ('局部' if board.frame.changed_pixels else '静止')
                self.events.put(('status', f'{board.port} · {label} {elapsed*1000:.0f} ms'))
                self.stop.wait(0.005 if board.frame.changed_pixels else 0.04)
        except Exception as e:
            if not self.stop.is_set():
                self.events.put(('home',None))
                self.events.put(('scroll',None))
                self.events.put(('status', '连接中断'))
                detail = str(e)
                if isinstance(e, serial.SerialException):
                    detail = '串口不可用：关闭其他 USB 屏幕或串口工具，检查主板 USB，再点“重新连接”。'
                self.events.put(('notice', detail))
        finally:
            if board:
                try: board.close()
                except Exception: pass

    def tick(self):
        latest = None
        while True:
            try: kind, value = self.events.get_nowait()
            except queue.Empty: break
            if kind == 'image': latest = value
            elif kind == 'home': self.accept_home(value);latest=None
            elif kind == 'scroll':
                if value is None: self.scroll_scene.clear()
                else:
                    self.scroll_scene.accept(*value)
                    self.image=self.scroll_scene.render();self.paint()
                latest=None
            elif kind == 'scroll_rejected':
                self.scroll_scene.pending=self.scroll_scene.animation=None
            elif kind == 'notice': self.notice.set(value); self.notice_until = time.monotonic()+5
            else: self.status.set(value)
        if self.notice_until and time.monotonic()>self.notice_until:
            self.notice.set('');self.notice_until=0
        if latest is not None: self.image = latest; self.paint()
        if self.scroll_scene.step(self.enqueue):
            self.image=self.scroll_scene.render();self.paint()
        if self.home_state is not None and self.home_animation is not None:
            start,target,when,duration,send=self.home_animation
            progress=min(1,(time.monotonic()-when)/duration)
            weight=1-(1-progress)**3 if send else progress
            self.set_home_y(start+(target-start)*weight,send,progress>=1)
            if progress>=1:self.home_animation=None
        if self.drag and time.monotonic() - self.last_move > 0.25:
            self.send_point(self.last_point, True, move=True)
        if not self.stop.is_set(): self.root.after(16, self.tick)

    def accept_home(self,state):
        if state is None:
            self.home_state=None;self.home_drag=None;self.home_pending=None;self.home_animation=None;return
        now=time.monotonic();y=int(state['Y'])
        changed=self.home_state is None or (state['W'],state['H'],state['ID'])!=(self.home_state['W'],self.home_state['H'],self.home_state['ID'])
        self.home_state=state
        if changed:
            self.home_y=y;self.home_pending=None;self.home_animation=None;self.home_drag=None
        elif self.home_pending is None and self.home_drag is None:
            # Smooth physical-board scroll samples between reports, without sending them back.
            if abs(self.home_y-y)>1:
                self.home_animation=(self.home_y,y,now,min(.08,max(.02,now-self.home_last_state)),False)
        elif self.home_drag is None and self.home_animation is None and y==self.home_pending:
            self.home_pending=None
        self.home_last_state=now;self.draw_home()

    def draw_home(self):
        if self.home_state is None:return
        self.image=self.scene.render(self.scene.at_position(self.home_state,self.home_y));self.paint()

    def set_home_y(self,y,send=True,force=False):
        if self.home_state is None:return
        y=max(0,min(int(self.home_state['MAX']),y));self.home_y=y
        if send:
            self.home_pending=round(y);now=time.monotonic()
            # Keep desktop animation responsive while coalescing absolute board positions.
            if force or now-self.home_last_sent>=.060:
                self.enqueue(f'R HOME POS {round(y)}',move=True);self.home_last_sent=now
        self.draw_home()

    def paint(self):
        if self.image is None: return
        w, h = self.image.size; cw, ch = self.canvas.winfo_width(), self.canvas.winfo_height()
        self.scale = max(0.2, min((cw-12)/w, (ch-12)/h))
        iw, ih = round(w*self.scale), round(h*self.scale)
        self.origin = ((cw-iw)//2, (ch-ih)//2)
        resized=self.image.resize((iw, ih), Image.Resampling.NEAREST)
        if self.photo is not None and self.photo.width()==iw and self.photo.height()==ih:
            self.photo.paste(resized)
        else:
            self.photo=ImageTk.PhotoImage(resized)
        if self.screen_item is None:
            self.screen_item=self.canvas.create_image(*self.origin,image=self.photo,anchor='nw',tags='screen')
        else:
            self.canvas.coords(self.screen_item,*self.origin)
            self.canvas.itemconfigure(self.screen_item,image=self.photo)

    def point(self, event):
        if self.image is None: return None
        w, h = self.image.size
        x, y = int((event.x-self.origin[0])/self.scale), int((event.y-self.origin[1])/self.scale)
        return max(0, min(w-1, x)), max(0, min(h-1, y))

    def send_point(self, point, pressed, move=False):
        if point is not None:
            self.last_point = point; self.last_move = time.monotonic()
            self.enqueue(f'R TOUCH {point[0]} {point[1]} {int(pressed)}', move)

    def down(self, e):
        if self.image is None or self.wheeling: return
        ox,oy=self.origin;w,h=self.image.size
        if not (ox<=e.x<ox+w*self.scale and oy<=e.y<oy+h*self.scale): return
        if self.home_state is not None:
            p=self.point(e);profile=self.scene.profile(self.home_state);bx,by,bw,bh=profile['body']
            if bx<=p[0]<bx+bw and by<=p[1]<by+bh:
                if self.home_animation is not None:
                    self.home_animation=None;self.set_home_y(self.home_y,True,True)
                self.canvas.focus_set();self.home_drag=(p,self.home_y,False)
            return
        if self.scroll_scene.state is not None:
            if (self.scroll_scene.contains(self.point(e)) and not self.scroll_scene.state['T'] and
                (self.scroll_scene.pending is not None or self.scroll_scene.animation is not None)):
                # Align the board to the pixels being clicked before sending touch.
                self.enqueue(f'R SCENE POS {self.scroll_scene.state["key"]:08X} {round(self.scroll_scene.y)}',move=True)
            self.scroll_scene.animation=self.scroll_scene.pending=None
        self.canvas.focus_set(); self.drag = True; self.send_point(self.point(e), True)
    def move(self, e):
        if self.home_drag is not None:
            start,y,moved=self.home_drag;p=self.point(e)
            moved=moved or abs(start[1]-p[1])+abs(start[0]-p[0])>=6
            self.home_drag=(start,y,moved)
            if moved:self.set_home_y(y+start[1]-p[1])
            return
        if self.drag: self.send_point(self.point(e), True, move=True)
    def up(self, e):
        if self.home_drag is not None:
            start,y,moved=self.home_drag;self.home_drag=None;p=self.point(e)
            if moved:self.set_home_y(y+start[1]-p[1],True,True)
            else:
                profile=self.scene.profile(self.home_state);bx,by,bw,bh=profile['body']
                for i,(x,cy,w,h) in enumerate(profile['cards']):
                    if x<=p[0]-bx<x+w and cy<=p[1]-by+self.home_y<cy+h:
                        # Absolute scroll is queued before navigation, preserving the return position.
                        if self.home_pending is not None:self.set_home_y(self.home_y,True,True)
                        self.enqueue(f'R OPEN {i+1}');break
            return
        if not self.drag: return
        self.drag = False; self.send_point(self.point(e), False)
    def wheel(self, e):
        p = self.point(e)
        if p is None or self.drag or self.wheeling: return
        if self.home_state is not None:
            if self.home_drag is not None:return
            target=self.home_animation[1] if self.home_animation and self.home_animation[4] else self.home_y
            target=max(0,min(int(self.home_state['MAX']),target-e.delta/120*92))
            self.home_animation=(self.home_y,target,time.monotonic(),.18,True);return
        if self.scroll_scene.contains(p):
            self.scroll_scene.wheel(e.delta);return
        self.wheeling = True
        direction = 1 if e.delta > 0 else -1
        self.send_point(p, True)
        for i in range(1, 5):
            target = (p[0], max(4, min(self.image.height-4, p[1]+direction*i*14)))
            self.root.after(i*45, lambda q=target: self.send_point(q, True))
        def finish():
            self.send_point(self.last_point, False);self.wheeling = False
        self.root.after(240, finish)
    def key(self, e):
        if e.keysym == 'F4' and e.state & 0x20008: self.close(); return 'break'
        keys = {'BackSpace':'BACKSPACE','Delete':'DELETE','Left':'LEFT','Right':'RIGHT','Return':'ENTER'}
        if e.keysym in keys: self.enqueue('R KEY ' + keys[e.keysym]); return 'break'
        if e.char and e.char.isprintable() and not e.state & 4:
            for c in text_commands(e.char): self.enqueue(c)
        return 'break'
    def send_text(self):
        for line in text_commands(self.entry.get()): self.enqueue(line)
        self.entry.delete(0, 'end')
    def close(self):
        if self.stop.is_set(): return
        self.stop.set(); deadline=time.monotonic()+1.5
        def finish():
            if self.thread.is_alive() and time.monotonic()<deadline: self.root.after(30,finish)
            else: self.root.destroy()
        finish()
    def run(self): self.root.mainloop()

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--port'); parser.add_argument('--capture', type=Path)
    parser.add_argument('--command', action='append', default=[])
    parser.add_argument('--self-test', type=Path, help=argparse.SUPPRESS)
    args = parser.parse_args()
    if args.self_test:
        import tkinter as tk
        scene = HomeScene()
        assert len(scene.profiles) == 2, 'Bundled launcher assets missing'
        root = tk.Tk(); root.withdraw()
        try:
            photo = ImageTk.PhotoImage(Image.new('RGB', (240, 320), '#101923'), master=root)
            assert photo.width() == 240 and photo.height() == 320
            root.update_idletasks()
            result = {'passed': True, 'frozen': bool(getattr(sys, 'frozen', False)),
                      'python': sys.version.split()[0], 'serial': serial.VERSION,
                      'tk': root.tk.call('info', 'patchlevel'), 'profiles': len(scene.profiles),
                      'profile_ids': sorted(k[2] for k in scene.profiles)}
            result['scroll_scene_cache']=True
            args.self_test.write_text(json.dumps(result, indent=2), encoding='utf8')
        finally: root.destroy()
        return
    if args.capture or args.command:
        board = Board(args.port)
        try:
            for cmd in args.command: print(board.command(cmd))
            if args.capture:
                time.sleep(0.25); start = time.monotonic(); im = board.snapshot(); im.save(args.capture)
                print(json.dumps({'path':str(args.capture.resolve()),'size':im.size,'seconds':time.monotonic()-start}))
        finally: board.close()
    else: Panel(args.port).run()

if __name__ == '__main__': main()
