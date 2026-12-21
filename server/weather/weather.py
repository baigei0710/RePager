#!/usr/bin/python3
"""Daily forecast. Data by Open-Meteo (https://open-meteo.com/, CC BY 4.0), translated and rounded."""
import datetime as dt
import json, math, sqlite3, sys, time
from urllib.parse import urlencode
from urllib.request import urlopen,Request
from pathlib import Path
tz=dt.timezone(dt.timedelta(hours=8))
codes={0:'晴',1:'晴间多云',2:'多云',3:'阴',45:'雾',48:'雾凇',51:'毛毛雨',53:'毛毛雨',55:'毛毛雨',56:'冻毛毛雨',57:'冻毛毛雨',61:'小雨',63:'中雨',65:'大雨',66:'冻雨',67:'冻雨',71:'小雪',73:'中雪',75:'大雪',77:'雪粒',80:'阵雨',81:'阵雨',82:'强阵雨',85:'阵雪',86:'强阵雪',95:'雷雨',96:'雷雨伴冰雹',99:'雷雨伴冰雹'}
def forecast(cfg,day):
    fields='weather_code,temperature_2m_min,temperature_2m_max,precipitation_probability_max'
    url='https://api.open-meteo.com/v1/forecast?'+urlencode(dict(latitude=cfg['lat'],longitude=cfg['lon'],timezone='Asia/Shanghai',daily=fields,forecast_days=2))
    with urlopen(Request(url,headers={'User-Agent':'RePager/1.0'}),timeout=18) as res:
        daily=json.load(res)['daily']
    index=daily['time'].index(day.isoformat())
    code,lo,hi,rain=[daily[f][index] for f in fields.split(',')]
    if not (-90<=lo<=hi<=65):raise ValueError('temperature')
    msg=f"{cfg['name']} {day:%m/%d} {codes[code]} {lo:.0f}~{hi:.0f}度"
    if rain is not None and 0<=rain<=100:msg+=f" 最高降水概率{rain:.0f}%"
    msg+=' Open-Meteo'
    if len(msg)>64:raise ValueError('length')
    return msg
def enqueue(db,day,msg):
    with db:
        db.execute('BEGIN IMMEDIATE')
        db.execute('CREATE TABLE IF NOT EXISTS weather(day TEXT PRIMARY KEY,mid INTEGER UNIQUE)')
        if db.execute('SELECT 1 FROM weather WHERE day=?',(day,)).fetchone():return None
        db.execute('DELETE FROM queue WHERE id IN (SELECT mid FROM weather WHERE day<?)',(day,))
        mid=db.execute('INSERT INTO queue(ts,body) VALUES(?,?)',(int(time.time()),msg)).lastrowid
        db.execute('INSERT INTO weather VALUES(?,?)',(day,mid))
        return mid
if __name__=='__main__':
    cfg=json.loads(Path(__file__).with_name('weather.json').read_text())
    now=dt.datetime.now(tz)
    day=now.date()+dt.timedelta(days=cfg.get('offset',0))
    preview='--preview' in sys.argv
    db=sqlite3.connect('file:/var/lib/repager/queue.db?mode=rw',uri=True,timeout=8)
    if not preview:
        if now.strftime('%H:%M')<cfg['at']:sys.exit(0)
        db.execute('CREATE TABLE IF NOT EXISTS weather(day TEXT PRIMARY KEY,mid INTEGER UNIQUE)')
        if db.execute('SELECT 1 FROM weather WHERE day=?',(day.isoformat(),)).fetchone():sys.exit(0)
    msg=forecast(cfg,day)
    if preview:
        print(msg)
        sys.exit(0)
    if dt.datetime.now(tz).date()!=now.date():sys.exit(0)
    print('Weather',day,'id',enqueue(db,day.isoformat(),msg))
