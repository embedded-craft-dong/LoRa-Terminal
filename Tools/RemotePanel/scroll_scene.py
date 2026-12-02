"""Bounded PC-side caches of live, firmware-rendered scroll content."""
from collections import OrderedDict
import time
from PIL import Image, ImageDraw

# RGB565 expansion is shared by raw rows and RLE runs, avoiding per-pixel arithmetic.
RGB565 = tuple(bytes((r * 255 // 31, g * 255 // 63, b * 255 // 31))
               for r in range(32) for g in range(64) for b in range(32))


def mix565(foreground, background, step):
    """Match this firmware's LVGL RGB565 / LV_COLOR_MIX_ROUND_OFS=0 path."""
    bg = (background | background << 16) & 0x7e0f81f
    fg = (foreground | foreground << 16) & 0x7e0f81f
    result = (((((fg-bg) & 0xffffffff)*step & 0xffffffff) >> 5)+bg) & 0x7e0f81f
    return ((result >> 16) | result) & 65535


def recolor_text(image, background, muted, accent):
    palette = {RGB565[mix565(muted, background, step)]: RGB565[mix565(accent, background, step)]
               for step in range(33)}
    # Green has enough distinct levels in the current theme to preserve every
    # quantized glyph coverage value; use Pillow's C loop instead of Python pixels.
    greens = {color[1] for color in palette}
    if len(greens) == len(palette):
        channel = image.getchannel('G')
        tables = [list(range(256)) for _ in range(3)]
        for old, new in palette.items():
            for i in range(3): tables[i][old[1]] = new[i]
        return Image.merge('RGB', tuple(channel.point(table) for table in tables))
    raw = image.tobytes()
    return Image.frombytes('RGB', image.size, b''.join(palette.get(raw[i:i+3], raw[i:i+3]) for i in range(0, len(raw), 3)))


def decode_rows(data, width, rows):
    """Validate the whole packet before publishing any pixels."""
    at = 0
    out = bytearray()
    for _ in range(rows):
        if at >= len(data) or data[at] not in (0, 1):
            raise ValueError('Invalid row encoding')
        mode = data[at]
        at += 1
        x = 0
        while x < width:
            if mode:
                if at >= len(data): raise ValueError('Missing run')
                run = data[at]
                at += 1
            else: run = 1
            if not run or x + run > width or at + 2 > len(data):
                raise ValueError('Invalid pixel run')
            color = data[at] | data[at + 1] << 8
            at += 2
            out.extend(RGB565[color] * run)
            x += run
    if at != len(data): raise ValueError('Trailing row data')
    return bytes(out)


def scene_fields(line):
    if not line.startswith('OK SCENE '): return None
    s = dict(p.split('=', 1) for p in line.split() if '=' in p)
    if s.get('K') == '0': return None
    s['key'] = int(s['K'], 16)
    for field in ('P', 'W', 'H', 'Y', 'MAX', 'N', 'BG', 'MC', 'AC', 'T'): s[field] = int(s[field])
    for field in ('B', 'HL', 'SB'): s[field] = tuple(map(int, s[field].split(',')))
    x, y, w, h = s['B']
    if ((s['W'], s['H']) not in ((240, 320), (320, 240)) or not s['key'] or
        min(x, y) < 0 or w < 60 or h < 40 or x+w > s['W'] or y+h > s['H'] or
        not 0 <= s['Y'] <= s['MAX'] or not 0 < s['MAX'] <= 8192 or
        s['N'] != s['MAX']+h or s['N'] > 8192 or not 0 <= s['BG'] <= 65535 or
        len(s['HL']) != 2 or len(s['SB']) != 4):
        raise ValueError('Invalid scroll scene geometry')
    s['identity'] = (s['P'], s['W'], s['H'], s['key'], s['B'], s['N'], s['BG'])
    return s


class Atlas:
    def __init__(self, state):
        self.identity = state['identity']
        self.key, self.width, self.height = state['key'], state['B'][2], state['N']
        self.image = Image.new('RGB', (self.width, self.height), tuple(RGB565[state['BG']]))
        self.rows = bytearray(self.height)
        self.count = 0
        self.highlight = None
        self.scrollbar = None

    @property
    def complete(self): return self.count == self.height

    def next_row(self, visible_y=0):
        # Visible content first, then finish the long image once for later scrolling.
        for start, end in ((visible_y, self.height), (0, visible_y)):
            for row in range(start, end):
                if not self.rows[row]: return row
        return None

    def validate_packet(self, header, data):
        fields = header.split()
        if len(fields) != 7 or fields[0] != 'RATL': raise ValueError('Invalid atlas header')
        key = int(fields[1], 16)
        width, y, rows, size, checksum = map(int, fields[2:])
        if (key != self.key or width != self.width or not 1 <= rows <= 4 or
            not 0 <= y < self.height or y+rows > self.height or not 0 < size <= 1056 or
            size != len(data) or sum(data) & 65535 != checksum):
            raise ValueError('Invalid atlas packet bounds/checksum')
        rgb = decode_rows(data, width, rows)
        return y,rows,rgb

    def packet(self, header, data):
        y,rows,rgb=self.validate_packet(header,data)
        self.image.paste(Image.frombytes('RGB', (self.width, rows), rgb), (0, y))
        for row in range(y, y+rows):
            if not self.rows[row]: self.rows[row] = 1; self.count += 1


class AtlasCache:
    def __init__(self, limit=24*1024*1024):
        self.entries = OrderedDict()
        self.limit = limit

    def get(self, state):
        key = state['identity']
        if key not in self.entries:
            needed = state['B'][2]*state['N']*6 # Reserve neutral + optional highlighted pixels.
            while self.entries and (sum(a.width*a.height*6 for a in self.entries.values())+needed > self.limit or len(self.entries)>=12):
                self.entries.popitem(last=False)
            self.entries[key] = Atlas(state)
        self.entries.move_to_end(key)
        return self.entries[key]


class ScrollScene:
    """UI-thread compositor; wheel animation never waits for serial acknowledgements."""
    def __init__(self):
        self.state = self.atlas = self.base = None
        self.y = 0.0
        self.pending = self.animation = None
        self.sent_at = self.received_at = 0

    def clear(self):
        self.state = self.atlas = self.base = None
        self.pending = self.animation = None

    def accept(self, state, atlas, base, now=None):
        now = time.monotonic() if now is None else now
        changed = self.state is None or self.state['identity'] != state['identity']
        self.state, self.atlas, self.base = state, atlas, base
        bx,by,bw,bh=state['SB']
        if atlas.scrollbar is None and bw>0 and bh>0:
            atlas.scrollbar=base.crop((bx,by,bx+bw,by+bh))
        if changed:
            self.y = state['Y']; self.pending = self.animation = None
        elif self.pending is not None:
            if state['Y'] == self.pending and self.animation is None: self.pending = None
            elif now-self.sent_at > 1.2:
                self.pending = self.animation = None; self.y = state['Y']
        elif abs(self.y-state['Y']) > 0.5:
            # Interpolate physical touch samples too, without echoing positions to the board.
            self.animation = (self.y, state['Y'], now, min(.08, max(.02, now-self.received_at)), False)
        self.received_at = now

    def contains(self, point):
        if self.state is None or point is None: return False
        x, y, w, h = self.state['B']
        return x <= point[0] < x+w and y <= point[1] < y+h

    def wheel(self, delta, now=None):
        now = time.monotonic() if now is None else now
        target = self.animation[1] if self.animation and self.animation[4] else self.y
        target = max(0, min(self.state['MAX'], target-delta/120*92))
        self.animation = (self.y, target, now, .18, True)
        self.pending = round(target)
        self.sent_at = now

    def step(self, enqueue, now=None):
        if self.animation is None: return False
        now = time.monotonic() if now is None else now
        start, target, when, duration, send = self.animation
        progress = min(1, max(0, (now-when)/duration))
        self.y = start+(target-start)*(1-(1-progress)**3 if send else progress)
        if send and (progress == 1 or now-self.sent_at >= .06):
            self.pending = round(self.y)
            enqueue(f'R SCENE POS {self.state["key"]:08X} {self.pending}', move=True)
            self.sent_at = now
        if progress == 1: self.animation = None
        return True

    def render(self):
        if self.state is None or self.base is None: return None
        s = self.state
        x, y, w, h = s['B']
        offset = max(0, min(s['MAX'], round(self.y)))
        body = self.atlas.image.crop((0, offset, w, offset+h))
        hy, hh = s['HL']
        if hh > 0 and hy < offset+h and hy+hh > offset:
            # The atlas is neutral text. Recolor only the current lyric's coverage,
            # preserving firmware line wrapping and antialiased glyph shapes.
            lo, hi = max(0, hy-offset), min(h, hy+hh-offset)
            if self.atlas.highlight is None:
                self.atlas.highlight = recolor_text(self.atlas.image, s['BG'], s['MC'], s['AC'])
            colored = self.atlas.highlight.crop((0, offset+lo, w, offset+hi))
            body.paste(colored, (0, lo))
        image = self.base.copy()
        image.paste(body, (x, y))
        # Scrollbars are chrome, not part of the long content image.
        bx,top,bw,length=s['SB']
        if s['MAX'] > 0 and bw>0 and length>0:
            top+=round(max(0,h-12-length)*(offset-s['Y'])/s['MAX'])
            if self.atlas.scrollbar is not None:
                bar=self.atlas.scrollbar
                # Keep the actual firmware's rounded caps and blended RGB565 colors.
                cap=min(bw,length//2,bar.height//2)
                image.paste(bar.crop((0,0,bar.width,cap)).resize((bw,cap)),(bx,top))
                if length>2*cap:
                    image.paste(bar.crop((0,cap,bar.width,cap+1)).resize((bw,length-2*cap)),(bx,top+cap))
                if cap:image.paste(bar.crop((0,bar.height-cap,bar.width,bar.height)).resize((bw,cap)),(bx,top+length-cap))
        return image
