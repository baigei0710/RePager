import getpass,sys,time,serial,subprocess
if len(sys.argv)<3 or sys.argv[1] not in ('setup','reset','status') or (sys.argv[1]=='setup' and len(sys.argv)!=4):
    sys.exit('Usage: provision.py setup PORT SSID | reset PORT | status PORT')
s=serial.Serial(port=None,baudrate=115200,timeout=.4)
s.dtr=s.rts=False
s.port=sys.argv[2]
s.open()
time.sleep(2)
def monitor(seconds):
    end=time.time()+seconds
    while time.time()<end:
        raw=s.readline().decode('utf8','ignore').strip()
        if raw.startswith(('Local inbox','State=','Cloud ','Mailbox ','WiFi ','Awaiting','CONFIG ','Stored ','ACK ','GPIO19','E (','Guru','rst:')):
            print(raw,flush=True)
        if raw.startswith('Cloud OK') or raw.startswith('State=OK'):break
mode=sys.argv[1]
if mode=='setup':
    token=subprocess.check_output(['ssh','-o','BatchMode=yes','repager-host','sudo -n cat /var/lib/repager/device.key']).strip().decode('ascii')
    assert len(token)==64
    pw=getpass.getpass('Hotspot: ')
    if not 8<=len(pw.encode())<=63 or not 1<=len(sys.argv[3].encode())<=32 or '\t' in pw+sys.argv[3]:
        sys.exit('Check SSID and Wi-Fi password lengths and remove tabs.')
    s.write(('CONFIG\t'+sys.argv[3]+'\t'+pw+'\t'+token+'\t'+str(int(time.time()))+'\n').encode())
    monitor(42)
elif mode=='reset':
    s.rts=True;time.sleep(.15);s.reset_input_buffer();s.rts=False
    monitor(38)
else:
    s.write(b'STATUS\n')
    monitor(5)
s.close()
