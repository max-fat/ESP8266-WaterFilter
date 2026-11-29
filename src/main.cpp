#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <ESP8266mDNS.h>
#include <DNSServer.h>
#include <LittleFS.h>
#include <ArduinoJson.h>
#include <Updater.h>
#include <time.h>
#include "web.h"
#include "calibration.h"
#include "network_policy.h"
#include "civil_time.h"

// NodeMCU: D5=GPIO14, D7=GPIO13, D3=GPIO0. ISR does no flash or heap work.
constexpr uint8_t DRINK=14, DIST=13, BUTTON=0;
volatile uint32_t ticks[2]={0,0};
void IRAM_ATTR drinkISR(){ ++ticks[0]; }
void IRAM_ATTR distISR(){ ++ticks[1]; }
ESP8266WebServer server(80); DNSServer dns;
struct Filter { String name; double limit, litres; time_t installed; } f[6];
const char* defaults[]={"Механическая очистка ПП-5M","Сорбционная очистка УГП-10","Механическая очистка ПП-1M","Обратноосмотическая мембрана VONTRON-75 ULP1812-75","Финишная очистка (уголь) УГА-ЛАЙН","Минерализация воды МИНЕРАЛ-ЛАЙН"};
const double defaultLimits[]={10000,4000,10000,12000,6000,6000};
String ssid, password, tz="CET-1CEST,M3.5.0,M10.5.0/3";
double ppl[2]={450,450}, adcScale=4.2; // ADC input 0..1 V, scale converts it to battery volts
uint32_t sleepMinutes=0, lastActivity=0, lastSave=0, lastPulse=0;
double pending[2]={0,0}, dayValue[2]={0,0};
String currentDay; uint32_t calibrationStart[2]={0,0}; bool calibrationActive[2]={false,false};
bool fsOK=false, dirty=false, apMode=false, updating=false, restoreMode=false;
String otaError; bool otaComplete=false; uint32_t bootId;
const char *FW_VERSION = "1.0.4";
NetworkPolicy networkPolicy;
uint32_t lastAPAttempt = 0; bool attemptedAP = false;
void cors(){server.sendHeader("Access-Control-Allow-Origin", "*");server.sendHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS");server.sendHeader("Access-Control-Allow-Headers", "Content-Type");server.sendHeader("Access-Control-Allow-Private-Network", "true");}

String dateOf(time_t t){ if(t<1700000000) return ""; struct tm tm; localtime_r(&t,&tm); char s[9]; strftime(s,sizeof(s),"%Y%m%d",&tm); return String(s); }
String dateTime(time_t t){ if(t<1700000000) return ""; struct tm tm; localtime_r(&t,&tm); char s[24]; strftime(s,sizeof(s),"%Y-%m-%d %H:%M:%S",&tm); return String(s); }
String dayPath(const String& day){return "/d"+day+".json";}
bool writeAtomic(const String& path, const String& data){
 if(!fsOK) return false; File file=LittleFS.open(path+".tmp","w"); if(!file) return false;
 size_t n=file.print(data); file.close(); if(n!=data.length()){LittleFS.remove(path+".tmp"); return false;}
 if(!LittleFS.rename(path+".tmp",path)){LittleFS.remove(path+".tmp");return false;} return true;
}
String readFile(const String& path){File x=LittleFS.open(path,"r"); if(!x)return ""; String s=x.readString();x.close();return s;}
void defaultsInit(){ for(int i=0;i<6;i++){f[i].name=defaults[i];f[i].limit=defaultLimits[i];f[i].litres=0;f[i].installed=0;} }
void stateJson(JsonDocument& d, bool secrets){
 d["version"]=1; d["ssid"]=ssid; if(secrets)d["password"]=password; d["tz"]=tz; d["ppl0"]=ppl[0];d["ppl1"]=ppl[1];d["adcScale"]=adcScale;d["sleepMinutes"]=sleepMinutes;
 d["pending0"]=pending[0];d["pending1"]=pending[1];d["currentDay"]=currentDay;d["day0"]=dayValue[0];d["day1"]=dayValue[1];
 JsonArray a=d.createNestedArray("filters");for(auto &x:f){JsonObject o=a.createNestedObject();o["name"]=x.name;o["limit"]=x.limit;o["litres"]=x.litres;o["installed"]=(uint32_t)x.installed;}
}
bool validName(const String& s){ // 60 Unicode code points, not bytes
 if(!s.length() || s.length()>240)return false; int n=0; for(size_t i=0;i<s.length();i++) if(((uint8_t)s[i]&0xC0)!=0x80) ++n; return n<=60;
}
bool loadState(const String& text){
 DynamicJsonDocument d(8192); if(deserializeJson(d,text))return false; if((int)(d["version"]|0)!=1 || !d["filters"].is<JsonArray>() || d["filters"].size()!=6)return false;
 double p0=d["ppl0"]|450.0,p1=d["ppl1"]|450.0, scale=d["adcScale"]|4.2;
 if(p0<=0||p0>1000000||p1<=0||p1>1000000||scale<=0||scale>100)return false;
 for(JsonObject o:d["filters"].as<JsonArray>()){String n=o["name"]|"";double l=o["limit"]|0.0,v=o["litres"]|0.0;if(!validName(n)||l<=0||l>1e9||v<0||v>1e9)return false;}
 ssid=String((const char*)(d["ssid"]|"")); password=String((const char*)(d["password"]|""));tz=String((const char*)(d["tz"]|"CET-1CEST,M3.5.0,M10.5.0/3"));ppl[0]=p0;ppl[1]=p1;adcScale=scale;sleepMinutes=d["sleepMinutes"]|0;
 pending[0]=d["pending0"]|0.0;pending[1]=d["pending1"]|0.0;currentDay=String((const char*)(d["currentDay"]|""));dayValue[0]=d["day0"]|0.0;dayValue[1]=d["day1"]|0.0;
 int i=0;for(JsonObject o:d["filters"].as<JsonArray>()){f[i].name=String((const char*)o["name"]);f[i].limit=o["limit"];f[i].litres=o["litres"];f[i].installed=(uint32_t)(o["installed"]|0);i++;}return true;
}
bool saveState(){DynamicJsonDocument d(8192);stateJson(d,true);String s;serializeJson(d,s); bool ok=writeAtomic("/state.json",s);if(ok){dirty=false;lastSave=millis();}return ok;}
bool saveDay(){if(currentDay.length()!=8)return true; DynamicJsonDocument d(256);d["date"]=currentDay;d["drink"]=dayValue[0];d["dist"]=dayValue[1];String s;serializeJson(d,s);return writeAtomic(dayPath(currentDay),s);}
void advanceDay(){String today=dateOf(time(nullptr));if(today.isEmpty())return;
 if(currentDay!=today){if(!currentDay.isEmpty()&&!saveDay())return; currentDay=today; dayValue[0]=dayValue[1]=0;String s=readFile(dayPath(today));DynamicJsonDocument d(256);if(!deserializeJson(d,s)){dayValue[0]=d["drink"]|0.0;dayValue[1]=d["dist"]|0.0;} dirty=true;}
 if(pending[0]||pending[1]){dayValue[0]+=pending[0];dayValue[1]+=pending[1];pending[0]=pending[1]=0;dirty=true;}
 for(auto &x:f)if(!x.installed){x.installed=time(nullptr);dirty=true;}
}
void reply(int code,const String& s){server.send(code,"application/json; charset=utf-8",s);}
void err(const char* s){DynamicJsonDocument d(256);d["error"]=s;String o;serializeJson(d,o);reply(400,o);}
bool parseBody(JsonDocument& d){return !deserializeJson(d,server.arg("plain"));}
void sendStatus(){advanceDay();DynamicJsonDocument d(8192);stateJson(d,false);time_t now=time(nullptr);d["fw"]=FW_VERSION;d["now"]=dateTime(now);d["epoch"]=(uint32_t)now;d["ip"]=WiFi.localIP().toString();d["ap"]=apMode;d["fsOK"]=fsOK;int raw=analogRead(A0);d["adcVoltage"]=raw/1023.0;d["batteryVoltage"]=raw/1023.0*adcScale;d["externalPower"]=raw/1023.0<1.0; // threshold defined as measured A0 voltage
 JsonArray cal=d.createNestedArray("calibration");noInterrupts();uint32_t c0=ticks[0],c1=ticks[1];interrupts();(void)c0;(void)c1;
 for(int i=0;i<2;i++){JsonObject o=cal.createNestedObject();o["active"]=calibrationActive[i];o["pulses"]=calibrationStart[i];}
 String s;serializeJson(d,s);reply(200,s);}
// Calibration counters count every pulse independently of normal consumption.
void collect(){noInterrupts();uint32_t c[2]={ticks[0],ticks[1]};ticks[0]=ticks[1]=0;interrupts();
 if(!c[0]&&!c[1])return;for(int i=0;i<2;i++)if(calibrationActive[i])calibrationStart[i]+=c[i];double x=c[0]/ppl[0],y=c[1]/ppl[1];for(int i=0;i<6;i++)f[i].litres+=x+(i<5?y:0);pending[0]+=x;pending[1]+=y;advanceDay();dirty=true;lastPulse=lastActivity=millis();}
void setupRoutes(){
 server.on("/",HTTP_GET,[]{lastActivity=millis();server.send_P(200,"text/html; charset=utf-8",WEB_PAGE);});
 server.on("/api/status",HTTP_GET,[]{sendStatus();});
 server.on("/api/ident",HTTP_OPTIONS,[]{cors();server.send(204);});
 server.on("/api/ident",HTTP_GET,[]{cors();DynamicJsonDocument d(256);d["app"]="waterfilter";d["name"]="WaterFilter";d["fw"]=FW_VERSION;d["ip"]=apMode?WiFi.softAPIP().toString():WiFi.localIP().toString();d["boot"]=bootId;String out;serializeJson(d,out);reply(200,out);});
 server.on("/update",HTTP_OPTIONS,[]{cors();server.send(204);});
 server.on("/api/days",HTTP_GET,[]{advanceDay();saveDay();server.setContentLength(CONTENT_LENGTH_UNKNOWN);server.send(200,"application/json; charset=utf-8","");server.sendContent("[");bool first=true;Dir dir=LittleFS.openDir("/");while(dir.next()){String n="/"+dir.fileName();if(n.length()==15 && n.startsWith("/d")&&n.endsWith(".json")){String v=readFile(n);if(v.length()){if(!first)server.sendContent(",");server.sendContent(v);first=false;}yield();}}server.sendContent("]");server.sendContent("");});
 server.on("/api/history",HTTP_GET,[]{File file=LittleFS.open("/history.jsonl","r");server.setContentLength(CONTENT_LENGTH_UNKNOWN);server.send(200,"application/json; charset=utf-8","");server.sendContent("[");bool first=true;while(file&&file.available()){String line=file.readStringUntil('\n');if(line.length()){if(!first)server.sendContent(",");server.sendContent(line);first=false;}yield();}server.sendContent("]");server.sendContent("");});
 server.on("/api/settings",HTTP_POST,[]{lastActivity=millis();DynamicJsonDocument d(8192);if(!parseBody(d))return err("Некорректный JSON");String newTz=d["tz"]|tz;double scale=d["adcScale"]|0.0;unsigned long sm=d["sleepMinutes"]|0;if(newTz.length()<1||newTz.length()>100||scale<=0||scale>100||sm>1440||!d["filters"].is<JsonArray>()||d["filters"].size()!=6)return err("Проверьте настройки");for(JsonObject o:d["filters"].as<JsonArray>()){String n=o["name"]|"";double l=o["limit"]|0.0;if(!validName(n)||l<=0||l>1e9)return err("Имя до 60 символов, ресурс больше нуля");}collect();tz=newTz;adcScale=scale;sleepMinutes=sm;int i=0;for(JsonObject o:d["filters"].as<JsonArray>()){f[i].name=String((const char*)o["name"]);f[i].limit=o["limit"];i++;}setenv("TZ",tz.c_str(),1);tzset();advanceDay();dirty=true;if(!saveState())return err("Ошибка сохранения");reply(200,"{\"ok\":true}");});
 server.on("/api/wifi",HTTP_POST,[]{lastActivity=millis();DynamicJsonDocument d(512);if(!parseBody(d))return err("Некорректный JSON");String s=d["ssid"]|"",p=d["password"]|"";if(s.length()<1||s.length()>32||p.length()>63)return err("Проверьте SSID и пароль");ssid=s;password=p;dirty=true;if(!saveState())return err("Ошибка сохранения");reply(200,"{\"ok\":true}");delay(200);ESP.restart();});
 server.on("/api/timezone",HTTP_POST,[]{lastActivity=millis();DynamicJsonDocument d(256);if(!parseBody(d))return err("Некорректный JSON");String zone=d["tz"]|"";if(zone.length()<1||zone.length()>100)return err("Неверный часовой пояс");collect();tz=zone;setenv("TZ",tz.c_str(),1);tzset();advanceDay();dirty=true;if(!saveState())return err("Ошибка сохранения");reply(200,"{\"ok\":true}");});
 server.on("/api/time",HTTP_POST,[]{lastActivity=millis();DynamicJsonDocument d(256);if(!parseBody(d))return err("Некорректный JSON");time_t t;if(d["local"].is<const char*>()){if(!parseLocalTime(d["local"].as<const char*>(),t))return err("Неверная дата или время для выбранного пояса");}else{uint32_t epoch=d["epoch"]|0;if(epoch<1700000000)return err("Неверное время");t=(time_t)epoch;}collect();timeval tv={t,0};settimeofday(&tv,nullptr);advanceDay();dirty=true;if(!saveState())return err("Ошибка сохранения");reply(200,"{\"ok\":true}");});
 server.on("/api/replace",HTTP_POST,[]{lastActivity=millis();DynamicJsonDocument d(256);if(!parseBody(d))return err("Некорректный JSON");int i=d["index"]|-1;time_t now=time(nullptr);if(i<0||i>=6)return err("Неверная позиция");if(now<1700000000)return err("Сначала настройте время");collect(); DynamicJsonDocument h(1024);h["index"]=i;h["name"]=f[i].name;h["installed"]=(uint32_t)f[i].installed;h["removed"]=(uint32_t)now;h["litres"]=f[i].litres;h["limit"]=f[i].limit;String line;serializeJson(h,line);File file=LittleFS.open("/history.jsonl","a");if(!file)return err("Ошибка истории");size_t n=file.println(line);file.close();if(n<line.length())return err("Ошибка истории");f[i].litres=0;f[i].installed=now;dirty=true;if(!saveState())return err("Ошибка сохранения");reply(200,"{\"ok\":true}");});
 server.on("/api/calibration",HTTP_POST,[]{lastActivity=millis();DynamicJsonDocument d(256);if(!parseBody(d))return err("Некорректный JSON");int i=d["index"]|-1;String action=d["action"]|"";if(i<0||i>1)return err("Неверный датчик");collect();if(action=="start"){calibrationStart[i]=0;calibrationActive[i]=true;}else if(action=="finish"){if(!calibrationActive[i]||calibrationStart[i]<1||calibrationStart[i]>1000000)return err("Нет импульсов");ppl[i]=calibrationStart[i];calibrationActive[i]=false;dirty=true;if(!saveState())return err("Ошибка сохранения");}else if(action=="manual"){
  if(calibrationActive[i])return err("Сначала завершите или отмените калибровку наливом");
  double value;
  if(!parseManualCoefficient(d["value"],value))return err("Введите число от 0,001 до 1 000 000 имп./л");
  double previous=ppl[i];ppl[i]=value;dirty=true;
  if(!saveState()){ppl[i]=previous;dirty=true;return err("Ошибка сохранения");}
 }else if(action=="cancel")calibrationActive[i]=false;else return err("Неизвестная команда");reply(200,"{\"ok\":true}");});
 server.on("/api/sleep",HTTP_POST,[]{lastActivity=millis();if(analogRead(A0)/1023.0<1.0)return err("Обнаружено внешнее питание: сон запрещён");collect();advanceDay();if(!saveDay()||!saveState())return err("Ошибка сохранения");reply(200,"{\"ok\":true}");delay(100);ESP.deepSleep(0);});
 server.on("/update",HTTP_POST,[]{cors();server.sendHeader("Connection","close");if(!otaComplete||otaError.length()||Update.hasError()){server.send(500,"text/plain; charset=utf-8",otaError.length()?otaError:"Ошибка записи прошивки");updating=false;return;}server.send(200,"text/plain","OK");delay(300);ESP.restart();},[]{HTTPUpload& u=server.upload();if(u.status==UPLOAD_FILE_START){lastActivity=millis();collect();advanceDay();updating=true;otaError="";otaComplete=false;if(restoreMode||!saveDay()||!saveState()){otaError="Не удалось сохранить данные перед обновлением";return;}WiFiUDP::stopAll();uint32_t max=(ESP.getFreeSketchSpace()-0x1000)&0xFFFFF000;if(!Update.begin(max))otaError="Недостаточно места для обновления";}else if(u.status==UPLOAD_FILE_WRITE){if(!otaError.length()&&Update.write(u.buf,u.currentSize)!=u.currentSize)otaError="Ошибка записи прошивки";}else if(u.status==UPLOAD_FILE_END){if(!otaError.length()){otaComplete=Update.end(true);if(!otaComplete)otaError="Ошибка проверки прошивки";}}else if(u.status==UPLOAD_FILE_ABORTED){Update.end();otaError="Загрузка прервана";updating=false;}});
 server.on("/api/backup",HTTP_GET,[]{collect();advanceDay();if(!saveDay()||!saveState())return err("Ошибка сохранения");server.setContentLength(CONTENT_LENGTH_UNKNOWN);server.send(200,"application/json; charset=utf-8","");server.sendContent("{\"version\":1,\"files\":{");Dir dir=LittleFS.openDir("/");bool first=true;while(dir.next()){String n="/"+dir.fileName();if(n!="/state.json"&&n!="/history.jsonl"&&!(n.length()==15&&n.startsWith("/d")&&n.endsWith(".json")))continue;File file=LittleFS.open(n,"r");if(!file)continue;if(!first)server.sendContent(",");first=false;DynamicJsonDocument key(256);key.set(n);String k;serializeJson(key,k);server.sendContent(k+":"); // Stream JSON string escaping without holding the whole history in RAM.
 server.sendContent("\"");String chunk;while(file.available()){char c=file.read();if(c=='\\'||c=='\"')chunk+='\\';if(c=='\n'){chunk+="\\n";}else if(c=='\r'){chunk+="\\r";}else if((uint8_t)c>=32)chunk+=c;if(chunk.length()>512){server.sendContent(chunk);chunk="";}yield();}server.sendContent(chunk+"\"");file.close();}server.sendContent("}}");server.sendContent("");});
 server.on("/api/restore-file",HTTP_POST,[]{lastActivity=millis();if(!restoreMode)return err("Сначала начните восстановление");String n=server.arg("name"),content=server.arg("plain");bool day=n.length()==15&&n.startsWith("/d")&&n.endsWith(".json");if(day)for(int i=2;i<10;i++)if(!isDigit(n[i]))day=false;if(n!="/state.json"&&n!="/history.jsonl"&&!day)return err("Недопустимое имя файла");if(content.length()>45000)return err("Файл слишком велик для восстановления через браузер");if(n=="/state.json"){ // validate without leaving modified runtime settings
 String old;{DynamicJsonDocument d(8192);stateJson(d,true);serializeJson(d,old);}bool ok=loadState(content);loadState(old);if(!ok)return err("Некорректное состояние");}else if(day){DynamicJsonDocument d(256);if(deserializeJson(d,content)||String((const char*)(d["date"]|""))!=n.substring(2,10))return err("Некорректный день");}if(!writeAtomic(n,content))return err("Ошибка записи");reply(200,"{\"ok\":true}");});
 server.on("/api/restore-start",HTTP_POST,[]{lastActivity=millis();collect();advanceDay();if(!saveDay()||!saveState())return err("Ошибка сохранения");restoreMode=true;for(;;){String victim;Dir dir=LittleFS.openDir("/");while(dir.next()){String n="/"+dir.fileName();if(n=="/history.jsonl"||(n.length()==15&&n.startsWith("/d")&&n.endsWith(".json"))){victim=n;break;}}if(victim.isEmpty())break;if(!LittleFS.remove(victim))return err("Ошибка удаления старых данных");yield();}reply(200,"{\"ok\":true}");});
 server.on("/api/restore-finish",HTTP_POST,[]{lastActivity=millis();if(!restoreMode)return err("Восстановление не начато");reply(200,"{\"ok\":true}");delay(200);ESP.restart();});
 server.onNotFound([]{if(apMode){server.sendHeader("Location","http://192.168.4.1/",true);server.send(302,"text/plain","");}else server.send(404,"text/plain","Not found");});
}
// Reconcile STA/AP state continuously: a late STA connection must shut down the portal.
void updateNetwork(){
  bool connected=WiFi.status()==WL_CONNECTED;
  uint8_t actions=networkPolicy.update(connected,ssid.length()>0,apMode,millis());
  if(actions & NetworkPolicy::Disconnected){MDNS.end();Serial.println(F("Wi-Fi disconnected; retrying"));}
  if(actions & NetworkPolicy::StopAP){
    bool stopped=WiFi.softAPdisconnect(true);
    if(!stopped)stopped=WiFi.mode(WIFI_STA);
    if(stopped){dns.stop();apMode=false;Serial.println(F("Setup AP stopped"));}
  }
  if(actions & NetworkPolicy::Connected){
    MDNS.begin("waterfilter");configTime(tz.c_str(),"pool.ntp.org","time.nist.gov");
    Serial.print(F("Wi-Fi connected: "));Serial.println(WiFi.localIP());
  }
  if(actions & NetworkPolicy::StartAP){
    uint32_t now=millis();
    if(!attemptedAP || uint32_t(now-lastAPAttempt)>=2000){
      attemptedAP=true;lastAPAttempt=now;
      if(WiFi.status()!=WL_CONNECTED && WiFi.mode(WIFI_AP_STA)){
        // Enabling AP_STA itself enables the AP interface, even if STA connects now.
        // Mark it immediately so the next reconciliation can always shut it off.
        apMode=true;
        if(WiFi.status()!=WL_CONNECTED){
          if(WiFi.softAP("WaterFilter-Setup")){
            if(!dns.start(53,"*",WiFi.softAPIP()))Serial.println(F("Captive DNS failed; open 192.168.4.1"));
            Serial.println(F("Setup AP started"));
          }else{
            Serial.println(F("Setup AP failed"));
            if(WiFi.mode(WIFI_STA))apMode=false;
          }
        }
      }
    }
  }
}
void setup(){Serial.begin(115200);bootId=ESP.random();pinMode(DRINK,INPUT_PULLUP);pinMode(DIST,INPUT_PULLUP);pinMode(BUTTON,INPUT_PULLUP);attachInterrupt(digitalPinToInterrupt(DRINK),drinkISR,FALLING);attachInterrupt(digitalPinToInterrupt(DIST),distISR,FALLING);defaultsInit();fsOK=LittleFS.begin();if(fsOK)loadState(readFile("/state.json"));setenv("TZ",tz.c_str(),1);tzset();WiFi.persistent(false);WiFi.mode(WIFI_STA);WiFi.setSleepMode(WIFI_LIGHT_SLEEP);WiFi.setAutoReconnect(true);if(ssid.length())WiFi.begin(ssid.c_str(),password.c_str());else WiFi.disconnect(false,true);
 setupRoutes();server.begin();lastActivity=lastSave=millis();updateNetwork();}
void loop(){collect();updateNetwork();if(apMode)dns.processNextRequest();server.handleClient();if(WiFi.status()==WL_CONNECTED)MDNS.update();advanceDay();unsigned long now=millis();if(!restoreMode&&!updating&&dirty&&now-lastSave>=30000){saveDay();saveState();}if(sleepMinutes&&!apMode&&!restoreMode&&!updating&&!calibrationActive[0]&&!calibrationActive[1]&&analogRead(A0)==1023&&now-lastActivity>=sleepMinutes*60000UL){collect();advanceDay();if(saveDay()&&saveState())ESP.deepSleep(0);}yield();}
