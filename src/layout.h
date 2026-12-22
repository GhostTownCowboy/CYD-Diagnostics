#pragma once
#include <stdint.h>
#include <string.h>
inline uint32_t leWord32(const uint8_t* b) {
 return uint32_t(b[0])|(uint32_t(b[1])<<8)|(uint32_t(b[2])<<16)|(uint32_t(b[3])<<24);
}
// Signature hints only. SdFat independently validates the volume.
inline const char* layoutHint(const uint8_t* b,uint32_t sectors){
 if(b[510]!=85||b[511]!=170)return "No 55AA";
 if(!memcmp(b+3,"EXFAT   ",8))return "Raw exFAT";
 if(!memcmp(b+82,"FAT32   ",8)||!memcmp(b+54,"FAT16   ",8))return "Raw FAT";
 for(int i=0;i<4;i++){
  const uint8_t* p=b+446+16*i;
  if(p[4]==0xee)return "GPT marker";
  uint32_t start=leWord32(p+8),length=leWord32(p+12);
  if(p[4]&&start&&start<sectors&&length&&length<=sectors-start)
    return i?"MBR late":"MBR";
 }
 return "Unknown";
}
