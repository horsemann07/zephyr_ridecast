#!/usr/bin/env python3
"""Local test server: no firmware needed. Use only on a trusted development LAN."""
import argparse
import socketserver
import time

BOUNDS = ((-900000000,900000000),(-1800000000,1800000000),(0,10000),(0,35999),(0,100000),(0,3000))
def valid(data):
    try:
        tag,*values = data.decode('ascii').rstrip('\r\n').split(',')
        return tag == 'LOC1' and len(values)==6 and all(lo<=int(v)<=hi for v,(lo,hi) in zip(values,BOUNDS))
    except (ValueError,UnicodeError):
        return False

class Handler(socketserver.StreamRequestHandler):
    def handle(self):
        print('Connected:', self.client_address,flush=True)
        while True:
            data=self.rfile.readline(256)
            if not data: return
            print(data.decode('ascii',errors='replace').rstrip(),flush=True)
            if not valid(data): self.wfile.write(b'ERR\n'); continue
            if args.mode=='eof': return
            if args.mode=='timeout': time.sleep(4); return
            self.wfile.write(b'OK\n' if args.mode=='ok' else b'ERR\n')

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--host',default='0.0.0.0'); parser.add_argument('--port',type=int,default=4242)
    parser.add_argument('--mode',choices=['ok','eof','timeout','bad-ack'],default='ok'); args=parser.parse_args()
    class Server(socketserver.ThreadingTCPServer):
        allow_reuse_address=True
        daemon_threads=True
    with Server((args.host,args.port),Handler) as server:
        print(f'Listening on {args.host}:{args.port}, mode={args.mode}',flush=True)
        try: server.serve_forever()
        except KeyboardInterrupt: pass
