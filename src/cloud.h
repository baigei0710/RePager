#pragma once
#include <WiFi.h>
#include <NetworkClientSecure.h>
#include <HTTPClient.h>
#include "root_ca.h"
#if __has_include("config.h")
#include "config.h"
#else
#include "config.example.h"
#endif
#include <esp_sntp.h>
struct LegacyMail {uint32_t id,ts; char text[241]; bool fresh;};
struct Mail {uint32_t id,ts; char text[257]; bool fresh;};
static volatile bool clockSet=false;
static void synced(struct timeval*){clockSet=true;}
static void clockText(char* out){
  if(!clockSet){strcpy(out,"--:--");return;}
  time_t now=time(nullptr)+28800;
  struct tm t;gmtime_r(&now,&t);
  strftime(out,6,"%H:%M",&t);
}
static void checkServerClock(HTTPClient& h){
  time_t remote=strtoll(h.header("X-RePager-Time").c_str(),nullptr,10);
  if(remote<1700000000)return;
  long long delta=remote-time(nullptr);
  if(!clockSet || llabs(delta)>2){
    timeval tv={remote,0};settimeofday(&tv,nullptr);clockSet=true;
  }
  char label[6];clockText(label);
  Serial.printf("CLOCK local=%lld server=%lld Beijing=%s\n",(long long)time(nullptr),(long long)remote,label);
}
constexpr int slots=12;
Mail inbox[slots]={};
int total=0;
QueueHandle_t incoming,results;
enum Link {SETUP,JOINING,SYNCING,ONLINE,ERROR_NET,FULL};
volatile Link linkState=SETUP;
const char* names[]={"SETUP","WIFI","SYNC","OK","RETRY","FULL"};
String storage(int i){return "mail"+String(i);}
int order[slots];
void sortMail(){
  total=0;
  for(int i=0;i<slots;i++) if(inbox[i].id){
    int j=total++;
    while(j && inbox[order[j-1]].id<inbox[i].id){order[j]=order[j-1];--j;}
    order[j]=i;
  }
}
void restoreMail(){
  for(int i=0;i<slots;i++){
    auto k=storage(i);
    if(prefs.getBytesLength(k.c_str())==sizeof(Mail)) prefs.getBytes(k.c_str(),&inbox[i],sizeof(Mail));
    else if(prefs.getBytesLength(k.c_str())==sizeof(LegacyMail)){
      LegacyMail m={};
      if(prefs.getBytes(k.c_str(),&m,sizeof(m))==sizeof(m)){
        inbox[i].id=m.id;inbox[i].ts=m.ts;inbox[i].fresh=m.fresh;
        memcpy(inbox[i].text,m.text,sizeof(m.text));
      }
    }
  }
  sortMail();
  Serial.printf("Local inbox=%d\n",total);
}
bool saveMail(int slot,const Mail& m){
  if(prefs.putBytes(storage(slot).c_str(),&m,sizeof(m))!=sizeof(m)) return false;
  inbox[slot]=m;
  return true;
}
void markRead(){
  if(!total) return;
  int i=order[selected];
  Mail m=inbox[i];
  if(m.fresh){m.fresh=false;saveMail(i,m);}
}
bool acceptMail(const Mail &m,bool &dirty){
  int slot=-1;
  for(int i=0;i<slots;i++){
    if(inbox[i].id==m.id) return true;
    if(!inbox[i].id) slot=i;
  }
  if(slot<0) for(int j=total-1;j>=0;j--){
    int i=order[j];
    if(!inbox[i].fresh && !(reading && j==selected)){slot=i;break;}
  }
  if(slot<0 || !saveMail(slot,m)) return false;
  int old=total?order[selected]:-1;
  sortMail();
  if(reading){for(int j=0;j<total;j++) if(order[j]==old) selected=j;}
  else selected=0;
  dirty=true;
  Serial.printf("Stored id=%lu bytes=%u count=%d\n",(unsigned long)m.id,strlen(m.text),total);
  return true;
}
static void fetchTask(void*){
  Preferences cfg;
  cfg.begin("repager",true);
  String ssid=cfg.getString("ssid",""),pass=cfg.getString("pass",""),auth="Bearer "+cfg.getString("token","");
  time_t floorTime=cfg.getUInt("epoch",0);
  cfg.end();
  if(!ssid.length() || auth.length()!=71){linkState=SETUP;vTaskDelete(nullptr);return;}
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(ssid.c_str(),pass.c_str());
  bool started=false;
  for(;;){
    if(!WiFi.isConnected()){
      linkState=JOINING;
      for(int j=0;j<40 && !WiFi.isConnected();j++) delay(500);
      if(!WiFi.isConnected()){Serial.println("WiFi retry");WiFi.reconnect();continue;}
    }
    if(!started){
      Serial.printf("WiFi connected RSSI=%d\n",int(WiFi.RSSI()));
      linkState=SYNCING;
      if(time(nullptr)<floorTime){timeval tv={floorTime,0};settimeofday(&tv,nullptr);}
      sntp_set_time_sync_notification_cb(synced);
      configTime(0,0,"ntp.tencent.com","ntp.aliyun.com","pool.ntp.org");
      started=true;
    }
    bool success=false,full=false;
    int waitMs=12000;
    {
      NetworkClientSecure tls;
      tls.setCACert(rootCA);
      tls.setHandshakeTimeout(10);
      HTTPClient h;
      h.setConnectTimeout(9000);h.setTimeout(6000);
      String base="https://" REPAGER_HOST "/repager/v1/";
      if(h.begin(tls,base+"next")){
        h.addHeader("Authorization",auth);
        const char* fields[]={"X-RePager-Time"};
        h.collectHeaders(fields,1);
        int code=h.GET();
        if(code==200 || code==204)checkServerClock(h);
        if(code==204){success=true;waitMs=15000;}
        else if(code==200 && h.getSize()>0 && h.getSize()<=290){
          String data=h.getString();
          int a=data.indexOf('\t'),b=data.indexOf('\t',a+1);
          if(a>0 && b>a && data.length()==h.getSize() && data.length()>b+1 && data.length()<=b+257){
            Mail m={};
            m.id=strtoul(data.c_str(),nullptr,10);
            m.ts=strtoul(data.c_str()+a+1,nullptr,10);
            m.fresh=true;
            data.substring(b+1).toCharArray(m.text,sizeof(m.text));
            if(m.id && countChars(m.text)<=64 && xQueueSend(incoming,&m,portMAX_DELAY)){
              bool saved=false;
              xQueueReceive(results,&saved,portMAX_DELAY);
              if(saved){
                h.end();
                if(h.begin(tls,base+"ack/"+String(m.id))){
                  h.addHeader("Authorization",auth);
                  int ack=h.POST("");
                  Serial.printf("ACK id=%lu HTTP=%d\n",(unsigned long)m.id,ack);
                  success=ack==204;
                  if(success)waitMs=400;
                }
              }else full=true;
            }
          }
        }else Serial.printf("Mailbox HTTP=%d\n",code);
        h.end();
      }
    }
    Link next=full?FULL:success?ONLINE:ERROR_NET;
    if(next!=linkState) Serial.printf("Cloud %s\n",names[next]);
    linkState=next;
    delay(waitMs);
  }
}
void startCloud(){
  incoming=xQueueCreate(1,sizeof(Mail));
  results=xQueueCreate(1,sizeof(bool));
  restoreMail();
  if(!prefs.isKey("token")){Serial.println("Awaiting setup");return;}
  xTaskCreate(fetchTask,"mail",16384,nullptr,1,nullptr);
}
void networkLoop(bool &dirty){
  static String line;
  static Link last=SETUP;
  static time_t lastMinute=-1;
  time_t minute=clockSet?time(nullptr)/60:0;
  if(lastMinute!=minute){lastMinute=minute;if(!reading && !menu)dirty=true;}
  while(Serial.available()){
    char ch=Serial.read();
    if(ch=='\n'){
      if(line.startsWith("CONFIG\t")){
        int a=line.indexOf('\t',7),b=line.indexOf('\t',a+1),c=line.indexOf('\t',b+1);
        if(a>7 && b>a && c-b==65 && c>0 && line.length()>c+9){
          bool ok=prefs.putString("ssid",line.substring(7,a)) &&
            prefs.putString("pass",line.substring(a+1,b)) &&
            prefs.putUInt("epoch",strtoul(line.c_str()+c+1,nullptr,10)) &&
            prefs.putString("token",line.substring(b+1,c));
          Serial.println(ok?"CONFIG SAVED":"CONFIG FAILED");
          if(ok){delay(250);ESP.restart();}
        }
      }
      if(line=="CLOCK"){
        char stamp[6];clockText(stamp);
        Serial.printf("TIME %lld Beijing=%s count=%d newestChars=%d\n",(long long)time(nullptr),stamp,total,total?countChars(inbox[order[0]].text):0);
      }
      if(line=="STATUS") Serial.printf("State=%s inbox=%d newest=%lu\n",names[linkState],total,total?(unsigned long)inbox[order[0]].id:0UL);
      line="";
    }else if(ch!='\r' && line.length()<220)line+=ch;
  }
  Mail m;
  if(xQueueReceive(incoming,&m,0)){
    bool ok=acceptMail(m,dirty);
    xQueueSend(results,&ok,portMAX_DELAY);
  }
  if(last!=linkState){last=linkState;dirty=true;}
}
