#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <ESP32Servo.h>
#include <ArduinoJson.h>
#include <algorithm>
#include <math.h>
#include "secrets.h"
// ESP32 Dev Module. Sesuaikan level relay dan rangkaian sebelum uji.
constexpr int DUST_LED=18, DUST_ADC=34, SERVO_PIN=13, RELAY_PIN=27, ACS_PIN=32;
constexpr int RELAY_ON=HIGH, RELAY_OFF=LOW, N=100, MIN_VALID=50, MIN_OFFSET=150;
constexpr float SIGMA_MULT=6.0f, DUST_LIMIT=5.0f;
constexpr uint32_t MAX_CLEAN_MS=20000, MANUAL_MS=10000;
WebServer server(80); Servo wiper;
struct Reading {float avg=0, median=0, base=0, sigma=0, percent=0; int mn=0,mx=0,threshold=0,valid=0,high=0,acs=0; bool good=false,dust=false,calibrating=true; uint32_t updated=0;};
Reading shared; portMUX_TYPE mux=portMUX_INITIALIZER_UNLOCKED;
bool requestCalibration=true; // protected by mux
bool autoMode=false, stopped=false, relay=false, manual=false;
int pos=0, dir=1; uint32_t manualStart=0, cleanStart=0,lastServo=0;
Reading snapshot(){portENTER_CRITICAL(&mux);Reading r=shared;portEXIT_CRITICAL(&mux);return r;}
void publish(const Reading &r){portENTER_CRITICAL(&mux);shared=r;portEXIT_CRITICAL(&mux);}
int readDust(){uint32_t t=micros();digitalWrite(DUST_LED,LOW);while(micros()-t<280){} int a=analogRead(DUST_ADC);while(micros()-t<320){}digitalWrite(DUST_LED,HIGH);return a;}
void sensorTask(void*){
  Reading r; float base=0,sigma=0;int threshold=0;bool calibrated=false;
  for(;;){
    portENTER_CRITICAL(&mux);bool cal=requestCalibration;requestCalibration=false;portEXIT_CRITICAL(&mux);
    if(cal){r=Reading{};r.updated=millis();publish(r);float mean=0,m2=0;int n=0;TickType_t wake=xTaskGetTickCount();
      for(int i=0;i<1000;i++){int a=readDust();if(a>=20&&a<4095){n++;float d=a-mean;mean+=d/n;m2+=d*(a-mean);}vTaskDelayUntil(&wake,pdMS_TO_TICKS(10));}
      base=mean;sigma=n>1?sqrtf(m2/(n-1)):0;threshold=int(base+max(float(MIN_OFFSET),SIGMA_MULT*sigma));calibrated=n>=500&&threshold<4095;
    }
    int values[N],n=0;long sum=0;int high=0;TickType_t wake=xTaskGetTickCount();
    for(int i=0;i<N;i++){int a=readDust();if(a>=20&&a<4095){values[n++]=a;sum+=a;if(a>threshold)high++;}vTaskDelayUntil(&wake,pdMS_TO_TICKS(10));}
    r=Reading{};r.base=base;r.sigma=sigma;r.threshold=threshold;r.valid=n;r.high=high;r.percent=n?100.0f*high/n:0;r.acs=analogRead(ACS_PIN);r.calibrating=false;r.good=calibrated&&n>=MIN_VALID;r.dust=r.good&&r.percent>=DUST_LIMIT;r.updated=millis();
    if(n){std::sort(values,values+n);r.avg=float(sum)/n;r.mn=values[0];r.mx=values[n-1];r.median=(values[(n-1)/2]+values[n/2])/2.0f;}publish(r);
    Serial.printf("ADC %.1f | baseline %.1f | threshold %d | high %.1f%% | valid %d | sensor %s\n",r.avg,r.base,r.threshold,r.percent,r.valid,r.good?"OK":"INVALID");
  }
}
bool fresh(const Reading &r){return r.good&&!r.calibrating&&millis()-r.updated<3000;}
void setRelay(bool on){relay=on;digitalWrite(RELAY_PIN,on?RELAY_ON:RELAY_OFF);}
void actuate(){Reading r=snapshot();uint32_t now=millis();bool good=fresh(r);
  if(!good){manual=false;stopped=true;}
  if(good&&!r.dust&&!manual&&!relay)stopped=false;
  if(manual&&now-manualStart>=MANUAL_MS)manual=false;
  bool want=good&&!stopped&&((autoMode&&r.dust)||manual);
  if(want&&!relay)cleanStart=now;
  if(want&&now-cleanStart>=MAX_CLEAN_MS){stopped=true;manual=false;want=false;}
  setRelay(want);
  if(now-lastServo>=15){lastServo=now;if(want){pos+=dir*3;if(pos>=90){pos=90;dir=-1;}else if(pos<=0){pos=0;dir=1;}}else{pos=max(0,pos-3);dir=1;}wiper.write(pos);}
}
void reply(int code,const char* msg){server.send(code,"application/json",msg);}
void status(){Reading r=snapshot();JsonDocument d;
  d["average"]=r.avg;d["median"]=r.median;d["adcMin"]=r.mn;d["adcMax"]=r.mx;d["baselineValue"]=r.base;d["sigma"]=r.sigma;d["thresholdValue"]=r.threshold;d["validSamples"]=r.valid;d["highCount"]=r.high;d["highPercent"]=r.percent;d["dustStatus"]=r.dust;d["sensorValid"]=fresh(r);d["calibrating"]=r.calibrating;d["relayStatus"]=relay;d["servoPos"]=pos;d["acsRaw"]=r.acs;d["currentAmp"]=nullptr;d["powerW"]=nullptr;d["autoMode"]=autoMode;d["stopped"]=stopped;d["uptimeSec"]=millis()/1000;d["dustLimit"]=DUST_LIMIT;d["minOffset"]=MIN_OFFSET;d["sigmaMult"]=SIGMA_MULT;String s;serializeJson(d,s);server.send(200,"application/json",s);
}
void command(){JsonDocument d;if(!server.hasArg("plain")||deserializeJson(d,server.arg("plain"))||!d.is<JsonObject>()||d.size()!=1){reply(400,"{\"error\":\"JSON tidak valid\"}");return;}
  Reading r=snapshot();
  if(d["autoMode"].is<bool>()){autoMode=d["autoMode"].as<bool>();manual=false;stopped=false;}
  else if(d["action"].is<const char*>()){String a=d["action"].as<const char*>();
    if(a=="STOP"){stopped=true;manual=false;setRelay(false);}
    else if(a=="CLEAN_NOW"&&fresh(r)&&!relay){manual=true;manualStart=millis();stopped=false;}
    else if(a=="CALIBRATE"&&!relay&&!r.calibrating){manual=false;autoMode=false;stopped=true;portENTER_CRITICAL(&mux);requestCalibration=true;shared.good=false;shared.calibrating=true;portEXIT_CRITICAL(&mux);}
    else{reply(409,"{\"error\":\"Perintah tidak tersedia pada kondisi ini\"}");return;}
  }else{reply(400,"{\"error\":\"Perintah tidak valid\"}");return;}
  actuate();reply(200,"{\"ok\":true}");
}
void setup(){Serial.begin(115200);pinMode(RELAY_PIN,OUTPUT);setRelay(false);pinMode(DUST_LED,OUTPUT);digitalWrite(DUST_LED,HIGH);analogReadResolution(12);analogSetPinAttenuation(DUST_ADC,ADC_11db);analogSetPinAttenuation(ACS_PIN,ADC_11db);wiper.setPeriodHertz(50);wiper.attach(SERVO_PIN,500,2400);wiper.write(0);
  if(xTaskCreatePinnedToCore(sensorTask,"sensor",4096,nullptr,2,nullptr,1)!=pdPASS){Serial.println("Sensor task gagal");}
  WiFi.mode(WIFI_STA);WiFi.begin(WIFI_SSID,WIFI_PASSWORD);WiFi.setAutoReconnect(true);server.on("/api/status",HTTP_GET,status);server.on("/api/command",HTTP_POST,command);server.begin();}
void loop(){static bool connected=false;bool now=WiFi.status()==WL_CONNECTED;if(now&&!connected){MDNS.begin("solarclean");Serial.print("ESP32 IP: ");Serial.println(WiFi.localIP());}connected=now;actuate();if(now)server.handleClient();delay(2);}
