#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_ST7789.h>


Adafruit_ST7789 lcd(&SPI,42,41,40);
GFXcanvas16 page(284,76);
constexpr uint16_t ink=0;
uint16_t paper=0xA589;
constexpr int pinA=14,pinB=21,key=47;
int selected=0;
bool reading=false;
volatile int ticks=0;
volatile int previousAB;
portMUX_TYPE lockAB=portMUX_INITIALIZER_UNLOCKED;
DRAM_ATTR static const int8_t transitions[16]={0,-1,1,0,1,0,0,-1,-1,0,0,1,0,1,-1,0};
int ARDUINO_ISR_ATTR phase(){
  return digitalRead(pinA)*2+digitalRead(pinB);
}
void ARDUINO_ISR_ATTR turned(){
  portENTER_CRITICAL_ISR(&lockAB);
  int now=phase();
  ticks=ticks+transitions[4*previousAB+now];
  previousAB=now;
  portEXIT_CRITICAL_ISR(&lockAB);
}
void label(int x,int y,const char* s,uint16_t color=ink){
  page.setCursor(x,y);
  page.setTextColor(color);
  page.print(s);
}
#include <Wire.h>

bool readReg(uint8_t dev, uint16_t reg, uint8_t *out, size_t n) {
  Wire.beginTransmission(dev);
  Wire.write(uint8_t(reg >> 8));
  Wire.write(uint8_t(reg));
  if (Wire.endTransmission(false) || Wire.requestFrom(dev, n) != n) return false;
  return Wire.readBytes(out, n) == n;
}

#include <Preferences.h>
#include <U8g2_for_Adafruit_GFX.h>
U8G2_FOR_ADAFRUIT_GFX font;
Preferences prefs;
int ledLevel=60, screenLevel=100, menu=0, scrollLine=0;
bool editing=false,backlight=false;
String message, tagState="Checking";
bool note=false;
uint8_t buf[512];
bool readTag(int n){
  for(int i=0;i<n;i+=64)
    if(!readReg(0x53,i,buf+i,min(64,n-i))) return false;
  return true;
}
bool quiet(){
  uint8_t flags;
  return readReg(0x53,0x2002,&flags,1) && !(flags&4);
}
int countChars(const char* text){
  int n=0;
  for(;*text;++text)if((*text & 0xc0)!=0x80)++n;
  return n;
}
void boldGlyph(int x,int y,const String& ch){
  font.setCursor(x,y);font.print(ch);
  font.setCursor(x+1,y);font.print(ch);
}
String parseTag(String &s){
  if(buf[0]!=0xe1 && buf[0]!=0xe2) return "No NDEF";
  int p=buf[2]?4:8;
  while(p<300 && !buf[p]) ++p;
  if(buf[p++]!=3) return "No text";
  int len=buf[p++];
  if(len==255){len=buf[p]*256+buf[p+1];p+=2;}
  if(!len) return "Empty";
  if(len>260 || p+len>320) return "Too long";
  if(len<5 || buf[p]!=0xd1 || buf[p+1]!=1 || buf[p+2]+4!=len ||
      buf[p+3]!='T' || (buf[p+4]&128)) return "Use UTF8 Text";
  int offset=5+(buf[p+4]&63);
  if(offset>=len) return "Empty";
  for(int i=offset;i<len;i++) s+=char(buf[p+i]);
  if(countChars(s.c_str())>64){s="";return "Max 64 chars";}
  return "Text";
}
bool pollTag(){
  static uint32_t prev=0;
  static bool first=true;
  if(!first && millis()-prev<600) return false;
  prev=millis();
  String s;
  uint8_t f;
  if(!readReg(0x53,0x2002,&f,1)){
    if(tagState=="Offline") return false;
    tagState="Offline";first=false;return menu==3;
  }
  if(f&4 || !readTag(320) || !quiet()) return false;
  String state=parseTag(s);
  if(!first && state==tagState && message==s) return false;
  Serial.printf("NFC %s bytes=%u CC=%02X%02X%02X%02X\n",state.c_str(),s.length(),buf[0],buf[1],buf[2],buf[3]);
  if(s.length() && s!=message){
    note=menu!=3;
    scrollLine=0;
  }
  if(!s.length()) note=false;
  message=s; tagState=state;first=false;
  return true;
}
void applyScreen(){
  if(backlight) ledcWrite(20,screenLevel*255/100);
  int k=65+screenLevel*35/100;
  paper=lcd.color565(164*k/100,176*k/100,74*k/100);
}
void panel(){
  page.fillScreen(paper);
  page.fillRect(0,0,284,21,ink);
  const char* title[]={"","LED","LCD","NFC","BACK"};
  label(6,3,title[menu],paper);
  label(161,3,menu==3?(editing?"SCROLL":"TEXT"):(editing?"ADJUST":"SETTINGS"),paper);
  if(menu<3){
    int level=menu==1?ledLevel:screenLevel;
    char value[10];snprintf(value,sizeof(value),"%3d%%",level);
    label(5,29,value);
    for(int i=0;i<20;i++){
      if(i*5<level) page.fillRect(66+10*i,27,8,18,ink);
      else page.drawRect(66+10*i,27,8,18,ink);
    }
    label(6,54,editing?"CLICK TO SAVE":"CLICK TO ADJUST");
  }else if(menu==4) label(6,36,"RETURN TO INBOX");
  else if(!message.length()) label(6,36,tagState.c_str());
  else {
    font.setForegroundColor(ink);
    int line=0,x=5;
    for(int i=0;i<(int)message.length();){
      uint8_t b=message[i];
      int n=b<128?1:b<224?2:b<240?3:4;
      String ch=message.substring(i,i+n);i+=n;
      if(b=='\r') continue;
      if(b=='\n'){line++;x=5;continue;}
      if(n==4 || ch.length()!=n) ch="?";
      int width=font.getUTF8Width(ch.c_str());
      if(!width){ch="?";width=8;}
      if(x+width>279){line++;x=5;}
      if(line>=scrollLine && line<scrollLine+2){
        boldGlyph(x,42+23*(line-scrollLine),ch);
      }
      x+=width;
    }
    if(scrollLine>max(0,line-1)){scrollLine=max(0,line-1);panel();return;}
  }
  lcd.drawRGBBitmap(0,0,page.getBuffer(),284,76);
}

#include "cloud.h"
void drawPage(){
  if(menu){panel();return;}
  page.fillScreen(paper);
  page.fillRect(0,0,284,21,ink);
  int fresh=0;
  for(auto& m:inbox) if(m.id && m.fresh) fresh++;
  label(5,3,"RePager",paper);
  char current[6];clockText(current);
  label(110,3,current,paper);
  char info[64];
  snprintf(info,sizeof(info),"%s%02d",note?"NFC+":"NEW ",fresh);
  label(204,3,info,paper);
  if(!total){
    label(7,30,"INBOX EMPTY");label(180,30,names[linkState]);
    label(7,54,"HOLD FOR SETTINGS");
  }else{
    const Mail& m=inbox[order[selected]];
    time_t stamp=time_t(m.ts)+8*3600;
    struct tm t;gmtime_r(&stamp,&t);
    if(!reading){
      snprintf(info,sizeof(info),"%c %02d:%02d    %02d/%02d",m.fresh?'*':' ',t.tm_hour,t.tm_min,selected+1,total);
      label(6,27,info);label(206,27,names[linkState]);
    }else{
      snprintf(info,sizeof(info),"%02d/%02d %02d:%02d",t.tm_mon+1,t.tm_mday,t.tm_hour,t.tm_min);
      page.fillRect(0,0,284,21,ink);
      label(5,3,info,paper);
      label(216,3,current,paper);
    }
    font.setForegroundColor(ink);
    int row=0,x=5;
    String text=m.text;
    for(int i=0;i<(int)text.length();){
      uint8_t b=text[i];int n=b<128?1:b<224?2:b<240?3:4;
      String ch=text.substring(i,i+n);i+=n;
      int w=n==4?0:font.getUTF8Width(ch.c_str());
      if(n==4||!w){ch="?";w=8;}
      w=n==3?16:max(8,w+1);
      if(x+w>278){row++;x=5;}
      if(!reading && row)break;
      if(!reading || (row>=scrollLine && row<scrollLine+3)){
        boldGlyph(x,reading?36+18*(row-scrollLine):65,ch);
      }
      x+=w;
    }
    if(reading && scrollLine>max(0,row-2)){scrollLine=max(0,row-2);drawPage();return;}
  }
  lcd.drawRGBBitmap(0,0,page.getBuffer(),284,76);
}

constexpr int notifyPin=19; // TTL upload only; GPIO19 shares USB D-
bool pwmReady=false;
void updateLamp(uint32_t now){
  if(!pwmReady) return;
  static int previousCount=0, lastDuty=-1, lastMode=-1;
  static uint32_t start=0;
  int count=note?1:0;
  for(auto& m:inbox) if(m.id && m.fresh) count++;
  if(count>previousCount) start=now;
  previousCount=count;
  uint32_t elapsed=now-start;
  int mode=!count ? 0 : elapsed<900 ? 1 : 2;
  int duty=0;
  if(mode==1) duty=elapsed%300<140 ? 220 : 0;
  if(mode==2){
    int t=(elapsed-900)%2000;
    if(t>1000) t=2000-t;
    duty=(t*t*150+500000)/1000000;
  }
  duty=(menu==1 ? 255 : (mode==2 ? duty*255/150 : duty*255/220))*ledLevel/100;
  if(duty!=lastDuty){
    if(!ledcWrite(notifyPin,duty)){
      Serial.println("PWM write failed");
      pwmReady=false;
      return;
    }
    lastDuty=duty;
  }
  if(mode!=lastMode){
    Serial.printf("GPIO19 %s unread=%d\n",mode==1?"FLASH":mode==2?"BREATHE":"OFF",count);
    lastMode=mode;
  }
}

void setup(){

  Serial.begin(115200);
  pwmReady=ledcAttach(notifyPin,5000,8);
  if(!pwmReady) Serial.println("PWM attach failed");
  for(int p:{pinA,pinB,key}) pinMode(p,INPUT_PULLUP);
  SPI.begin(38,-1,39,42);
  lcd.init(76,284);
  lcd.setSPISpeed(10000000);
  lcd.setRotation(1);
  lcd.invertDisplay(false);
  prefs.begin("repager",false);
  ledLevel=constrain((int)prefs.getUChar("led",60),0,100);
  screenLevel=constrain((int)prefs.getUChar("lcd",100),10,100);
  backlight=ledcAttach(20,5000,8);
  applyScreen();
  Serial.printf("LED=%d LCD=%d PWM=%d\n",ledLevel,screenLevel,backlight);
  font.begin(page);
  font.setFont(u8g2_font_wqy16_t_gb2312);
  font.setFontMode(1);
  Wire.begin(1,2,100000);
  Wire.setTimeOut(25);
  pollTag();
  page.setTextSize(2);
  page.setTextWrap(false);
  startCloud();
  previousAB=phase();
  attachInterrupt(pinA,turned,CHANGE);
  attachInterrupt(pinB,turned,CHANGE);
  drawPage();
}
void loop(){
  static bool raw=false,down=false,held=false;
  static uint32_t changed=0,pressed=0;
  uint32_t now=millis();
  bool dirty=false;
  bool sample=!digitalRead(key);
  if(raw!=sample){raw=sample; changed=now;}
  if(raw!=down && now-changed>=25){
    down=raw;
    if(down){pressed=now;held=false;}
    else if(!held){
      if(menu==3 && !editing){editing=true;scrollLine=0;} else if(menu==4 || menu==3){ menu=0;editing=false; }
      else if(menu){
        if(editing) prefs.putUChar(menu==1?"led":"lcd",menu==1?ledLevel:screenLevel);
        editing=!editing;
      }else{
        reading=total && !reading; scrollLine=0;
        if(reading) markRead();
      }
      dirty=true;
    }
  }
  if(down && !held && now-pressed>=650){
    held=true;
    if(reading){reading=false;scrollLine=0;}
    else if(menu){
      if(editing && menu<3){
        ledLevel=prefs.getUChar("led",60);
        screenLevel=prefs.getUChar("lcd",100);
        applyScreen();
      }
      menu=0;editing=false;
    }else{
      menu=note?3:1;
      if(menu==3){note=false;scrollLine=0;}
    }
    dirty=true;
  }
  portENTER_CRITICAL(&lockAB);
  int steps=ticks/4;
  ticks=ticks-steps*4;
  portEXIT_CRITICAL(&lockAB);
  if(steps && !down){
    if(menu && !editing){
      menu=1+((menu-1+steps)%4+4)%4;
      if(menu==3){note=false;scrollLine=0;}
    }else if(menu==3) scrollLine=max(0,scrollLine+steps);
    else if(menu==1) ledLevel=constrain(ledLevel+5*steps,0,100);
    else if(menu==2){
      screenLevel=constrain(screenLevel+5*steps,10,100);
      applyScreen();
    }else if(reading) scrollLine=max(0,scrollLine+steps);
    else if(total) selected=((selected+steps)%total+total)%total;
    if(reading) markRead();
    dirty=true;
  }
  networkLoop(dirty);
  if(pollTag()) dirty=true;
  if(dirty) drawPage();
  updateLamp(millis());
  delay(2);
}
