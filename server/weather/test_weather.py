from weather import *
db=sqlite3.connect(':memory:')
db.execute('CREATE TABLE queue(id INTEGER PRIMARY KEY AUTOINCREMENT,ts INTEGER,body TEXT)')
db.execute("INSERT INTO queue(ts,body) VALUES(1,'personal')")
db.commit()
assert enqueue(db,'2026-12-22','weather1')==2
assert enqueue(db,'2026-12-22','weather2')==None
assert enqueue(db,'2026-12-23','weather3')==3
assert list(db.execute('SELECT body FROM queue'))==[('personal',),('weather3',)]
print('dedup/replace/preserve OK')
