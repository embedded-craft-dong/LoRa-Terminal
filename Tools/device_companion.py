# @learning ZH: device_companion 工程工具，在电脑运行。
# EN: Project tool: device_companion, executed on the host.
"""Bounded USB CDC companion. All default outputs remain in this project.
Install pyserial, then: python Tools/device_companion.py --port COM5 command STATUS
"""
from pathlib import Path
import argparse, hashlib, hmac, json, os, time, zlib
from http.server import BaseHTTPRequestHandler, HTTPServer
ROOT=Path(__file__).resolve().parents[1]
# ZH: 类 Device；所属工具 device_companion。
# EN: Device
class Device:
    # ZH: 函数 __init__；所属工具 device_companion。
    # EN: init
    def __init__(self, port):
        import serial
        self.port=serial.Serial(port,115200,timeout=.2,write_timeout=2)
        self.port.write(b'\n');time.sleep(.1);self.port.reset_input_buffer()
    # ZH: 函数 command；所属工具 device_companion。
    # EN: command
    def command(self, text):
        data=text.encode('utf8')
        if not data or len(data)>223 or any(c<32 or c==127 for c in data):
            raise ValueError('Command must be one line, 1..223 UTF-8 bytes')
        self.port.write(data+b'\n')
        deadline=time.monotonic()+8;reply=bytearray()
        while time.monotonic()<deadline:
            reply.extend(self.port.read(1))
            if len(reply)>512:raise RuntimeError('Oversized device reply')
            if reply.endswith(b'\n'):return reply.decode('utf8').strip()
        raise TimeoutError('No reply; operation outcome is unknown. Check device before retrying.')
    # ZH: 函数 require；所属工具 device_companion。
    # EN: require
    def require(self, text):
        reply=self.command(text)
        if reply.startswith('ERR'):raise RuntimeError(reply)
        return reply
    # ZH: 函数 upload；所属工具 device_companion。
    # EN: upload
    def upload(self,path):
        data=path.read_bytes();name=path.name
        if not 1<=len(data)<=2*1024*1024:raise ValueError('File size must be 1..2 MiB')
        if len(name)>47 or '..' in name or any(c not in 'abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-. ' for c in name) or ' ' in name:
            raise ValueError('Use an ASCII file name (letters/numbers/underscore/hyphen/dot)')
        self.require(f'file begin {name} {len(data)} {zlib.crc32(data):08x}')
        for pos in range(0,len(data),80):
            chunk=data[pos:pos+80];reply=self.require(f'file chunk {pos} {chunk.hex()}')
            if reply!=f'OK {pos+len(chunk)}':raise RuntimeError(f'Unexpected offset reply: {reply}')
        reply=self.require('file end')
        if reply!='OK saved':raise RuntimeError(reply)
        print(f'Saved inbox/{name}: {len(data)} bytes, CRC32 verified by device')
    # ZH: 函数 download；所属工具 device_companion。
    # EN: download
    def download(self,name,out):
        data=bytearray();size=None
        while size is None or len(data)<size:
            reply=self.require(f'file read {name} {len(data)}');parts=reply.split(' ',3)
            if len(parts) not in (3,4) or parts[0]!='DATA':raise RuntimeError('Invalid DATA reply')
            new_size,offset=int(parts[1]),int(parts[2]);chunk=bytes.fromhex(parts[3] if len(parts)==4 else '')
            if not 0<=new_size<=2*1024*1024 or offset!=len(data) or (size is not None and size!=new_size):raise RuntimeError('File changed or invalid size/offset')
            size=new_size
            if not chunk and len(data)<size:raise RuntimeError('Unexpected EOF')
            if len(data)+len(chunk)>size:raise RuntimeError('Read exceeds advertised size')
            data.extend(chunk)
        out.parent.mkdir(parents=True,exist_ok=True)
        if out.exists():raise FileExistsError(out)
        out.write_bytes(data);print(f'Saved {out}: {len(data)} bytes; SHA256 {hashlib.sha256(data).hexdigest()}')
    # ZH: 函数 close；所属工具 device_companion。
    # EN: close
    def close(self):self.port.close()
# ZH: 函数 serve；所属工具 device_companion。
# EN: serve
def serve(device,host,port):
    token=os.environ.get('LORA_COMPANION_TOKEN','')
    if len(token)<24:raise ValueError('Set LORA_COMPANION_TOKEN to a random token of at least 24 characters')
    # ZH: 类 Handler；所属工具 device_companion。
    # EN: Handler
    class Handler(BaseHTTPRequestHandler):
        # ZH: 函数 setup；所属工具 device_companion。
        # EN: setup
        def setup(self):
            super().setup();self.connection.settimeout(5)
        # ZH: 函数 do_POST；所属工具 device_companion。
        # EN: do POST
        def do_POST(self):
            if self.path!='/notify' or not hmac.compare_digest(self.headers.get('Authorization',''),'Bearer '+token):
                self.send_error(401);return
            try:
                length=int(self.headers.get('Content-Length','0'))
                if not 1<=length<=1024:raise ValueError('Invalid body length')
                body=json.loads(self.rfile.read(length).decode('utf8'))
                text=body['text'];kind=body.get('kind','notify')
                if kind not in ('notify','task','pc') or not isinstance(text,str) or not text:raise ValueError('Invalid notification')
                limit=81 if kind=='notify' else 79
                if len(text.encode('utf8'))>limit:raise ValueError(f'Text limit: {limit} UTF-8 bytes')
                reply=device.require(('task add ' if kind=='task' else kind+' ')+text)
                content=json.dumps({'reply':reply}).encode()
                self.send_response(200);self.send_header('Content-Type','application/json');self.send_header('Content-Length',str(len(content)));self.end_headers();self.wfile.write(content)
            except (ValueError,KeyError,TypeError,RuntimeError,TimeoutError):self.send_error(400,'Notification rejected or device unavailable')
        # ZH: 函数 log_message；所属工具 device_companion。
        # EN: log message
        def log_message(self,format,*args):pass # Do not log notification text/tokens.
    print(f'Companion listening at {host}:{port}/notify; Ctrl+C stops it')
    HTTPServer((host,port),Handler).serve_forever()
# ZH: 函数 main；所属工具 device_companion。
# EN: main
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--port',required=True);sub=p.add_subparsers(dest='action',required=True)
    c=sub.add_parser('command');c.add_argument('text')
    c=sub.add_parser('upload');c.add_argument('path',type=Path)
    c=sub.add_parser('download');c.add_argument('name');c.add_argument('--output',type=Path)
    c=sub.add_parser('serve');c.add_argument('--host',default='127.0.0.1');c.add_argument('--listen',type=int,default=8765)
    args=p.parse_args();device=Device(args.port)
    try:
        if args.action=='command':print(device.command(args.text))
        elif args.action=='upload':device.upload(args.path)
        elif args.action=='download':device.download(args.name,args.output or ROOT/'Build/Downloads'/Path(args.name).name)
        else:serve(device,args.host,args.listen)
    finally:device.close()
if __name__=='__main__':main()
