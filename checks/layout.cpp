#include "../src/layout.h"
#include <cassert>
int main(){
 uint8_t b[512]={};
 auto check=[&](const char* s){assert(!strcmp(layoutHint(b,1953125000UL),s));};
 check("No 55AA");b[510]=85;b[511]=170;check("Unknown");
 b[450]=7;b[455]=8;b[458]=32;check("MBR");
 b[461]=255;check("Unknown");
 b[450]=0xee;check("GPT marker");
 memcpy(b+82,"FAT32   ",8);check("Raw FAT");
 memcpy(b+3,"EXFAT   ",8);check("Raw exFAT");
}
