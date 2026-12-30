#pragma once
#include <driver/spi_master.h>
#ifdef KING_GAME_146
#include "king_game_view.h"
#include "king_native_text.h"
#endif

// TFT_eSPI draws into PSRAM. The SPD2010 uses a separate QSPI bus.
namespace king146 {
constexpr int powerKey = 6;
constexpr int systemEnable = 7;

void beginPower() {
  pinMode(systemEnable, OUTPUT);
  digitalWrite(systemEnable, HIGH);
  pinMode(powerKey, INPUT);
}

void servicePower() {
  // Ignore the press that started the board, however long it lasts.
  static bool armed = false, pressing = false;
  static uint32_t since;
  if (digitalRead(powerKey) == HIGH) {
    armed = true;
    pressing = false;
  } else if (armed && !pressing) {
    pressing = true;
    since = millis();
  } else if (armed && millis() - since >= 3000) {
    digitalWrite(systemEnable, LOW);
    while (digitalRead(powerKey) == LOW) delay(10);
    delay(150);
    // USB can keep the board alive. Restore battery takeover in that case.
    digitalWrite(systemEnable, HIGH);
    armed = pressing = false;
  }
}

constexpr int size = 412;
TFT_eSPI fonts;
#ifdef KING_GAME_146
KingStage canvas(&fonts);
TFT_eSprite native(&fonts);
void (*paintControls)()=nullptr;
void (*paintSecondary)()=nullptr;
uint16_t *nativePixels=nullptr;
#else
TFT_eSprite canvas(&fonts);
#endif
spi_device_handle_t lcd;
uint16_t *pixels;
#ifdef KING_GAME_146
bool campView=false;
kingGameView::PanelRow panelRows[kingGameView::nativeSize];
kingGameView::StageRow stageRows[2][kingGameView::nativeSize];
uint16_t logicalX[kingGameView::nativeSize];
kingGameView::PresentLatch presentLatch;
bool backgroundInvalid=true, previousCamp=false;
inline void requestPresent() { presentLatch.request(); }
inline void invalidateLayout() { backgroundInvalid=true; requestPresent(); }
#endif
constexpr int rows =
#ifdef KING_GAME_146
  16;
#else
  4;
#endif
DMA_ATTR uint16_t stripe[size * rows];

void send(uint8_t cmd, const void *data = nullptr, int length = 0, bool quad = false) {
  spi_transaction_t t{};
  t.cmd = quad ? 0x32 : 0x02;
  t.addr = cmd << 8;
  t.flags = quad ? SPI_TRANS_MODE_QIO : 0;
  t.tx_buffer = data;
  t.length = length * 8;
  ESP_ERROR_CHECK(spi_device_polling_transmit(lcd, &t));
}

void expander(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(0x20);
  Wire.write(reg);
  Wire.write(value);
  if (Wire.endTransmission()) Serial.println("King reset expander unavailable");
}

void begin() {
  Wire.begin(11, 10, 400000);
  pinMode(4, INPUT_PULLUP);
  expander(1, 0xfc);
  expander(3, 0xfc);
  delay(30);
  expander(1, 0xff);
  delay(150);
#ifdef KING_GAME_146
  pixels = static_cast<uint16_t *>(canvas.createSprite(320, 320));
  nativePixels=static_cast<uint16_t *>(native.createSprite(412,412));
  ESP_ERROR_CHECK(nativePixels ? ESP_OK : ESP_ERR_NO_MEM);
  Serial.printf("King framebuffers: staging=%u native=%u bytes, PSRAM free=%u\n",
    320u*320u*2u,412u*412u*2u,unsigned(ESP.getFreePsram()));
  for(int y=0;y<kingGameView::nativeSize;++y) {
    panelRows[y]=kingGameView::panelRow(y);
    stageRows[0][y]=kingGameView::stageRow(y,false);
    stageRows[1][y]=kingGameView::stageRow(y,true);
    logicalX[y]=kingGameView::logicalAt(y);
  }
#else
  pixels = static_cast<uint16_t *>(canvas.createSprite(240, 240));
#endif
  ESP_ERROR_CHECK(pixels ? ESP_OK : ESP_ERR_NO_MEM);
  spi_bus_config_t bus{};
  bus.sclk_io_num = 40;
  bus.mosi_io_num = 46;
  bus.miso_io_num = 45;
  bus.quadwp_io_num = 42;
  bus.quadhd_io_num = 41;
  bus.max_transfer_sz = sizeof(stripe);
  ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO));
  spi_device_interface_config_t dev{};
  dev.mode = 3;
  dev.clock_speed_hz = 40000000;
  dev.spics_io_num = 21;
  dev.command_bits = 8;
  dev.address_bits = 24;
  dev.flags = SPI_DEVICE_HALFDUPLEX;
  dev.queue_size = 1;
  ESP_ERROR_CHECK(spi_bus_add_device(SPI2_HOST, &dev, &lcd));
  struct Init { uint8_t cmd, data[4], count, wait; };
  static const Init init[] = {
    {0x01, {}, 0, 30},
    {0xff, {0x20,0x10,0}, 3, 0},
    {0x36, {0}, 1, 0},
    {0x3a, {0x55}, 1, 0},
#include "spd2010_init.inc"
    {0x29, {}, 0, 20}
  };
  for (const auto &step : init) {
    send(step.cmd, step.count ? step.data : nullptr, step.count);
    if (step.wait) delay(step.wait);
  }
}

// The usage monitor retains its original 240-pixel coordinate system.
inline int source(int x, int y) {
  // Twice the pixel-center offset. Fold scaling into the coefficients
  // (32768 * 240 / 412 times cos and sin of 3 degrees).
  constexpr int c = 19062, s = 999;
  const int dx = size - 1 - 2*x, dy = size - 1 - 2*y;
  const int u = ((120 << 16) + c*dx - s*dy) >> 16;
  const int v = ((120 << 16) + s*dx + c*dy) >> 16;
  // Rotated corners outside the circular bezel can miss the sprite.
  if (unsigned(u) >= 240 || unsigned(v) >= 240) return -1;
  return v*240 + u;
}

#ifdef KING_GAME_146
uint16_t surround(int x,int y) {
  const int dx=2*x+1-320, dy=2*y+1-320;
  const int r=dx*dx+dy*dy;
  const bool mark=(abs(dx)<3 || abs(dy)<3 ||
    abs(abs(dx)-abs(dy))<3) && r>282*282 && r<298*298;
  const uint16_t color=mark ? 0xad85 : r>304*304 ? 0x51c3 : 0x18c5;
  return __builtin_bswap16(color);
}
#endif
void present() {
#ifdef KING_GAME_146
  const uint32_t started=micros();
  using namespace kingGameView;
  if(backgroundInvalid || previousCamp!=campView) {
    for(int y=0;y<nativeSize;++y) for(int x=0;x<nativeSize;++x)
      nativePixels[y*nativeSize+x]=nativeVisible(x,y) ? surround(logicalX[x],logicalX[y]) : 0;
    backgroundInvalid=false;
    previousCamp=campView;
  }
  for(int y=0;y<nativeSize;++y) {
    const StageRow &r=stageRows[campView][y];
    if(r.first==r.end) continue;
    const uint16_t *src=pixels+r.sourceY*kingGameView::size;
    uint16_t *dst=nativePixels+y*nativeSize;
    if(campView) {
      for(int x=r.first;x<r.end;++x) dst[x]=src[logicalX[x]];
    } else {
      int numerator=(int(logicalX[r.first])-r.left)*legacyWidth;
      int gx=numerator/r.span, remainder=numerator%r.span;
      for(int x=r.first;x<r.end;++x) {
        dst[x]=src[gx];
        if(x+1<r.end) {
          remainder+=(int(logicalX[x+1])-int(logicalX[x]))*legacyWidth;
          while(remainder>=r.span) { remainder-=r.span; ++gx; }
        }
      }
    }
  }
  if(campView && paintControls) paintControls();
  else if(!campView && paintSecondary) paintSecondary();
  else if(!campView) canvas.paintLabels(native);
  const uint32_t composed=micros();
#endif
  const uint8_t columns[] = {0,0,1,155};
  send(0x2a, columns, 4);
  for (int y = 0; y < size; y += rows) {
    const int count=min(rows,size-y);
    for (int i = 0; i < count; ++i) {
#ifdef KING_GAME_146
      const auto &r=panelRows[y+i];
      uint16_t *line=stripe+i*size;
      memset(line,0,size*sizeof(uint16_t));
      int u=r.u,v=r.v;
      for(int x=r.first;x<r.end;++x,u+=kingGameView::panelUStep,v+=kingGameView::panelVStep)
        line[x]=nativePixels[r.index(u,v)];
      unsigned a=r.firstHoles,b=r.lastHoles;
      while(a) { line[r.first+__builtin_ctz(a)]=0; a&=a-1; }
      while(b) { line[r.end-1-__builtin_ctz(b)]=0; b&=b-1; }
#else
      for (int x = 0; x < size; ++x) {
        const int index = source(x,y+i);
        stripe[i*size+x] = index < 0 ? 0 : pixels[index];
      }
#endif
    }
    int end = y + count - 1;
    uint8_t range[] = {uint8_t(y>>8), uint8_t(y), uint8_t(end>>8), uint8_t(end)};
    send(0x2b, range, 4);
    send(0x2c, stripe, count*size*sizeof(uint16_t), true);
  }
#ifdef KING_GAME_146
  static uint32_t lastReport=0;
  if(millis()-lastReport>=10000) {
    Serial.printf("King refresh: compose=%u us transfer=%u us total=%u us\n",
      unsigned(composed-started),unsigned(micros()-composed),unsigned(micros()-started));
    lastReport=millis();
  }
#endif
}
#ifndef KING_GAME_146
inline void requestPresent() { present(); }
#endif

bool read(uint16_t reg, uint8_t *data, uint8_t len) {
  Wire.beginTransmission(0x53);
  Wire.write(uint8_t(reg));
  Wire.write(uint8_t(reg >> 8));
  if (Wire.endTransmission() || Wire.requestFrom(uint8_t(0x53), len) != len) return false;
  return Wire.readBytes(data, len) == len;
}

void command(uint8_t cmd, uint8_t arg) {
  Wire.beginTransmission(0x53);
  Wire.write(cmd);
  Wire.write(0);
  Wire.write(arg);
  Wire.write(0);
  Wire.endTransmission();
}

bool touch(int &x, int &y) {
  static uint32_t at;
  static int lastX, lastY;
  uint8_t status[4], packet[64], tail[8];
  if (!digitalRead(4) && read(0x20, status, 4)) {
    int len = status[2] | status[3] << 8;
    if (status[1] & 0x40) {
      command(2,1);
      command(4,1);
    } else {
      if (status[1] & 0x20) {
        command(0x50,0);
        command(0x46,0);
      } else if ((status[0] & 3) && len >= 4 && len <= sizeof(packet) &&
                 read(0x300, packet, len)) {
        if ((status[0] & 1) && len == 10 && packet[4] <= 10 && packet[8]) {
          int px = packet[5] | (packet[7] & 0xf0) << 4;
          int py = packet[6] | (packet[7] & 15) << 8;
          if (px < size && py < size) {
#ifdef KING_GAME_146
            const int index = kingGameView::panelNativeIndex(px,py);
            if (index >= 0) {
              lastX = index % kingGameView::nativeSize;
              lastY = index / kingGameView::nativeSize;
              at = millis();
            }
#else
            const int index = source(px,py);
            if (index >= 0) {
              lastX = index % 240;
              lastY = index / 240;
              at = millis();
            }
#endif
          }
        }
        for (int i=0; i<4 && read(0x2fc, tail, 8) && !tail[5]; ++i) {
          if (tail[3] || !tail[2] || tail[2] > sizeof(packet) ||
              !read(0x300, packet, tail[2])) break;
        }
      }
      command(2,1);
    }
  }
  x = lastX;
  y = lastY;
  return at && millis() - at < 90;
}
}
