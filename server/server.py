#!/usr/bin/python3
import sys,sqlite3,secrets,time,re
from http.server import BaseHTTPRequestHandler,HTTPServer
from pathlib import Path
root=Path('/var/lib/repager')
db=sqlite3.connect(root/'queue.db',timeout=5)
db.execute('CREATE TABLE IF NOT EXISTS queue(id INTEGER PRIMARY KEY AUTOINCREMENT,ts INTEGER NOT NULL,body TEXT NOT NULL)')
db.execute('CREATE TABLE IF NOT EXISTS receipts(id INTEGER PRIMARY KEY,ts INTEGER NOT NULL)')
def head():
    return db.execute('SELECT id,ts,body FROM queue ORDER BY id LIMIT 1').fetchone()
class API(BaseHTTPRequestHandler):
    def log_message(self,*args): pass
    def reply(self,status,data=b''):
        self.send_response(status)
        self.send_header('X-RePager-Time',str(int(time.time())))
        self.send_header('Content-Type','text/plain; charset=utf-8')
        self.send_header('Cache-Control','no-store')
        self.send_header('Content-Length',str(len(data)))
        self.end_headers()
        self.wfile.write(data)
    def authorized(self):
        return secrets.compare_digest(self.headers.get('Authorization','').encode(),token)
    def do_GET(self):
        if not self.authorized():return self.reply(401)
        if self.path!='/repager/v1/next':return self.reply(404)
        row=head()
        if not row:return self.reply(204)
        i,ts,text=row
        self.reply(200,f'{i}\t{ts}\t{text}'.encode())
    def do_POST(self):
        if not self.authorized():return self.reply(401)
        m=re.fullmatch(r'/repager/v1/ack/([1-9][0-9]{0,9})',self.path)
        if not m:return self.reply(404)
        i=int(m[1])
        with db:
            db.execute('BEGIN IMMEDIATE')
            row=head()
            if row and row[0]==i:
                db.execute('DELETE FROM queue WHERE id=?',(i,))
                db.execute('INSERT INTO receipts VALUES(?,?)',(i,int(time.time())))
                db.execute('DELETE FROM receipts WHERE id<=?',(i-500,))
                print('Delivered',i,flush=True)
            elif not db.execute('SELECT 1 FROM receipts WHERE id=?',(i,)).fetchone():
                return self.reply(409)
        self.reply(204)
cmd=sys.argv[1]
if cmd=='serve':
    token=b'Bearer '+(root/'device.key').read_bytes().strip()
    assert len(token)>50
    HTTPServer(('127.0.0.1',18764),API).serve_forever()
elif cmd=='send':
    text=sys.stdin.buffer.read(512).decode().strip()
    if not text or len(text)>64 or any(ord(c)<32 for c in text):
        sys.exit('Use a single line of 1-64 characters.')
    with db:
        i=db.execute('INSERT INTO queue(ts,body) VALUES(?,?)',(int(time.time()),text)).lastrowid
    print('Queued',i)
elif cmd=='status':
    print('Pending:',db.execute('SELECT count(*) FROM queue').fetchone()[0])
    print('Oldest ID:',(head() or [None])[0])
    print('Last ACK:',db.execute("SELECT id,datetime(ts,'unixepoch') FROM receipts ORDER BY id DESC LIMIT 1").fetchone())
else:sys.exit('serve | send | status')
