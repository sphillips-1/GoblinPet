#pragma once
#include <SD_MMC.h>
#include "king_art_format.h"

namespace kingSdArt {
using Frame=uint16_t[petArtWidth*petArtHeight];
static_assert(petArtWidth==28 && petArtHeight==26,"King portrait staging layout");
// Read once at boot. No writes or automatic formatting are permitted.
inline const Frame *load(const Frame *fallback) {
  if (!SD_MMC.setPins(14,17,16) || !SD_MMC.begin("/sdcard",true,false,SDMMC_FREQ_DEFAULT)) {
    Serial.println("King SD unavailable; using fallback portrait");
    return fallback;
  }
  File file=SD_MMC.open("/GoblinPet/rowanvale.gka",FILE_READ);
  uint8_t header[kingArtFormat::headerSize];
  Frame *art=nullptr;
  bool ok=file && file.read(header,sizeof header)==sizeof header &&
    kingArtFormat::validHeader(header,file.size());
  if(ok) {
    art=static_cast<Frame *>(ps_malloc(sizeof(Frame)*kingArtFormat::frames));
    ok=art!=nullptr;
  }
  uint32_t crc=0xffffffffu;
  uint8_t row[kingArtFormat::width*2];
  if(ok) {
    for(unsigned f=0;f<kingArtFormat::frames && ok;++f) {
      for(unsigned i=0;i<petArtWidth*petArtHeight;++i) art[f][i]=petTransparent;
      for(unsigned y=0;y<kingArtFormat::height;++y) {
        if(file.read(row,sizeof row)!=sizeof row) { ok=false; break; }
        crc=kingArtFormat::crcUpdate(crc,row,sizeof row);
        for(unsigned x=0;x<kingArtFormat::width;++x)
          art[f][y*petArtWidth+x]=uint16_t(row[2*x])<<8 | row[2*x+1];
      }
    }
    ok=ok && (crc^0xffffffffu)==kingArtFormat::le32(header+20);
  }
  file.close();
  SD_MMC.end();
  if(!ok) {
    free(art);
    Serial.println("King SD portrait invalid or unavailable; using fallback");
    return fallback;
  }
  Serial.println("King SD Rowanvale portrait loaded");
  return art;
}
}
