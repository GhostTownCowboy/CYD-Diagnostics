#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_ILI9341.h>
#include <Adafruit_ST7789.h>
#include <SdFat.h>
#include <Preferences.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include "radio.h"
#include <esp_heap_caps.h>

SPIClass lcdBus(HSPI);
Adafruit_ILI9341 ili(&lcdBus, 2, 15, -1);
Adafruit_ST7789 st(&lcdBus, 15, 2, -1);
Adafruit_GFX *lcd;
Preferences prefs;
// Retain the driver after begin fails. The 2.2.3 factory otherwise
// returns nullptr and SdBase reports INVALID_CARD_CONFIG for every failure.
SdSpiCard rawCard;
FsVolume sd;
static void closeCard(){sd.end();rawCard.end();}
constexpr int BL=21, LEDS[]={4,16,17}, CS=33, CLK=25, DIN=32, DOUT=39;
constexpr uint16_t bg=0x08e4, mint=0x5718, white=0xffff, grey=0xad97, blue=0x19cb;
const char* profiles[]={"ILI9341 inverted","ILI9341 normal","ST7789 inverted","ST7789 normal"};
const char* pages[]={"Board","Display","Touch","RGB LED","Storage","Wi-Fi"};
int profile, page=0, stage=0, led=-1;
bool mounted=false;
unsigned long last=0, downAt=0;
float fps=0;
void label(int x,int y,String s,uint16_t c=white,int size=2){
 lcd->setTextSize(size);lcd->setTextColor(c);lcd->setCursor(x,y);lcd->print(s);
}
void row(int n,String k,String v){
 int y=48+25*n;lcd->fillRect(0,y,320,23,bg);label(12,y+3,k,grey);label(145,y+3,v,mint);
}
void lights(int selected){
 led=selected;for(int i=0;i<3;++i)digitalWrite(LEDS[i],i!=led);
}
void displayInit(){
 if(profile<2){ili.begin(27000000);ili.setRotation(1);ili.invertDisplay(profile==0);lcd=&ili;}
 else{st.init(240,320);st.setRotation(1);st.invertDisplay(profile==2);lcd=&st;}
 lcd->setTextWrap(false);digitalWrite(BL,HIGH);
 Serial.printf("Display: %s\n",profiles[profile]);
}
// Independent software SPI for the XPT2046 keeps the two hardware buses free.
uint8_t transfer8(uint8_t v){
 uint8_t b=0;
 for(int i=7;i>=0;--i){
  digitalWrite(DIN,(v>>i)&1);digitalWrite(CLK,HIGH);delayMicroseconds(1);
  b=(b<<1)|digitalRead(DOUT);digitalWrite(CLK,LOW);delayMicroseconds(1);
 }
 return b;
}
int sample(int cmd){
 digitalWrite(CS,LOW);transfer8(cmd);delayMicroseconds(5);
 int a=transfer8(0);int b=transfer8(0);digitalWrite(CS,HIGH);
 return ((a<<8)|b)>>3;
}
struct Point{int x,y;};
Point corners[3];
bool calibrated=false;
bool touch(Point &p){
 if(sample(0xb0)<120)return false;
 int x=0,y=0;
 for(int i=0;i<5;++i){x+=sample(0xd0);y+=sample(0x90);}
 p={x/5,y/5};return sample(0xb0)>=120;
}
long determinant(){
 auto a=corners[0],b=corners[1],c=corners[2];
 return (b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);
}
Point mapPoint(Point p){
 auto a=corners[0],b=corners[1],c=corners[2];
 float d=determinant();
 return {int(22+275.0f*((p.x-a.x)*(c.y-a.y)-(p.y-a.y)*(c.x-a.x))/d),
 int(51+131.0f*((b.x-a.x)*(p.y-a.y)-(b.y-a.y)*(p.x-a.x))/d)};
}
void target(){
 lcd->fillRect(0,36,320,169,bg);
 int x=stage==1?297:22,y=stage==2?182:51;
 lcd->drawCircle(x,y,12,mint);lcd->fillCircle(x,y,3,white);
 label(35,95,"Tap target "+String(stage+1)+" of 3");
 label(52,124,"Lift between taps",grey);
}
#include "layout.h"
String test="Not run";
struct SdProbe {
 int depth=0,mhz=0;
 String type="-", size="-", layout="-", status="Init", detail="-";
} info;
void storage(){
 lcd->fillRect(0,35,320,170,bg);
 row(0,"Card",info.type);
 row(1,"Reported",info.size);
 row(2,"Layout",info.layout);
 row(3,"Result",info.status);
 row(4,mounted?"Readback":"Err/data",mounted?test:info.detail);
 label(12,177,"SPI limit "+String(info.mhz)+" MHz   Hold 2s: rescan",grey,1);
 if(mounted)label(12,191,"Hold 4s: write + verify 16 KiB",white,1);
}
static uint8_t bootSector[512];
void probe(){
 static bool started=false;
 if(started)closeCard();
 started=true;
 mounted=false;test="Not run";info=SdProbe();
 const int speeds[]={10,4,1};
 SPI.begin(18,19,23,5);
 for(int mhz:speeds){
  SdProbe attempt;
  attempt.mhz=mhz;
  pinMode(5,OUTPUT);digitalWrite(5,HIGH);delay(120);
  if(rawCard.begin(SdSpiConfig(5,SHARED_SPI,SD_SCK_MHZ(mhz),&SPI))){
   attempt.depth=1;attempt.type="SD";attempt.status="Capacity";
   uint32_t n=rawCard.sectorCount();
   if(n){
    attempt.depth=2;
    if(rawCard.type()==SD_CARD_TYPE_SDHC)
      attempt.type=n>67108864UL?"SDXC":"SDHC";
    attempt.size=String(n*512.0/1e9,2)+" GB";
    attempt.status="Read LBA0";
    if(rawCard.readSector(0,bootSector)){
     attempt.depth=3;attempt.layout=layoutHint(bootSector,n);
     attempt.status="Filesystem";
     if(sd.begin(&rawCard) || sd.begin(&rawCard,true,0)){
      mounted=true;attempt.depth=4;
      attempt.status=sd.fatType()==64?String("exFAT"):String("FAT")+String(sd.fatType());
     }
    }
   }
  }
  char codes[16];
  snprintf(codes,sizeof(codes),"%02X / %02X",unsigned(rawCard.errorCode()),unsigned(rawCard.errorData()));
  attempt.detail=codes;
  if(attempt.depth==0){
   switch(rawCard.errorCode()){
    case SD_CARD_ERROR_CMD0: attempt.status="CMD0 reset";break;
    case SD_CARD_ERROR_CMD8: attempt.status="CMD8 voltage";break;
    case SD_CARD_ERROR_ACMD41: attempt.status="ACMD41 ready";break;
    case SD_CARD_ERROR_CMD58: attempt.status="CMD58 OCR";break;
    case SD_CARD_ERROR_INVALID_CARD_CONFIG: attempt.status="Config";break;
    default: attempt.status="Card init";break;
   }
  }
  Serial.printf("SD %d MHz: %s %s layout=%s result=%s err/data=%s\n",mhz,attempt.type.c_str(),attempt.size.c_str(),attempt.layout.c_str(),attempt.status.c_str(),codes);
  if(attempt.depth>=info.depth)info=attempt;
  if(mounted)break;
  if(mhz!=1){closeCard();SPI.begin(18,19,23,5);}
 }
}
void writeTest(){
 if(!mounted)return;
 const char *path="/CYDTEST.TMP";
 FsFile f;
 if(!f.open(path,O_WRONLY|O_CREAT|O_EXCL)){test="Create failed";storage();return;}
 uint8_t buf[512],out[512];
 for(int i=0;i<512;i++)buf[i]=uint8_t(i*37+11);
 uint32_t start=micros();
 bool ok=true;
 for(int i=0;i<32&&ok;i++){buf[0]=i;ok=f.write(buf,512)==512;}
 ok=f.sync()&&ok;f.close();
 unsigned wt=micros()-start;
 start=micros();
 ok=ok&&f.open(path,O_RDONLY);
 for(int i=0;i<32&&ok;i++){buf[0]=i;ok=f.read(out,512)==512&&!memcmp(buf,out,512);}
 f.close();unsigned rt=micros()-start;
 bool removed=sd.remove(path);
 test=ok?"Pass 16 KiB":"FAIL";
 if(!removed)test="Check TMP";
 Serial.printf("SD 16 KiB: %s write %u us read %u us cleanup %s\n",ok?"PASS":"FAIL",wt,rt,removed?"OK":"failed");
 storage();
}
void stats(){
 row(0,"Chip",String(ESP.getChipModel())+" "+String(ESP.getCpuFreqMHz())+"MHz");
 row(1,"Flash",String(ESP.getFlashChipSize()/1048576)+" MiB");
 row(2,"PSRAM",String(ESP.getPsramSize()/1024)+" KiB");
 row(3,"Free heap",String(ESP.getFreeHeap())+" B");
 row(4,"Low heap",String(ESP.getMinFreeHeap())+" B");
 row(5,"Max block",String(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT))+" B");
}
void radioPage(){
 lcd->fillRect(0,35,320,170,bg);
 label(12,181,"2.4 GHz scan only",grey,1);
 for(int attempt=1;attempt<=2;attempt++){
  row(0,"Attempt",String(attempt)+"/2");
  row(1,"Status","Scanning...");
  uint32_t start=millis();
  ScanReport r=scanOnce();
  bool stopped=WiFi.mode(WIFI_OFF);
  String detail=r.modeFailed?String("WIFI_STA returned false"):String(esp_err_to_name(r.error));
  Serial.printf("WiFi attempt=%d step=%s result=%s code=%d APs=%u RSSI=%d channel=%d ms=%lu heap=%u off=%d\n",
    attempt,r.step,detail.c_str(),r.modeFailed?-1:(int)r.error,(unsigned)r.count,r.rssi,r.channel,
    (unsigned long)(millis()-start),ESP.getFreeHeap(),stopped);
  if(r.ok() && (r.count || attempt==2)){
   row(1,"Status",r.count?"PASS":"No APs");
   row(2,"APs",String(r.count));
   if(r.channel){
    row(3,"Strongest",String(r.rssi)+" dBm");
    row(4,"Channel",String(r.channel));
   }
   return;
  }
  if(attempt==1){row(1,"Status","Retrying");delay(450);continue;}
  row(1,"Failed at",r.step);
  row(2,"Code",r.modeFailed?String("Mode false"):String((int)r.error));
  label(12,139,detail,white,1);
 }
}
void draw(){
 lights(-1);stage=0;
 lcd->fillScreen(bg);lcd->fillRect(0,0,320,34,blue);
 label(10,10,"CYD / "+String(pages[page]));label(259,13,"v0.1.3",white,1);
 lcd->fillRect(0,206,320,34,blue);label(10,218,"BOOT: next",white,1);
 label(112,218,page==4?"Hold: SD options":page==5?"Hold: rescan":"Hold: change LCD",white,1);
 label(266,218,String(page+1)+" / 6",mint,1);
 Serial.printf("Page: %s\n",pages[page]);
 if(page==0)stats();
 if(page==1){
  label(12,49,profiles[profile],mint);
  uint16_t colors[]={0xf800,0x07e0,0x001f,white,0};
  for(int i=0;i<5;i++){lcd->fillRect(10+60*i,82,60,51,colors[i]);label(34+i*60,140,String("RGBWK"[i]));}
  label(12,176,String(fps,1)+" fills/sec",grey);
 }
 if(page==2){calibrated=false;target();}
 if(page==3){label(15,63,"Watch the rear LED");lights(0);row(3,"Expected","Red");}
 if(page==4)storage();
 if(page==5)radioPage();
 last=millis();
}
void setup(){
 Serial.begin(115200);pinMode(0,INPUT_PULLUP);
 for(int pin:LEDS){pinMode(pin,OUTPUT);digitalWrite(pin,HIGH);}
 pinMode(BL,OUTPUT);pinMode(CS,OUTPUT);digitalWrite(CS,HIGH);
 pinMode(CLK,OUTPUT);digitalWrite(CLK,LOW);pinMode(DIN,OUTPUT);pinMode(DOUT,INPUT);
 prefs.begin("cydDiag",false);profile=prefs.getUChar("lcd",3)%4;
 lcdBus.begin(14,12,13,15);displayInit();
 Serial.printf("CYD Diagnostics 0.1.3 / %s %u MHz / flash %u / PSRAM %u / free heap %u bytes\n",ESP.getChipModel(),ESP.getCpuFreqMHz(),ESP.getFlashChipSize(),ESP.getPsramSize(),ESP.getFreeHeap());
 lcd->fillScreen(bg);label(15,90,"Checking storage...");
 probe();
 uint32_t t=micros();for(int i=0;i<6;i++)lcd->fillScreen(i%2?bg:blue);
 fps=6000000.0f/(micros()-t);Serial.printf("LCD %.1f fills/sec\n",fps);
 draw();
}
void loop(){
 delay(12);uint32_t now=millis();
 if(!digitalRead(0)){if(!downAt)downAt=now;return;}
 if(downAt){
  uint32_t duration=now-downAt;downAt=0;
  if(duration<35)return;
  if(duration>=1300){
   if(page==4){
    lcd->fillRect(0,35,320,170,bg);
    if(duration>=4000 && mounted){
     label(12,88,"Testing 16 KiB...");
     writeTest();
    }else{
     label(12,88,"Checking storage...");
     probe();storage();
    }
    return;
   }
   if(page==5){radioPage();return;}
   profile=(profile+1)%4;prefs.putUChar("lcd",profile);ESP.restart();return;
  }
  page=(page+1)%6;draw();return;
 }
 if(page==0&&now-last>1500){last=now;stats();}
 if(page==3&&now-last>1200){last=now;lights((led+1)%3);row(3,"Expected",led==0?"Red":led==1?"Green":"Blue");}
 if(page==2){
  static uint32_t touched=0;
  Point p;if(!touch(p))return;
  bool fresh=now-touched>230;touched=now;
  if(!calibrated){
   if(!fresh)return;
   corners[stage++]=p;
   Serial.printf("Touch target %d: raw %d,%d\n",stage,p.x,p.y);
   if(stage==3){
    if(labs(determinant())<1000000){stage=0;target();return;}
    calibrated=true;lcd->fillRect(0,36,320,169,bg);label(10,40,"Draw to verify",grey,1);
   }else target();
   return;
  }
  Point q=mapPoint(p);
  if(q.x>=0&&q.x<320&&q.y>=55&&q.y<182)lcd->fillCircle(q.x,q.y,2,mint);
  lcd->fillRect(0,185,320,17,bg);
  label(10,188,"Raw "+String(p.x)+","+String(p.y)+"   XY "+String(q.x)+","+String(q.y),white,1);
 }
}
