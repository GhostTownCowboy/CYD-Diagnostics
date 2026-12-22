// Host test with a simulated radio. No ESP32 SDK required.
#include <cassert>
#include <cstdint>
using esp_err_t=int;
enum { ESP_OK=0, WIFI_STA, WIFI_SCAN_TYPE_ACTIVE };
struct wifi_scan_config_t {
 bool show_hidden;
 int scan_type;
 struct { struct { int min,max; } active; } scan_time;
};
struct wifi_ap_record_t { int rssi,primary; };
static int failure;
struct {
 void persistent(bool b){assert(!b);}
 void setAutoReconnect(bool b){assert(!b);}
 bool mode(int m){assert(m==WIFI_STA);return failure!=1;}
} WiFi;
void delay(int){}
int esp_wifi_scan_start(wifi_scan_config_t* c,bool block){
 assert(block&&c->show_hidden&&c->scan_time.active.max==150);
 return failure==2?100:0;
}
int esp_wifi_scan_get_ap_num(uint16_t* n){*n=failure==5?0:9;return failure==3?101:0;}
int esp_wifi_scan_get_ap_records(uint16_t* n,wifi_ap_record_t* a){
 assert(*n==1 && failure!=5);*a={-47,6};return failure==4?102:0;
}
#include "../src/radio.h"
int main(){
 for(failure=0;failure<=5;++failure){
  auto r=scanOnce();
  assert(r.ok()==(failure==0||failure==5));
  if(!failure)assert(r.count==9&&r.rssi==-47&&r.channel==6);
  if(failure==5)assert(!r.count&&!r.channel);
  if(failure==1)assert(r.modeFailed);
  if(failure>=2&&failure<=4)assert(r.error==98+failure);
 }
}
