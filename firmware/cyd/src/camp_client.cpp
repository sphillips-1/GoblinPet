#include <Arduino.h>
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <TFT_eSPI.h>
#include <WiFiClientSecure.h>
#include <WiFiManager.h>
#include <atomic>

#ifdef KING_GAME_146
// Save recovery runs synchronously on the Arduino loop task and can nest
// NVS, migration and training validation calls. Leave headroom for recovery.
SET_LOOP_TASK_STACK_SIZE(32768);
#endif

#if defined(KING_GAME_146)
#include <Wire.h>
#include <SD.h> // Shared scene types.
#include "king146.h"
#include "king_world_view.h"
#include "king_menu_view.h"
#include "../.pio/king_leader.h"
#include "../.pio/king_scout_still.h"
#include "king_sd_art.h"
const uint16_t (*petArt)[petArtWidth*petArtHeight]=kingFallbackArt;
#elif defined(CYD_CAMP_KING)
#include <Wire.h>
#include "camp_king_art.h"
#ifdef KING_146
#include "king146.h"
#include <WiFiUdp.h>
#include <mbedtls/md.h>
extern "C" {
#include <mbedtls/constant_time.h>
}
#endif
#else
#include <SD.h>
#include <memory>
#ifdef LOCAL_CAMP
#include "../.pio/animation_stills.h"
#else
#include "camp_tiny_rpg_art.h"
#endif
#include "touch_input.h"
#endif
#ifdef LOCAL_CAMP
#include <esp_now.h>
#include <mbedtls/md.h>
#include <mbedtls/sha256.h>
extern "C" {
#include <mbedtls/constant_time.h>
}

#include "local_tribe.h"
#include "tribe_training.h"
#include "chieftain_nvs.h"
#include "warband.h"
#include "chieftain_sprite.h"
#include <esp_timer.h>
#include <esp_sntp.h>
#include <Update.h>
#if defined(WAVESHARE_LCD_2) && !defined(KING_146)
#include "game_identity_usb.h"
#ifdef LOCAL_CAMP
#include "rival_crypto_device.h"
#include "rival_discovery.h"
#include "rival_live.h"
#include "rival_projection.h"
#include "rival_runtime_policy.h"
#ifdef GOBLIN_SYNTHETIC_BUILD
// Force the adapter's virtual methods to link in the synthetic firmware build.
// Construction does not access NVS, generate keys or start a radio.
rival_crypto_device::Adapter syntheticRivalCryptoLinkCheck(1);
#endif
#endif
#endif
#else
#include "camp_roots.h"
#endif
#include "ota.h"

namespace {

constexpr char endpoint[] = "https://goblin.shelfgoblin.dev/api/v1/camp?dungeon=true";
constexpr char configNamespace[] = "cyd-camp";
#if defined(CYD_CAMP_KING) || defined(KING_GAME_146)
constexpr char setupNetwork[] = "Shelf-King-Setup";
constexpr char petLabel[] = "King";
constexpr unsigned campSeat = 3;
#ifdef KING_146
constexpr int bootPin = 0;
#else
constexpr int bootPin = 9;
#endif
#elif defined(CYD_PET_CAT)
constexpr char setupNetwork[] = "Shelf-Cat-Setup";
constexpr char petLabel[] = "Cat";
constexpr unsigned campSeat = 2;
#else
constexpr char setupNetwork[] = "Shelf-Ant-Setup";
constexpr char petLabel[] = "Ant";
constexpr unsigned campSeat = 1;
#endif
// Fits Back, 52 dungeon artifact choices, and the five legacy artifacts.
constexpr int maxOptions = 58, actionCapacity = 65;
#if defined(KING_146) && !defined(KING_GAME_146)
constexpr int visibleOptions = 2;
constexpr int buttonLeft = 41, buttonWidth = 76, buttonPitch = 82, buttonHeight = 30;
constexpr int actionTop = 177, navTop = 199, infoTop = navTop;
constexpr int textColumns = 27, statusBottom = 65;
constexpr int displayWidth = 240, displayHeight = 240, petTop = 67;
constexpr int kingFeet = 158;
static_assert(buttonLeft + buttonWidth < buttonLeft + buttonPitch, "Separate action hit boxes");
#elif defined(CYD_CAMP_KING)
constexpr int visibleOptions = 1;
constexpr int buttonLeft = 32, buttonWidth = 144, buttonPitch = 120, buttonHeight = 34;
constexpr int actionTop = 174, navTop = 134, infoTop = navTop;
constexpr int textColumns = 30, statusBottom = 130;
constexpr int displayWidth = 240, displayHeight = 240, petTop = 38;
#else
#ifndef KING_GAME_146
constexpr int bootPin = 0;
#endif
constexpr int visibleOptions = 2;
#ifdef LOCAL_CAMP
constexpr int buttonLeft = 4, buttonWidth = 152, buttonPitch = 160, buttonHeight = 40;
constexpr int actionTop = 196, navTop = 152, infoTop = 152;
constexpr int textColumns = 48, statusBottom = 150;
constexpr int displayWidth = 320, displayHeight = 240, petTop = 0;
#else
constexpr int buttonLeft = 4, buttonWidth = 112, buttonPitch = 120, buttonHeight = 40;
constexpr int actionTop = 276, navTop = 232, infoTop = 188;
constexpr int textColumns = 37, statusBottom = infoTop - 2;
constexpr int displayWidth = 240, displayHeight = 320;
constexpr int petTop = 52;
#endif
#endif
constexpr int previousTarget = 3, infoTarget = 4, nextTarget = 5, noActionTarget = 6;
constexpr int backdropWidth = 120;
constexpr uint32_t actionStatusDelayMs = 750;
#ifdef KING_GAME_146
static_assert(sizeof(idleFrameMs)/sizeof(idleFrameMs[0])==kingArtFormat::frames);
#else
static_assert(sizeof(idleFrameMs) / sizeof(idleFrameMs[0]) == sizeof(petArt) / sizeof(petArt[0]));
#endif
constexpr uint16_t panel = 0x0842;
constexpr uint8_t backlightChannel = 0;
extern const uint8_t campBackdrop[] asm("_binary_camp_backdrop_rgb565_start");
// Portrait crop of the KayKit corridor in cyd_world/art/dungeon/floor-2.png.
extern const uint8_t dungeonBackdrop[] asm("_binary_dungeon_backdrop_rgb565_start");
enum class Status { Wifi, Setup, Clock, Offline, SignIn, Online };

struct Option { char action[actionCapacity]; char label[80]; };
#ifndef CYD_CAMP_KING
struct ActivityClock {
  uint32_t travel, full, sync, remaining;
  char bossRoom[32], bossEnemy[32];
};
struct CardView {
  char room[32], enemy[32];
  bool returning;
  uint8_t progress, party;
#ifdef LOCAL_CAMP
  uint8_t encounter, freeStep;
  bool rescue;
#endif
};
#endif
struct Player {
#ifndef CYD_CAMP_KING
  CardView card;
  ActivityClock clock;
#endif
  char name[33];
  char lines[4096];
  uint64_t revision;
  unsigned count;
  bool onExpedition;
  Option options[maxOptions];
};
struct Snapshot { Status status; uint32_t completed; Player player; };
struct Command { unsigned seat; uint64_t revision; char action[actionCapacity]; };
struct BacklightSettings { uint16_t idleSeconds = 60; uint8_t bright = 50, dim = 0; };

#ifdef KING_146
auto &screen = king146::canvas;
bool readRoundTouch(int &x, int &y) { return king146::touch(x,y); }
#else
TFT_eSPI screen;
#ifdef CYD_CAMP_KING
constexpr int touchInterrupt = 0, touchReset = 1;
constexpr uint8_t touchAddress = 0x15;
volatile bool touchReady = false;

void ARDUINO_ISR_ATTR signalTouch() {
  touchReady = true;
}

bool readRoundTouch(int &x, int &y) {
  static int lastX, lastY;
  static uint32_t contactAt;
  static bool contact = false;
  if (touchReady) {
    touchReady = false;
    Wire.beginTransmission(touchAddress);
    Wire.write(0x02);
    if (Wire.endTransmission(false) == 0 && Wire.requestFrom(touchAddress, uint8_t{5}) == 5) {
      const int fingers = Wire.read() & 0x0f;
      const int xHigh = Wire.read();
      const int xLow = Wire.read();
      const int yHigh = Wire.read();
      const int yLow = Wire.read();
      if (fingers == 1 && (xHigh >> 6) != 1) {
        lastX = ((xHigh & 0x0f) << 8) | xLow;
        lastY = ((yHigh & 0x0f) << 8) | yLow;
        contact = lastX < displayWidth && lastY < displayHeight;
        contactAt = millis();
      }
    }
  }
  if (!contact || millis() - contactAt >= 90) return false;
  // Match the GC9A01's 180-degree rotation.
  x = displayWidth - 1 - lastX;
  y = displayHeight - 1 - lastY;
  return true;
}
#else
cyd::TouchInput touch;
#endif
#endif
WiFiManager wifi;
QueueHandle_t updates, commands;
Snapshot snapshot{};
int page = 0, infoPage = 0, infoPages = 1;
bool pending = false, redraw = true;
bool showActionStatus = false;
uint32_t actionStartedAt = 0;
BacklightSettings backlight;
std::atomic<bool> dimmed{false};
bool backlightPwm = false;
uint32_t lastInteraction;
uint32_t lastIdleFrame;
unsigned idleStep = 0;
int portraitHeight = 0;

void setBacklight(bool idle, bool clockVisible = false) {
  dimmed.store(idle);
  const unsigned brightness = idle && !clockVisible ? backlight.dim : backlight.bright;
  if (backlightPwm) {
    const unsigned duty = brightness * 255u / 100u;
    ledcWrite(backlightChannel, TFT_BACKLIGHT_ON == HIGH ? duty : 255 - duty);
  } else {
    digitalWrite(TFT_BL, brightness ? TFT_BACKLIGHT_ON : !TFT_BACKLIGHT_ON);
  }
}

void wakeBacklight() {
  lastInteraction = millis();
  if (dimmed.load()) {
    setBacklight(false);
    redraw = true;
    const Command refresh{};
    xQueueSend(commands, &refresh, 0);
  }
}

#ifndef LOCAL_CAMP
String credential() {
  Preferences prefs;
  if (!prefs.begin(configNamespace, true)) return "";
  return prefs.getString("basic", "");
}

String displayText(const char *value) {
  String text(value);
  text.replace("·", "-");
  text.replace("–", "-");
  text.replace("→", ">");
  return text;
}

template <typename Body> bool decodeSnapshot(Body &body, Snapshot &result) {
  JsonDocument filter;
  filter["protocol_version"] = true;
  JsonObject fields = filter["players"][0].to<JsonObject>();
  fields["name"] = true;
  fields["revision"] = true;
  fields["kind"] = true;
#ifndef CYD_CAMP_KING
  fields["card_scene"] = true;
  filter["personal"] = true;
#endif
  fields["lines"] = true;
  fields["options"] = true;
  JsonDocument document;
  if (deserializeJson(document, body, DeserializationOption::Filter(filter)) ||
      document["protocol_version"].as<int>() != 1) return false;
  auto players = document["players"].as<JsonArrayConst>();
  JsonVariantConst source = players[campSeat - 1];
#ifndef CYD_CAMP_KING
  if (document["personal"].is<JsonObject>()) {
    source = document["personal"].as<JsonVariantConst>();
    if (source["seat"].as<unsigned>() != campSeat) return false;
  }
#endif
  auto &player = result.player;
  if (!source["name"].is<const char *>() || !source["revision"].is<uint64_t>()) return false;
  strlcpy(player.name, source["name"] | "", sizeof(player.name));
  player.revision = source["revision"].as<uint64_t>();
  player.onExpedition = strcmp(source["kind"] | "", "expedition") == 0;
#ifndef CYD_CAMP_KING
  const auto card = source["card_scene"];
  if (player.onExpedition && card["version"].as<int>() == 1) {
    auto &view = player.card;
    const char *phase = card["phase"] | "";
    const char *enemy = card["enemy"] | "";
    const char *room = card["room"] | "";
    const char *allowed = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -";
    view.returning = !strcmp(phase, "return");
    if ((view.returning || !strcmp(phase, "journey") || (!strcmp(phase, "boss") && *enemy)) &&
        strlen(room) < sizeof(view.room) && strlen(enemy) < sizeof(view.enemy) &&
        !room[strspn(room, allowed)] && !enemy[strspn(enemy, allowed)]) {
      strcpy(view.room, room);
      strcpy(view.enemy, enemy);
      view.progress = card["progress"] | 0;
      view.party = card["party"] | 1;
      auto &clock = player.clock;
      const auto plan = card["timeline"];
      const char *boss = plan["boss_enemy"] | "";
      const char *arena = plan["boss_room"] | "";
      clock.travel = plan["travel_ms"] | 0U;
      clock.full = plan["full_ms"] | 0U;
      clock.remaining = plan["remaining_ms"] | 0U;
      const uint32_t sync = plan["sync_ms"] | 0U;
      if (plan["version"] == 1 && sync > clock.travel && sync <= clock.remaining &&
          clock.remaining <= 86400000 && clock.full && clock.travel <= clock.full &&
          *boss && *arena && strlen(boss) < sizeof(clock.bossEnemy) &&
          strlen(arena) < sizeof(clock.bossRoom) && !boss[strspn(boss, allowed)] &&
          !arena[strspn(arena, allowed)]) {
        strcpy(clock.bossRoom, arena);
        strcpy(clock.bossEnemy, boss);
        clock.sync = sync;
      }
    }
  }
#endif
  const auto lines = source["lines"].as<JsonArrayConst>();
  size_t used = 0;
  for (JsonVariantConst line : lines) {
    const String text = displayText(line | "");
    if (!text.length() || (used == 0 && text == "At camp")) continue;
    if (used + text.length() + 1 >= sizeof(player.lines)) return false;
    memcpy(player.lines + used, text.c_str(), text.length());
    used += text.length();
    player.lines[used++] = '\n';
  }
  const auto options = source["options"].as<JsonArrayConst>();
  if (options.size() > maxOptions) return false;
  player.count = 0;
  for (JsonVariantConst option : options) {
    const char *action = option[0] | "";
    const char *label = option[1] | "";
#ifndef CYD_CAMP_KING
    // Keep Expedition and Challenge King on one page for Ant and Cat.
    if (!strcmp(action, "details") && !strcmp(label, "Tribe")) continue;
#endif
    const unsigned n = player.count++;
    if (!*action || strlen(action) >= sizeof(player.options[n].action)) return false;
    strlcpy(player.options[n].action, action, sizeof(player.options[n].action));
    strlcpy(player.options[n].label, displayText(label).c_str(), sizeof(player.options[n].label));
  }
  return true;
}

Status request(Snapshot &result, const Command *command) {
  if (WiFi.status() != WL_CONNECTED) return Status::Wifi;
  const String basic = credential();
  const int split = basic.indexOf(':');
  if (split <= 0) return Status::Setup;
  if (time(nullptr) < 1700000000) return Status::Clock;

  WiFiClientSecure client;
  client.setCACert(campRoots);
  HTTPClient http;
  http.setConnectTimeout(4000);
  http.setTimeout(4000);
  http.useHTTP10(true);
  if (!http.begin(client, endpoint)) return Status::Offline;
  http.setAuthorization(basic.substring(0, split).c_str(), basic.substring(split + 1).c_str());
#ifndef CYD_CAMP_KING
  http.addHeader("X-Camp-View", "personal-v1");
#endif
  int code;
  if (command) {
    JsonDocument body;
    body["seat"] = command->seat;
    body["revision"] = command->revision;
    body["action"] = command->action;
    String payload;
    serializeJson(body, payload);
    http.addHeader("Content-Type", "application/json");
    code = http.POST(payload);
  } else {
    code = http.GET();
  }
  if (code == 401 || code == 403 || (code >= 300 && code < 400)) return Status::SignIn;
  if (code != 200 || !decodeSnapshot(http.getStream(), result)) return Status::Offline;
  return Status::Online;
}

#endif

#if !defined(CYD_CAMP_KING) || defined(KING_146)
// The HTTP worker owns the buffer until it publishes a complete RGB332 strip.
class SceneBuffer : public Stream {
 public:
  uint8_t pixels[240 * 63];  // Also fits the 160 x 84 landscape frame.
  size_t used = 0;
  std::atomic<bool> ready{false};
  int available() override { return 0; }
  int read() override { return -1; }
  int peek() override { return -1; }
  void flush() override {}
  size_t write(uint8_t byte) override { return write(&byte, 1); }
  size_t write(const uint8_t *data, size_t count) override {
    if (count > sizeof(pixels) - used) return 0;
    memcpy(reinterpret_cast<uint8_t *>(pixels) + used, data, count);
    used += count;
    return count;
  }
} scene;

#ifndef CYD_CAMP_KING
#ifdef LOCAL_CAMP
#include "encounter_packs.h"
#endif
#ifdef LOCAL_CAMP
void drawCaptives(uint16_t *row,int y,int tick,int step);
#endif
#include "camp_card.h"
#endif

#ifndef LOCAL_CAMP
bool watchRaid(Command &command, Snapshot &result) {
  const String basic = credential();
  const int split = basic.indexOf(':');
  WiFiClientSecure client;
  client.setCACert(campRoots);
  HTTPClient http;
  http.setReuse(true);
  http.setTimeout(2000);
  http.setConnectTimeout(3000);
  if (split <= 0 || !http.begin(client, "https://goblin.shelfgoblin.dev/api/v1/camp/scene?view=landscape-v1"))
    return xQueueReceive(commands, &command, pdMS_TO_TICKS(2500)) == pdTRUE;
  http.setAuthorization(basic.substring(0, split).c_str(), basic.substring(split + 1).c_str());
  // Avoid waiting for the AP's power-save delivery interval during animation.
  struct ActiveRadio {
    bool restore = WiFi.getSleep();
    ActiveRadio() { if (restore) WiFi.setSleep(false); }
    ~ActiveRadio() { if (restore) WiFi.setSleep(true); }
  } radio;
  uint32_t refreshed = millis();
  unsigned frames = 0;
  while (!dimmed.load()) {
    if (scene.ready.load()) {
      if (xQueueReceive(commands, &command, pdMS_TO_TICKS(5)) == pdTRUE) return true;
      continue;
    }
    const uint32_t tick = millis();
    if (tick - refreshed >= 5000) {
      Serial.printf("Raid: %u frames in %lu ms\n", frames, (unsigned long)(tick - refreshed));
      frames = 0;
      refreshed = tick;
      // Refresh controls on the same TLS connection. Consume the entire HTTP
      // body, including chunk framing, before switching back to scene requests.
      http.setURL("/api/v1/camp?dungeon=true");
      if (http.GET() != 200) return false;
      String body = http.getString();
      result.player = {};
      if (!decodeSnapshot(body, result)) return false;
      xQueueOverwrite(updates, &result);
      if (!result.player.onExpedition)
        return xQueueReceive(commands, &command, pdMS_TO_TICKS(2500)) == pdTRUE;
      http.setURL("/api/v1/camp/scene?view=landscape-v1");
      if (xQueueReceive(commands, &command, 0) == pdTRUE) return true;
      continue;
    }
    scene.used = 0;
    const int code = http.GET();
    if (code == 204) return false;
    const int bytes = code == 200 ? http.writeToStream(&scene) : -1;
    if (bytes != 160 * 84 && bytes != sizeof(scene.pixels)) {
      Serial.printf("Raid frame failed: HTTP %d, bytes %d\n", code, bytes);
      return xQueueReceive(commands, &command, pdMS_TO_TICKS(code == 200 || code < 0 ? 250 : 2500)) == pdTRUE;
    }
    scene.ready.store(true);
    ++frames;
    const uint32_t elapsed = millis() - tick;
    if (xQueueReceive(commands, &command, pdMS_TO_TICKS(elapsed < 100 ? 100 - elapsed : 0)) == pdTRUE)
      return true;
  }
  return false;
}

#endif
bool landscapeRaid = false;
#ifndef CYD_CAMP_KING
String raidFooter, raidAction;
bool raidWaiting = false, raidFooterValid = false;
#endif

void paintRaid() {
  // Double the native crop without smoothing. Older servers send a wider strip.
  const bool native = scene.used == 160 * 84;
  const int width = native ? 160 : 240;
#ifdef KING_146
  // Fit the full encounter inside the round bezel above the highest action row.
  constexpr int outWidth = 184;
  const int height = native ? 97 : 48;
  const int top = petTop + (97 - height) / 2;
  static_assert(petTop + 97 <= navTop - buttonHeight - 3);
#else
  constexpr int outWidth = 320;
  const int height = native ? 168 : 84;
  const int top = 28 + (168 - height) / 2;
#endif
  uint16_t row[outWidth];
#ifndef KING_146
  screen.startWrite();
#endif
  for (int y = 0; y < height; ++y) {
    const auto *line = scene.pixels + (y * (native ? 84 : 63) / height) * width;
    for (int x = 0; x < outWidth; ++x) {
      const unsigned p = line[x * width / outWidth];
      row[x] = (((p >> 5) * 31 / 7) << 11) | ((((p >> 2) & 7) * 9) << 5) | ((p & 3) * 31 / 3);
    }
    screen.pushImage((outWidth == 320 ? 0 : (displayWidth - outWidth) / 2), top + y, outWidth, 1, row);
  }
#ifndef KING_146
  screen.endWrite();
#else
  king146::requestPresent();
#endif
  scene.ready.store(false);
}
#endif

#ifdef LOCAL_CAMP
#include "nearby.h"
#include "nearby_radio.h"
#include "nearby_view.h"
#include "local_camp.h"
#ifdef KING_GAME_146
#include "king_management.h"
#endif
#if defined(WAVESHARE_LCD_2) && !defined(KING_146)
#include "rival_runtime.h"
#include "rival_live_bridge.h"
#include "rival_ui.h"
#endif
#include "clearing.h"
#include "inner_circle_camp.h"
#include "warband_camp.h"

circleCamp::Scene circleScene;
warbandCamp::Scene warbandScene;
const uint16_t *warbandSprites[4]={};
bool circleSceneReady=false;
const uint16_t *circleSprites[4]={};
int careLeaderTouch=-1;

void dungeonParty::prepare(Formation &party) {
  party.prepare(rescue::formation(localCamp::game,localCamp::event,localCamp::remaining));
}

#include "dungeon_scouts.h"
#include "chieftain_combat_scene.h"
#include "tribal_scene.h"
#include "chieftain_panel.h"
#include "inner_circle_panel.h"
#include "rescue_scene.h"
void drawCaptives(uint16_t *row,int y,int tick,int step){
  rescue::paint(row,y,tick,step,localCamp::event,localCamp::game);
}
#include "camp_scene.h"
#include "care_lcd.h"
namespace localCamp {
void careLeader(unsigned leader,const char *action) {
  if (leader>=4 || activation.training.leaderBusy(leader)) return;
  int slot=leader ? activation.training.current().circle.followers[leader-1]+1 : 0;
  if (slot<0 || slot>tribe::slots || (leader && activation.training.occupiedSlot(slot-1))) return;
  const int previous=care::selected;
  care::selected=slot;
  care::react(!strcmp(action,"icpet") ? care::Pet : !strcmp(action,"icberry") ? care::Berry : care::Soup,millis());
  care::selected=previous;
}
} // namespace localCamp
#include "sleep_policy.h"
#include "idle_clock.h"
#include "lcd_maintenance.h"
#include "camp_interlude.h"
#include "anim3_solo.h"
#include "anim6_clips.h"
#include "danger_scene.h"
#include "bedtime.h"
#else
#ifndef CYD_CAMP_KING
// Run the SD scene from a monotonic clock. Reconcile party changes periodically
// and stop at the first decision that needs a shared outcome.
bool playActivity(Snapshot &result, Command &command) {
  const auto &clock = result.player.clock;
  const uint32_t start = millis();
  uint32_t check = 15000;
  uint32_t lastSeconds = UINT32_MAX;
  auto &card = result.player.card;
  auto &lines = result.player.lines;
  const char *end = strchr(lines, '\n');
  const String details(end ? end : "");
  while (!dimmed.load()) {
    uint32_t elapsed = millis() - start;
    if (elapsed >= clock.sync) break;
    if (elapsed >= check) {
      static Snapshot refreshed;
      memset(&refreshed, 0, sizeof(refreshed));
      refreshed.status = request(refreshed, nullptr);
      if (refreshed.status != Status::Wifi && refreshed.status != Status::Offline) {
        refreshed.completed = result.completed;
        result = refreshed;
        return true;
      }
      check = millis() - start + 15000;
      continue;
    }
    const bool journey = elapsed < clock.travel;
    if (journey) {
      const unsigned progress = 100 - ((clock.travel - elapsed) * 100ULL + clock.full - 1) / clock.full;
      card.progress = max(progress, unsigned(card.progress));
      const unsigned p = card.progress;
      strcpy(card.enemy, p >= 18 && p < 29 ? "Hellbat" : p >= 46 && p < 57 ? "Hellhound" :
                         p >= 74 && p < 85 ? "Lava Slime" : "");
    } else if (!card.returning) {
      card.progress = 100;
      strcpy(card.room, clock.bossRoom);
      strcpy(card.enemy, clock.bossEnemy);
    }
    if (!cardRaid.update(card)) break;
    const unsigned seconds = (clock.remaining - elapsed + 999) / 1000;
    if (seconds != lastSeconds) {
      snprintf(lines, sizeof(lines), "%s - %u:%02u%s", journey ? "Journey" :
               card.returning ? "Return" : "Boss", seconds / 60, seconds % 60, details.c_str());
      lastSeconds = seconds;
      xQueueOverwrite(updates, &result);
    }
    if (xQueueReceive(commands, &command, pdMS_TO_TICKS(200)) == pdTRUE) return false;
  }
  command.action[0] = 0;
  return false;
}
#endif

void poll(void *) {
  Command command{};
  bool sent = false;
  uint32_t completed = 0;
  for (;;) {
    static Snapshot result;
    memset(&result, 0, sizeof(result));
    result.status = request(result, sent ? &command : nullptr);
    if (sent) ++completed;
    result.completed = completed;
    xQueueOverwrite(updates, &result);
#ifndef CYD_CAMP_KING
    bool refresh = false;
    while (result.status == Status::Online && result.player.clock.sync && cardRaid.update(result.player.card)) {
      if (!playActivity(result, command)) {
        sent = command.action[0];
        refresh = true;
        break;
      }
      xQueueOverwrite(updates, &result);
    }
    if (refresh) continue;
    if (cardRaid.update(result.player.card)) {
      sent = xQueueReceive(commands, &command, pdMS_TO_TICKS(2000)) == pdTRUE && command.action[0];
      continue;
    }
#endif
#if !defined(CYD_CAMP_KING) || defined(KING_146)
    if (result.status == Status::Online && result.player.onExpedition && !dimmed.load()) {
      sent = watchRaid(command, result) && command.action[0];
      continue;
    }
#endif
    sent = xQueueReceive(commands, &command, pdMS_TO_TICKS(dimmed.load() ? 60000 :
#ifdef CYD_CAMP_KING
        2500
#else
        result.status == Status::Online ? 15000 : 2500
#endif
        )) == pdTRUE &&
           command.action[0];
  }
}

#endif

#ifdef KING_146
int fiveHourLeft = -1, weeklyLeft = -1;
uint32_t usageReceived = 0;

// Advertise the current DHCP lease to the M920. KCU2 still authenticates each update.
void pollUsage() {
  static WiFiUDP udp;
  static WiFiUDP announcer;
  static uint32_t announced;
  static IPAddress bound;
  static uint8_t key[32], challenge[16];
  static uint32_t issued;
  static bool waiting = false;
  const auto *sha = mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
  if (!WiFi.isConnected()) {
    if (bound) udp.stop();
    bound = IPAddress();
    return;
  }
  if (bound != WiFi.localIP()) {
    udp.stop();
    bound = IPAddress();
    Preferences prefs;
    if (!prefs.begin("cyd-ota", true)) return;
    String secret = prefs.getString("key");
    const char domain[] = "Rowanvale usage v2";
    if (!cydOta::validOtaKey(secret) ||
        mbedtls_md_hmac(sha, (const uint8_t*)secret.c_str(), secret.length(),
                        (const uint8_t*)domain, sizeof(domain)-1, key) ||
        !udp.begin(42146)) return;
    bound = WiFi.localIP();
    announced = millis() - 15000;
    waiting = false;
  }
  if (millis() - announced >= 15000) {
    announced = millis();
    uint8_t beacon[52] = {'K','C','B','1'};
    for (int i = 0; i < 4; ++i) beacon[4+i] = bound[i];
    esp_fill_random(beacon+8, 12);
    if (!mbedtls_md_hmac(sha, key, 32, beacon, 20, beacon+20) &&
        announcer.beginPacket(IPAddress(192,168,4,27), 42146)) {
      announcer.write(beacon, sizeof(beacon));
      announcer.endPacket();
    }
    announcer.stop();
  }
  int len = udp.parsePacket();
  if (!len) return;
  uint8_t buf[70], tag[32];
  int n = udp.read(buf, sizeof(buf));
  udp.flush();
  if (len != n || n < 4 || memcmp(buf, "KCU2", 4)) return;
  if (n == 20) {
    esp_fill_random(challenge, sizeof(challenge));
    memcpy(buf + 20, challenge, 16);
    if (mbedtls_md_hmac(sha, key, 32, buf, 36, buf+36)) return;
    issued = millis();
    waiting = true;
    n = 68;
  } else if (n == 54 && waiting && millis()-issued < 5000 &&
             !memcmp(buf+4, challenge, 16) && buf[20] <= 101 && buf[21] <= 101 &&
             !mbedtls_md_hmac(sha, key, 32, buf, 22, tag) &&
             !mbedtls_ct_memcmp(tag, buf+22, 32)) {
    waiting = false;
    int a = buf[20]-1, b = buf[21]-1;
    if (a != fiveHourLeft || b != weeklyLeft) redraw = true;
    fiveHourLeft = a;
    weeklyLeft = b;
    usageReceived = millis();
    buf[0] = 'A';
    if (mbedtls_md_hmac(sha, key, 32, buf, 22, buf+22)) return;
  } else return;
  if (udp.beginPacket(udp.remoteIP(), udp.remotePort())) {
    udp.write(buf, n);
    udp.endPacket();
  }
}
#endif

void provision() {
  static String input;
  static bool overflow = false;
  while (Serial.available()) {
    const char ch = Serial.read();
    if (ch == '\r') continue;
    if (ch != '\n') {
      if (input.length() < 440) input += ch;
      else overflow = true;
      continue;
    }
#if defined(LOCAL_CAMP) && defined(WAVESHARE_LCD_2) && !defined(KING_146)
    if (!overflow && input.startsWith("GV-ID1 ")) {
      game_identity::serialCommand(input, campSeat);
      input = "";
      overflow = false;
      continue;
    }
#endif
#if defined(KING_146) && !defined(KING_GAME_146)
    int a, b;
    char tail;
    if (!overflow && sscanf(input.c_str(), "CODEX1 %3d %3d%c", &a, &b, &tail) == 2 &&
        a >= -1 && a <= 100 && b >= -1 && b <= 100) {
      if (fiveHourLeft != a || weeklyLeft != b) redraw = true;
      fiveHourLeft = a;
      weeklyLeft = b;
      usageReceived = millis();
      Serial.printf("CODEX1 %d %d\n", a, b);
    } else
#else
    if (!overflow && input.startsWith("CAMP-AUTH ")) {
      const String value = input.substring(10);
      const int split = value.indexOf(':');
      Preferences prefs;
      if (split > 0 && split < static_cast<int>(value.length()) - 1 &&
          prefs.begin(configNamespace) && prefs.putString("basic", value) == value.length()) {
        Serial.println("Camp credential saved");
      } else {
        Serial.println("Camp credential could not be saved");
      }
    } else
#endif
    if (!overflow && input.startsWith("CAMP-POWER ")) {
      unsigned bright, dim, seconds;
      char extra;
      Preferences prefs;
      if (sscanf(input.c_str() + 11, "%u %u %u %c", &bright, &dim, &seconds, &extra) == 3 &&
          bright >= 1 && bright <= 100 && dim <= bright && seconds <= 3600 &&
          prefs.begin(configNamespace)) {
        BacklightSettings settings;
        settings.idleSeconds = seconds;
        settings.bright = bright;
        settings.dim = dim;
        if (prefs.putBytes("backlight-v1", &settings, sizeof(settings)) == sizeof(settings)) {
          backlight = settings;
          wakeBacklight();
          setBacklight(false);
          Serial.println("Camp power settings saved");
        } else {
          Serial.println("Camp power settings could not be saved");
        }
      } else {
        Serial.println("Use CAMP-POWER <active %> <idle %, 0 for off> <idle seconds, 0 to disable>");
      }
    } else if (!overflow && input == "CAMP-POWER") {
      Serial.printf("Camp power: active %u%%, dim %u%% after %u seconds, PWM %s\n",
                    backlight.bright, backlight.dim, backlight.idleSeconds, backlightPwm ? "on" : "unavailable");
    } else if (!overflow && input == "CAMP-STATUS") {
#ifdef WAVESHARE_LCD_2
      Wire.beginTransmission(0x15);
      Serial.printf("LCD-2 %s seat %u, touch ACK %d, PSRAM %u, portal %d, Wi-Fi %d\n",
                    petLabel, campSeat, Wire.endTransmission() == 0, ESP.getPsramSize(),
                    wifi.getConfigPortalActive(), WiFi.status() == WL_CONNECTED);
#endif
#ifdef KING_146
      Serial.printf("King SYS_EN=%d PWR=%d\n", digitalRead(king146::systemEnable), digitalRead(king146::powerKey));
      Serial.println("King rotation fixed at 180 degrees with 3 degrees CCW trim");
      Serial.printf("King IP %s, OTA %s\n", WiFi.localIP().toString().c_str(),
                    cydOta::otaActive ? "active" : (cydOta::otaProvisioned ? "inactive" : "unconfigured"));
      Wire.beginTransmission(0x53);
      Serial.printf("King 1.46 QSPI initialized, SPD2010 touch %s, Wi-Fi %s, portal %s\n",
                    Wire.endTransmission() == 0 ? "detected" : "missing",
                    WiFi.status() == WL_CONNECTED ? "connected" : "offline",
                    wifi.getConfigPortalActive() ? "active" : "inactive");
#endif
#ifdef LOCAL_CAMP
      Serial.printf("Local tribe %d, save %s, IP %s, OTA %s\n", localCamp::game.party(),
                    localCamp::blocked ? "blocked" : "ready", WiFi.localIP().toString().c_str(),
                    cydOta::otaActive ? "active" : (cydOta::otaProvisioned ? "inactive" : "unconfigured"));
#elif defined(KING_146)
      Serial.printf("Rowanvale Codex 5h %d weekly %d, admin disabled\n", fiveHourLeft, weeklyLeft);
#else
      if (snapshot.status == Status::Online) {
        Serial.printf("Camp online: %s, seat %u, %u actions\n", snapshot.player.name,
                      campSeat, snapshot.player.count);
      } else {
        Serial.printf("Camp not connected: state %u\n", static_cast<unsigned>(snapshot.status));
      }
#endif
    }
    input = "";
    overflow = false;
  }
}

int wrapAt(const String &text, int columns) {
  if (text.length() <= columns) return text.length();
  const int space = text.lastIndexOf(' ', columns);
  return space > 0 ? space : columns;
}

struct ButtonPosition {
  int x, y;
  int width;
  constexpr ButtonPosition(int x, int y, int width = buttonWidth) : x(x), y(y), width(width) {}

  int height() const {
#ifdef KING_146
    if (y == navTop) return 23;
#endif
    return buttonHeight;
  }

  bool contains(int touchX, int touchY) const {
    return touchX >= x && touchX < x + width &&
           touchY >= y && touchY < y + height();
  }
};

constexpr int centeredButtonLeft = (displayWidth - buttonWidth) / 2;
#if defined(KING_146)
constexpr ButtonPosition previousButton{61, navTop, 35};
constexpr ButtonPosition infoButton{99, infoTop, 42};
constexpr ButtonPosition nextButton{144, navTop, 35};
#elif defined(CYD_CAMP_KING)
constexpr ButtonPosition previousButton{buttonLeft, navTop, 55};
constexpr ButtonPosition infoButton{91, infoTop, 58};
constexpr ButtonPosition nextButton{153, navTop, 55};
#else
constexpr ButtonPosition previousButton{buttonLeft, navTop};
constexpr ButtonPosition nextButton{buttonLeft + buttonPitch, navTop};
constexpr ButtonPosition infoButton{centeredButtonLeft, infoTop};
#endif

int actionsOnPage(const Player &player) {
#ifdef LOCAL_CAMP
  if (localCamp::chiefScreen) return player.count;
#ifdef KING_GAME_146
  if (player.count==4 && !strcmp(player.options[3].action,"rescueopen")) return 4;
  if (player.count==3 && !strcmp(player.options[0].action,"circleopen")) return 3;
#endif
  if (player.count==3 && (!strcmp(player.options[1].action,"shop") ||
                          !strcmp(player.options[2].action,"chief") ||
                          !strcmp(player.options[2].action,"chiefback"))) return 3;
#endif
  return min(visibleOptions, static_cast<int>(player.count) - page * visibleOptions);
}

bool hasNextPage(const Player &player) {
#ifdef LOCAL_CAMP
#ifdef KING_GAME_146
  if (player.count==4 && !strcmp(player.options[3].action,"rescueopen")) return false;
#endif
  if (localCamp::chiefScreen || actionsOnPage(player)==3) return false;
#endif
  return (page + 1) * visibleOptions < player.count;
}

#ifdef KING_GAME_146
void kingDrawButton(kingMenuView::Rect r,const char *label);
bool kingRescueCampMenu(const Player &p) {
  return p.count==4 && !strcmp(p.options[0].action,"circleopen") &&
         !strcmp(p.options[3].action,"rescueopen");
}
void kingButton(kingGameView::Rect r,const char *label,bool danger=false) {
  auto &out=king146::native;
  const auto box=kingGameView::nativeRect(r);
  const uint16_t color=danger ? 0x9822 : 0x2949;
  out.fillRoundRect(box.x,box.y,box.w,box.h,9,color);
  out.drawRoundRect(box.x,box.y,box.w,box.h,9,danger ? 0xfeb0 : 0xad85);
  out.setTextColor(0xffda);
  String rest(label);
  String lines[2];
  const int maxLines=r.h>=34 ? 2 : 1;
  const int maxWidth=box.w-12;
  int n=0;
  while (rest.length() && n<maxLines) {
    unsigned split=rest.length();
    while(split>1 && out.textWidth(rest.substring(0,split),2)>maxWidth) --split;
    if(split<rest.length()) {
      if(n==maxLines-1) {
        while(split>1 && out.textWidth(rest.substring(0,split)+"...",2)>maxWidth) --split;
        lines[n++]=rest.substring(0,split)+"...";
        break;
      }
      int space=rest.lastIndexOf(' ',split);
      if(space>0) split=space;
    }
    lines[n++]=rest.substring(0,split);
    rest.remove(0,split);
    rest.trim();
  }
  const int top=box.y+(box.h-n*16)/2;
  for(int i=0;i<n;++i) out.drawCentreString(lines[i],box.x+box.w/2,top+16*i,2);
}

void kingCampControls() {
  const auto &player=snapshot.player;
  auto &out=king146::native;
  using namespace kingGameView;
  out.fillRect(0,0,nativeSize,nativeEdge(sceneTop),panel);
  out.setTextColor(0xffda);
  out.drawCentreString("Rowanvale",nativeSize/2,nativeEdge(15),4);
  out.fillRect(nativeEdge(129),nativeEdge(35),nativeEdge(62),2,0xad85);
  out.fillRect(0,nativeEdge(sceneBottom),nativeSize,nativeSize-nativeEdge(sceneBottom),panel);
  if (localCamp::fighting()) {
    out.drawCentreString("Defend the camp!",nativeSize/2,nativeEdge(250),4);
    return;
  }
  if (kingRescueCampMenu(player)) {
    for (int i=0;i<4;++i) kingDrawButton(kingMenuView::campAction(i),player.options[i].label);
    return;
  }
  const int count=actionsOnPage(player);
  for(int i=0;i<count;++i) {
    const int option=page*visibleOptions+i;
    if(option<0 || option>=int(player.count)) continue;
    kingButton(kingGameView::action(i,count),player.options[option].label,
               !strcmp(player.options[option].action,"danger"));
  }
  if(page>0) kingButton(kingGameView::navigation(0),"Prev");
  if(infoPages>1) kingButton(kingGameView::navigation(1),"Info");
  if(hasNextPage(player)) kingButton(kingGameView::navigation(2),"More");
}
#endif

ButtonPosition actionPosition(int column, int count) {
  int top = actionTop;
#ifdef LOCAL_CAMP
  if (localCamp::chiefScreen && count>=3) {
    const int pitch = 320/count;
    return {pitch*column+2,top,pitch-4};
  }
  if(count==3) return {4+column*106,top,100};
#endif
#ifdef KING_146
  // Reserve the lower arc only when navigation is visible.
  if (page || hasNextPage(snapshot.player) || infoPages > 1) top = navTop - buttonHeight - 3;
#endif
  return {count == 1 ? centeredButtonLeft : buttonLeft + column * buttonPitch, top};
}


void button(ButtonPosition position, const char *label) {
  const int x = position.x, y = position.y;
  const int width = position.width;
  const int height = position.height();
  screen.fillRoundRect(x, y, width, height, 5, 0x2149);
  screen.drawRoundRect(x, y, width, height, 5, 0x6B6D);
  screen.setTextColor(TFT_WHITE, 0x2149);
  constexpr int lineHeight = 8;
  const int columns = (width - 8) / 6;
  constexpr int maxRows = (buttonHeight - 8) / lineHeight;
  String rows[maxRows];
  String remaining(label);
  int count = 0;
  while (remaining.length() && count < maxRows) {
    const int split = wrapAt(remaining, columns);
    if (count == maxRows - 1 && split < remaining.length()) {
      rows[count++] = remaining.substring(0, columns - 3) + "...";
      break;
    }
    rows[count++] = remaining.substring(0, split);
    remaining.remove(0, split);
    remaining.trim();
  }
  const int top = y + (height - count * lineHeight) / 2;
  for (int row = 0; row < count; ++row) {
    screen.drawCentreString(rows[row], x + width / 2, top + row * lineHeight, 1);
  }
}

int statusTextPage(const char *lines, int top, int page, int bottom = statusBottom, int columns = textColumns) {
  const int rows = (bottom - top) / 11;
  int row = 0;
  while (*lines) {
    const char *end = strchr(lines, '\n');
    if (!end) break;
    String text(lines, end - lines);
    lines = end + 1;
    while (text.length()) {
      const int split = wrapAt(text, columns);
      if (row / rows == page) {
        const int textLeft = displayHeight == 240 ? (displayWidth - textColumns * 6) / 2 : 8;
        screen.drawString(text.substring(0, split), textLeft, top + (row % rows) * 11, 1);
      }
      ++row;
      text.remove(0, split);
      text.trim();
    }
  }
  return max(1, (row + rows - 1) / rows);
}

void drawScene(int availableHeight, bool fullScene) {
  // Use the resting silhouette as the scale reference. Weapon swings can have much wider bounds.
  // Use Cat's original sword clearance to set the reference size for both portraits.
  constexpr int maxIdleHeight = (displayWidth / 2) * 19 / (62 - 17);
  const int baseIdleHeight = min(availableHeight * 19 / 48, maxIdleHeight);
#if defined(LOCAL_CAMP)
  const int idleHeight = clearing::leaderHeight;
#elif defined(KING_146)
  const int idleHeight = (5 * baseIdleHeight + 2) / 4;
#elif defined(CYD_CAMP_KING)
  const int idleHeight = baseIdleHeight;
#else
  const int idleHeight = (3 * baseIdleHeight + 1) / 2;
#endif
  const int width = petArtWidth * idleHeight / petIdleHeight;
#ifdef LOCAL_CAMP
  bool attack=localCamp::fighting() && !localCamp::blocked;
  int elapsed=attack?int(millis()-localCamp::phaseAt):0;
  const bool chiefAway = !localCamp::chiefAvailable();
  const bool circleActive=localCamp::saveMode==chief_activation::Mode::Active;
  unsigned appointed=0;
  if (circleActive)
    for (auto slot : localCamp::activation.training.current().circle.followers)
      if (slot!=inner_circle::vacant) ++appointed;
  clearing::prepare(millis(),attack || care::holdScouts(),chiefAway,false,localCamp::scoutAvailable,
                    circleActive,appointed,localCamp::scoutArt);
  clearing::live = clearing::live && !localCamp::roster &&
    !localCamp::chiefScreen && !localCamp::openingChief && snapshot.status == Status::Online;
  if (attack) clearing::live=false;
  if (clearing::live) care::prepare(millis());
  interlude::prepare(millis(), clearing::live && !nearby::visible && !care::down &&
    !care::menu && !care::motion.fall && !care::motion.side && !care::walks[0].duration &&
    !care::holdScouts() && !wifi.getConfigPortalActive(), care::cx, care::cy);
  anim3::prepare(clearing::live && interlude::scene==interlude::Quiet && !nearby::visible &&
    !care::down && !care::menu && !care::motion.side && !care::holdScouts() &&
    !life::event && life::focus<0 && !wifi.getConfigPortalActive());
  if(clearing::live) clearing::walk(care::cx,care::cy,
    care::dragging?care::selected:-1,care::motion.fall!=0);
  const bool circleVisible=clearing::live && localCamp::saveMode==chief_activation::Mode::Active;
  const bool tribalAway=circleVisible && localCamp::activation.training.tribalBusy();
  if (circleVisible) {
    const auto &session=localCamp::activation.training;
    const auto &roster=session.current().circle;
    circleCamp::Leader leaders[4];
    const uint32_t now=millis();
    unsigned recruits[4]={};
    uint64_t earned=0;
    for (unsigned i=0;i<4;++i) {
      const auto band=warband::project(session,i);
      recruits[i]=band.recruits;
      earned=chieftain::sumPractice(earned,band.practice);
      const int bandId=circleCamp::roleScoutId(roster.roles[i],40);
      warbandSprites[i]=nullptr;
      if (bandId>=40 && bandId<58) {
        const auto &clip=clearing::clips[bandId-40];
        if (clip.frames && clip.count>0) warbandSprites[i]=clip.frames[(now/100)%clip.count];
      }
      const int slot=i ? (roster.followers[i-1]==inner_circle::vacant ? -1 : int(roster.followers[i-1])+1) : 0;
      leaders[i].slot=slot;
      leaders[i].role=roster.roles[i];
      leaders[i].activity=session.leaderActivity(i);
      leaders[i].patrol=session.world().leader==i && !session.tribalBusy() && !session.worldRecovery(i);
      leaders[i].progress=session.leaderProgressAt(i,localCamp::monoSeconds());
      circleSprites[i]=nullptr;
      if (i && slot>0) {
        const int fallback=slot<=tribe::slots ? localCamp::scoutArt(slot-1) : 40;
        const int id=circleCamp::roleScoutId(roster.roles[i],fallback);
        if (id>=40 && id<58) {
          const auto &clip=clearing::clips[id-40];
          if (clip.frames && clip.count>0) circleSprites[i]=clip.frames[(now/100)%clip.count];
        }
      }
    }
    warbandScene.prepare(now,recruits,earned);
    circleScene.prepare(now,leaders,care::cx,care::cy,clearing::stride,!circleSceneReady);
  }
  circleSceneReady=circleVisible;
  const int drift = circleVisible ? circleScene.position[0].x-160 : clearing::live ? care::cx-160 : 0;
#else
  const int drift = 0;
#endif
  int height = petArtHeight * idleHeight / petIdleHeight;
  // Use the same ground line for both models in each portrait layout.
#ifndef LOCAL_CAMP
  constexpr int groundY = 204;
  const int groundInset = (11 * baseIdleHeight + 18) / 19 + 1;
  const int groundLine = min(groundY, petTop + availableHeight - groundInset);
#endif
#if defined(KING_146) && !defined(KING_GAME_146)
  // The backdrop transitions to grass below the tents. Anchor every frame there.
  const int top = kingFeet - (petIdleFeet * height + petArtHeight - 1) / petArtHeight;
#elif defined(CYD_CAMP_KING)
  const int top = groundLine - petIdleFeet * idleHeight / petIdleHeight;
#else
#ifdef LOCAL_CAMP
  const int feetY = circleVisible ? circleScene.position[0].y : clearing::live ? care::cy : petTop + availableHeight - 9;
#else
  constexpr int portraitDrop = 8;
  const int feetY = groundLine + portraitDrop;
#endif
  // Align the last resting pixel row after nearest-neighbor scaling rounds the frame height.
  const int top = feetY - (petIdleFeet * height + petArtHeight - 1) / petArtHeight;
#endif
#ifdef CYD_PET_CAT
  constexpr int portraitAnchorX = 24;  // Torso center in Cat's source frame.
#else
  constexpr int portraitAnchorX = petIdleCenterX;
#endif
  const int left = max(0, displayWidth / 2 + drift - portraitAnchorX * idleHeight / petIdleHeight);
#ifdef LOCAL_CAMP
  const int startX = 0, endX = displayWidth;
#else
  const int startX = fullScene ? 0 : max(0, left);
  const int endX = fullScene ? displayWidth : min(displayWidth, left + width);
#endif
  const int portraitStartY = max(top, petTop);
  const int portraitEndY = min(top + height, petTop + availableHeight);
#ifdef LOCAL_CAMP
  // Always repaint on entry. During animation keep static scenery off the SPI bus.
  constexpr int sceneStorageHeight =
#ifdef KING_GAME_146
    kingGameView::headerRow;
#else
    actionTop;
#endif
  static auto *previous = static_cast<uint16_t *>(ps_calloc(displayWidth * sceneStorageHeight, sizeof(uint16_t)));
  const int startY = (clearing::live || fullScene) ? 0 : petTop;
  const int endY =
#ifdef KING_GAME_146
    king146::campView ? kingGameView::headerRow :
#endif
    fullScene ? displayHeight : petTop + availableHeight;
#else
  const int startY = fullScene ? 0 : portraitStartY;
  const int endY = fullScene ? displayHeight : portraitEndY;
#endif
  const auto *art = petArt[idleStep];
#ifdef LOCAL_CAMP
  const chiefVisual::Sprite equipped(art,petArtWidth,petArtHeight,petIdleHeight,petIdleFeet,
    portraitAnchorX,left+portraitAnchorX*idleHeight/petIdleHeight,feetY,idleHeight,localCamp::chiefEquipment());
#endif
  const auto *background = snapshot.player.onExpedition ? dungeonBackdrop : campBackdrop;
  uint16_t row[displayWidth];
#ifndef KING_146
  screen.startWrite();
#endif
  for (int y = startY; y < endY; ++y) {
#ifdef LOCAL_CAMP
    if (y >=
#ifdef KING_GAME_146
        (king146::campView ? kingGameView::headerRow : actionTop)
#else
        actionTop
#endif
       ) continue;
    life::landscape(row,y);
    if (circleVisible && !attack) warbandScene.paintScenery(row,y,life::art::data);
    if(attack) defense::paint(row,y,elapsed);
    else {
#else
    const int bgY = y * 160 / displayHeight;
    const auto *backdrop = background + bgY * backdropWidth * 2;
#endif
    const bool onPortraitRow = y >= portraitStartY && y < portraitEndY;
    for (int x = startX; x < endX; ++x) {
#ifndef LOCAL_CAMP
      const int backdropOffset = x & ~1;
      uint16_t pixel = backdrop[backdropOffset] |
                       (static_cast<uint16_t>(backdrop[backdropOffset + 1]) << 8);
#else
      uint16_t pixel = row[x];
      const int dy = y - feetY;
      if (!chiefAway && abs(dy) <= 2 && abs(x - displayWidth / 2 - drift) < 14 - dy * dy * 2)
        pixel = (pixel & 0xf7de) >> 1;
#endif
      int sx=x, sy=y;
#ifdef LOCAL_CAMP
      if (clearing::live && care::motion.fall>=24 && (!care::dragging || care::selected)) {
        int pivot=feetY-21;
        sx-=care::cx; sy-=pivot;
        care::rotate(sx,sy,care::motion.fall);
        sx+=care::cx; sy+=pivot;
      }
      if (!chiefAway || (circleVisible && !tribalAway)) {
        auto c=equipped.pixel(sx,sy);
        if (chiefAway && c!=petTransparent) c=uint16_t(((c & 0xf7de)>>1)|0x2104);
        if(c!=petTransparent) pixel=c;
      }
#else
      if (onPortraitRow && x >= left && x < left + width) {
        const int sourceRow = (sy - top) * petArtHeight / height;
        const int sourceColumn = (sx - left) * petArtWidth / width;
        const uint16_t spritePixel = pgm_read_word(art + sourceRow * petArtWidth + sourceColumn);
        if (spritePixel != petTransparent) pixel = spritePixel;
      }
#endif
      row[x - startX] = pixel;
    }
#ifdef LOCAL_CAMP
    if (circleVisible) circleCamp::campTrophies(row,y,
      living_legendary::trophies(localCamp::activation.training.legendRecords()));
    if (circleVisible && !attack) circleCamp::campShield(row,y,localCamp::activation.training.world().readiness);
    if (circleVisible && !tribalAway) warbandScene.paint(row,y,warbandSprites);
    clearing::paint(row,y,anim6::scout);
    if (circleVisible && !tribalAway) circleScene.paint(row,y,circleSprites);
    if (circleVisible) warbandScene.paintTier(row,y);
    if (!chiefAway) {
      if(interlude::scene==interlude::Quiet) life::effects(row,y);
      else interlude::paint(row,y);
    }
    care::overlay(row,y);
    }
    if (previous) {
      auto *last = previous + y * displayWidth;
      int first = 0, end = displayWidth;
      if (!fullScene) {
        while (first < end && row[first] == last[first]) ++first;
        while (end > first && row[end-1] == last[end-1]) --end;
      }
      if (first < end) {
        memcpy(last + first, row + first, (end - first) * sizeof(uint16_t));
        screen.pushImage(first, y, end - first, 1, row + first);
      }
      continue;
    }
#endif
    screen.pushImage(startX, y, endX - startX, 1, row);
  }
#ifndef KING_146
  screen.endWrite();
#endif
#ifdef KING_GAME_146
  king146::requestPresent();
#endif
}

#ifdef KING_146
void drawAllowance(int y, const char *title, int left, uint16_t accent) {
  char label[24];
  if (left < 0) snprintf(label, sizeof(label), "%s   --", title);
  else snprintf(label, sizeof(label), "%s   %d%% left", title, left);
  screen.setTextColor(0x1061);
  screen.drawCentreString(label, 121, y + 1, 2);
  screen.setTextColor(0xffda);
  screen.drawCentreString(label, 120, y, 2);
  screen.fillRoundRect(59, y + 17, 122, 7, 3, panel);
  if (left > 0) screen.fillRect(60, y + 18, (120 * left + 50) / 100, 5, left <= 10 ? 0xfb48 : accent);
}

void drawWoodSign(String name) {
  if (name.length() > 16) name = name.substring(0, 13) + "...";
  constexpr uint16_t edge = 0x20c2, grain = 0x51c3, wood = 0x82e5, gold = 0xe54a;
  // Stepped corners, a sunlit bevel and a dark lower lip.
  screen.fillRect(62, 15, 116, 22, edge);
  screen.fillRect(59, 18, 122, 16, edge);
  screen.fillRect(64, 17, 112, 17, wood);
  screen.fillRect(61, 20, 118, 12, wood);
  screen.fillRect(64, 17, 112, 2, gold);
  screen.fillRect(64, 32, 112, 2, grain);
  screen.fillRect(71, 20, 23, 1, grain);
  screen.fillRect(138, 30, 19, 1, grain);
  screen.fillRect(98, 30, 8, 1, grain);
  for (int x : {64, 172}) {
    screen.fillRect(x, 24, 4, 5, edge);
    screen.fillRect(x, 24, 3, 3, gold);
    screen.drawPixel(x, 24, 0xffda);
  }
  screen.setTextColor(edge);
  screen.drawCentreString(name, 121, 23, 1);
  screen.setTextColor(0xffda);
  screen.drawCentreString(name, 120, 22, 1);
  screen.setTextColor(TFT_WHITE, panel);
}
#endif

#ifdef LOCAL_CAMP
uint32_t chiefPortraitAt = 0, chiefFrameAt = 0;
const char *circleRoleName(inner_circle::Archetype role) {
  using inner_circle::Archetype;
  switch (role) {
    case Archetype::Melee: return "MELEE";
    case Archetype::Ranged: return "RANGED";
    case Archetype::Stealth: return "STEALTH";
    case Archetype::Magic: return "MAGIC";
    default: return "UNCHOSEN";
  }
}
const uint16_t *circlePortraitScout(unsigned pos) {
  if (!pos || pos>=4) return nullptr;
  const auto &roster=localCamp::activation.training.current().circle;
  const int slot=roster.followers[pos-1];
  if (slot<0 || (slot>=tribe::slots && !inner_circle::isRecruit(slot))) return nullptr;
  const int fallback=slot<tribe::slots ? localCamp::scoutArt(slot) : 40;
  const int id=circleCamp::roleScoutId(roster.roles[pos],fallback);
  if (id<40 || id>=58) return nullptr;
  const auto &clip=clearing::clips[id-40];
  return clip.frames && clip.count>0 ? clip.frames[(millis()/100)%clip.count] : nullptr;
}
void paintCirclePortrait(uint16_t *row,int y,unsigned pos,const chiefVisual::Sprite &chief,
                         const inner_circle_panel::Portrait &portrait) {
  if (pos>=4 || y<60 || y>=122) return;
  const auto role=localCamp::activation.training.current().circle.roles[pos];
  portrait.paint(row,y);
  if (!pos) {
    chief.paint(row,y,42,106);
    circleCamp::chiefWeapon(row,y,74,119,role);
  }
}
void drawCirclePortrait(uint32_t now) {
  const unsigned pos=localCamp::circlePosition;
  const uint16_t *scout=circlePortraitScout(pos);
  const inner_circle_panel::Portrait portrait(scout);
  const chiefVisual::Sprite chief(petArt[idleStep],petArtWidth,petArtHeight,petIdleHeight,petIdleFeet,
    campSeat==2?24:petIdleCenterX,74,119,48,localCamp::chiefEquipment());
  uint16_t row[320];
  screen.startWrite();
  for (int y=60;y<122;++y) {
    paintCirclePortrait(row,y,pos,chief,portrait);
    screen.pushImage(42,y,64,1,row+42);
  }
  screen.endWrite();
  chiefPortraitAt=now;
#ifdef KING_GAME_146
  king146::requestPresent();
#endif
}
#ifdef KING_GAME_146
void kingWorldControls() {
  auto &out=king146::native;
  out.fillScreen(TFT_BLACK);
  out.fillCircle(206,206,204,panel);
  out.setTextColor(0xffda);
  out.drawCentreString("CAMP READINESS",206,54,4);
  out.setTextColor(TFT_WHITE);
  out.drawCentreString("TRIBE SHIELD",206,92,2);
  const auto &world=localCamp::activation.training.world();
  // Draw the shield directly in native coordinates to keep its edges straight.
  for (int y=139;y<222;++y) {
    const int half=y<193 ? 33 : (222-y)*33/29;
    out.drawFastHLine(125-half,y,2*half,0xff45);
    if (half>3 && y>142 && y<218)
      out.drawFastHLine(128-half,y,2*half-6,
        y>=218-int(world.readiness*72/100) ? 0x76e5 : 0x2149);
  }
  out.setTextColor(TFT_WHITE);
  out.drawCentreString(String(world.readiness)+"%",125,230,2);
  out.drawCentreString(world.leader<4 ? "PATROL ACTIVE" : "NO PATROL",125,251,2);
  const char *labels[]={"PATROL","RECORDS","BACK"};
  for (int i=0;i<3;++i) {
    const auto &r=kingWorldView::actions[i];
    out.fillRoundRect(r.x,r.y,r.w,r.h,9,0x2949);
    out.drawRoundRect(r.x,r.y,r.w,r.h,9,0xad85);
    out.setTextColor(0xffda);
    out.drawCentreString(labels[i],r.x+r.w/2,r.y+14,2);
  }
}
#endif
#ifdef KING_GAME_146
void kingDrawFit(const String &input,int center,int y,int width,uint16_t color) {
  auto &out=king146::native;
  String text=input;
  int font=2;
  if (out.textWidth(text,font)>width) font=1;
  if (out.textWidth(text,font)>width) {
    while (text.length() && out.textWidth(text+"...",font)>width) text.remove(text.length()-1);
    text+="...";
  }
  out.setTextColor(color);
  out.drawCentreString(text,center,y,font);
}
void kingDrawButton(kingMenuView::Rect r,const char *label) {
  auto &out=king146::native;
  out.fillRoundRect(r.x,r.y,r.w,r.h,8,0x2949);
  out.drawRoundRect(r.x,r.y,r.w,r.h,8,0xad85);
  kingDrawFit(label,r.x+r.w/2,r.y+(r.h-16)/2,r.w-10,0xffda);
}
void kingRescueControls() {
  auto &out=king146::native;
  const auto r=localCamp::activation.training.rescueAt(localCamp::monoSeconds());
  using P=rescue_recruitment::Phase;
  out.fillScreen(TFT_BLACK);
  out.fillCircle(206,206,204,panel);
  kingDrawFit("DUNGEON RESCUE",206,48,250,0xffda);
  // The existing dungeon backdrop is stored as 120 by 160 little-endian RGB565.
  uint16_t row[236];
  for (int y=0;y<124;++y) {
    const int sy=y*160/124;
    for (int x=0;x<236;++x) {
      const int at=(sy*backdropWidth+x*backdropWidth/236)*2;
      row[x]=dungeonBackdrop[at] | (uint16_t(dungeonBackdrop[at+1])<<8);
    }
    out.pushImage(88,108+y,236,1,row);
  }
  kingDrawFit(r.phase==P::Journey ? "Following the trail" :
              r.phase==P::Captive ? "A goblin is trapped" : "Bringing the goblin home",
              206,77,260,TFT_WHITE);
  if (r.phase==P::Captive) kingDrawButton(kingMenuView::freeGoblin(),"FREE GOBLIN");
  else kingDrawFit(String(r.remaining)+"s remaining",206,264,220,0xffda);
}
struct KingCircleFrame {
  char title[64],detail[64],hint[64];
  inner_circle::Archetype role;
  unsigned count;
};
KingCircleFrame kingCircleFrame{};
void kingCircleControls() {
  auto &out=king146::native;
  const auto &f=kingCircleFrame;
  out.fillScreen(TFT_BLACK);
  out.fillCircle(206,206,204,panel);
  kingDrawFit(f.title,206,48,250,0xffda);
  out.fillRoundRect(72,104,130,178,10,0x2149);
  out.drawRoundRect(72,104,130,178,10,0xad85);
  uint16_t row[320];
  const unsigned pos=localCamp::circlePosition;
  const inner_circle_panel::Portrait portrait(circlePortraitScout(pos));
  const chiefVisual::Sprite chief(petArt[idleStep],petArtWidth,petArtHeight,petIdleHeight,petIdleFeet,
    campSeat==2?24:petIdleCenterX,74,119,48,localCamp::chiefEquipment());
  for (int y=0;y<76;++y) {
    std::fill_n(row,320,pixelUi::background);
    const int sy=60+y*62/76;
    if (localCamp::circleMenu==localCamp::CircleMenu::Manage)
      paintCirclePortrait(row,sy,pos,chief,portrait);
    else inner_circle_panel::icon(row,sy,f.role);
    uint16_t scaled[82];
    for (int x=0;x<82;++x) scaled[x]=row[42+x*64/82];
    out.pushImage(96,118+y,82,1,scaled);
  }
  kingDrawFit(f.detail,137,202,118,TFT_WHITE);
  kingDrawFit(f.hint,137,223,118,TFT_WHITE);
  kingDrawFit(inner_circle_panel::roleName(f.role),137,247,118,0xffda);
  for (unsigned i=0;i<f.count && i<4;++i)
    kingDrawButton(kingMenuView::circleAction(i),snapshot.player.options[i].label);
  kingDrawButton(kingMenuView::back(),"BACK");
}
void kingTribeControls() {
  auto &out=king146::native;
  const auto &player=snapshot.player;
  out.fillScreen(TFT_BLACK);
  out.fillCircle(206,206,204,panel);
  kingDrawFit("TRIBE",206,46,180,0xffda);
  const auto heading=kingMenuView::lineAt(player.lines,0);
  if (heading.text) kingDrawFit(String(heading.text,heading.length),206,77,250,TFT_WHITE);
  for (int i=0;i<kingMenuView::rowsPerPage;++i) {
    const auto line=kingMenuView::lineAt(player.lines,1+infoPage*kingMenuView::rowsPerPage+i);
    if (!line.text) break;
    const int y=112+i*49;
    out.fillRoundRect(76,y,260,45,7,0x2149);
    String text(line.text,line.length);
    int split=text.length();
    while (split>0 && out.textWidth(text.substring(0,split),2)>244) --split;
    if (split<int(text.length())) {
      const int space=text.lastIndexOf(' ',split);
      if (space>0) split=space;
    }
    kingDrawFit(text.substring(0,split),206,y+5,244,TFT_WHITE);
    text.remove(0,split); text.trim();
    if (text.length()) kingDrawFit(text,206,y+24,244,0xffda);
  }
  for (unsigned i=0;i<player.count && i<3;++i)
    kingDrawButton(kingMenuView::tribeAction(i,player.count),player.options[i].label);
  if (infoPages>1) {
    if (infoPage>0) kingDrawButton(kingMenuView::previous(),"PREV");
    if (infoPage+1<infoPages) kingDrawButton(kingMenuView::next(),"NEXT");
    kingDrawFit(String(infoPage+1)+"/"+infoPages,206,355,70,0xffda);
  }
}
#endif
void drawCirclePanel(const Player &player) {
#ifdef KING_GAME_146
  if (localCamp::circleMenu==localCamp::CircleMenu::World) {
    screen.fillScreen(panel);
    king146::paintSecondary=kingWorldControls;
    return;
  }
#endif
  chiefFrameAt=0; // A later fight view must rebuild its own frozen formation.
  using localCamp::CircleMenu;
  const auto &roster=localCamp::activation.training.current().circle;
  const unsigned pos=localCamp::circlePosition;
  char position[24], detail[32], hint[40];
  if (!pos) snprintf(position,sizeof position,"CHIEF");
  else snprintf(position,sizeof position,"LIEUTENANT %u",pos);
  const char *title="INNER CIRCLE";
  const char *line="FOUR LEADERS";
  const char *help="CHOOSE A POSITION";
  auto role=inner_circle::Archetype::Unchosen;
  switch (localCamp::circleMenu) {
    case CircleMenu::Rivals: {
      // The UI publishes these three bounded lines with its touch options.
      strcpy(position,"RIVAL TRIBES");
      strcpy(detail,"RIVALS"); strcpy(hint,"");
      sscanf(player.lines,"%23[^\n]\n%31[^\n]\n%39[^\n]",position,detail,hint);
      title=position; line=detail; help=hint;
      break;
    }
    case CircleMenu::World: {
      title="CAMP READINESS"; line="TRIBE SHIELD";
      const auto &world=localCamp::activation.training.world();
      help=world.leader<4 ? "PATROL ACTIVE" : "NO PATROL";
      break;
    }
    case CircleMenu::Records: {
      const auto &session=localCamp::activation.training;
      title="TRIBE RECORDS";
      snprintf(detail,sizeof detail,"INTERCEPTS %u",unsigned(session.interceptions())); line=detail;
      snprintf(hint,sizeof hint,"DEFENSES %u",unsigned(session.defenses())); help=hint;
      break;
    }
    case CircleMenu::Trophies: {
      static constexpr const char *names[]={"ASH SCALE","IRON CREST","MOON ANTLER"};
      const unsigned i=localCamp::trophyPosition;
      const auto &r=localCamp::activation.training.legendRecords();
      title="CAMP TROPHIES"; line=names[i];
      snprintf(hint,sizeof hint,r.wins[i] ? "VICTORIES %u" : "LOCKED",unsigned(r.wins[i]));
      help=hint; break;
    }
    case CircleMenu::Pick: {
      title="CHOOSE A SCOUT";
      const int slot=localCamp::circleFollower;
      snprintf(detail,sizeof detail,"SCOUT %02d",slot+1);
      const int id=slot>=0 ? localCamp::scoutArt(slot) : 0;
      snprintf(hint,sizeof hint,"%s",id>=40 && id<40+int(sizeof(tribe::classes)/sizeof(tribe::classes[0]))
               ? tribe::classes[id-40] : "TRAINED SCOUT");
      for (char *c=hint; *c; ++c) if (*c>='a' && *c<='z') *c=char(*c-'a'+'A');
      line=detail; help=hint; break;
    }
    case CircleMenu::Role:
      title="CHOOSE ARCHETYPE"; line=position; help="PERMANENT CHOICE"; break;
    case CircleMenu::Confirm:
      title="CONFIRM CHOICE"; role=localCamp::circleRole;
      line=circleRoleName(role); help="CANNOT BE CHANGED"; break;
    case CircleMenu::Manage: {
      title="LEADER ACTIVITIES"; line=position; role=roster.roles[pos];
      const auto &session=localCamp::activation.training;
      if (session.worldRecovery(pos)) { help="RECOVERING"; break; }
      if (session.world().leader==pos && !session.tribalBusy()) {
        help="ON PATROL";
        break;
      }
      switch (session.leaderActivity(pos)) {
        case chieftain::Activity::Training: help="TRAINING"; break;
        case chieftain::Activity::Mentoring: help="MENTORING"; break;
        case chieftain::Activity::Duel: help="DUELING"; break;
        case chieftain::Activity::Warleading: help="BATTLE"; break;
        case chieftain::Activity::DuelRecovery:
        case chieftain::Activity::WarRecovery: help="RESTING"; break;
        default: {
          if (session.tribalBusy()) {
            help=session.tribalState().phase==tribal_combat::Phase::Recovering
              ? "TRIBE RESTING" : "TRIBAL BATTLE";
            break;
          }
          const auto result=session.leaderResult(pos);
          const auto band=warband::project(session,pos);
          const char *status=result==chieftain::CombatResult::DuelWon || result==chieftain::CombatResult::WarWon
            ? "WON" : result==chieftain::CombatResult::DuelLost || result==chieftain::CombatResult::WarLost
            ? "SAFE" : "READY";
          snprintf(hint,sizeof hint,"%u GOBLINS PWR %u %s",band.population,unsigned(band.power),status);
          help=hint;
          break;
        }
      }
      break;
    }
    case CircleMenu::FightMode:
      title="CHOOSE FIGHT"; line=position; help="DUEL OR BATTLE";
      role=roster.roles[pos]; break;
    case CircleMenu::FightDifficulty:
      title="CHOOSE DANGER"; line=position; help="HARDER EARNS MORE";
      role=roster.roles[pos]; break;
    case CircleMenu::More:
      title="LEADER OPTIONS"; line=position; help="CHOOSE AN OPTION";
      role=roster.roles[pos]; break;
    case CircleMenu::Care:
      title="CARE FOR LEADER"; line=position; help=localCamp::circleCareMessage;
      role=roster.roles[pos]; break;
    case CircleMenu::Follower:
    case CircleMenu::FollowerRole: {
      title=localCamp::circleMenu==CircleMenu::Follower ? "ENTOURAGE" : "CHOOSE ROLE";
      const int slot=localCamp::circleFollower;
      snprintf(detail,sizeof detail,"SCOUT %02d",slot+1); line=detail;
      const auto &session=localCamp::activation.training;
      role=session.followerRole(slot);
      if (role!=inner_circle::Archetype::Unchosen) help="ROLE CONFIRMED";
      else {
        unsigned best=0;
        for (unsigned i=1;i<=4;++i) {
          auto candidate=inner_circle::Archetype(i);
          unsigned progress=session.roleProgress(slot,candidate);
          if (progress>best) { best=progress; role=candidate; }
        }
        if (best) {
          snprintf(hint,sizeof hint,"%s %u OF 5",circleRoleName(role),best); help=hint;
        } else help="TRAIN WITH LEADERS";
      }
      break;
    }
    case CircleMenu::FollowerConfirm:
      title="CONFIRM CHOICE"; role=localCamp::circleRole;
      line=circleRoleName(role); help="CANNOT BE CHANGED"; break;
    case CircleMenu::Detail:
      title=position; role=roster.roles[pos]; line=circleRoleName(role);
      if (localCamp::trainingBusy()) help="WAIT FOR ACTIVITIES";
      else if (role==inner_circle::Archetype::Unchosen)
        if (roster.roles[0]==inner_circle::Archetype::Unchosen) help="CHOOSE CHIEF FIRST";
        else if (localCamp::activation.training.canAppointRecruit(pos)) help="RECRUIT AVAILABLE";
        else { snprintf(hint,sizeof hint,"CHIEF PRACTICE %u",25*pos); help=hint; }
      else if (pos) {
        if (inner_circle::isRecruit(localCamp::circleFollower)) help="RECRUITED LEADER";
        else { snprintf(hint,sizeof hint,"SCOUT %02d",localCamp::circleFollower+1); help=hint; }
      } else help="YOUR CHIEFTAIN";
      break;
    default: break;
  }
  inner_circle_panel::Frame frame{};
  frame.title=title; frame.detail=line; frame.hint=help; frame.role=role;
  frame.count=player.count ? player.count-1 : 0;
  for (unsigned i=0;i<frame.count && i<4;++i) frame.labels[i]=player.options[i].label;
#ifdef KING_GAME_146
  strlcpy(kingCircleFrame.title,title,sizeof kingCircleFrame.title);
  strlcpy(kingCircleFrame.detail,line,sizeof kingCircleFrame.detail);
  strlcpy(kingCircleFrame.hint,help,sizeof kingCircleFrame.hint);
  kingCircleFrame.role=role; kingCircleFrame.count=min(frame.count,4u);
  king146::paintSecondary=kingCircleControls;
  return;
#endif
  const uint16_t *scout=circlePortraitScout(pos);
  const inner_circle_panel::Portrait portrait(scout);
  const chiefVisual::Sprite chief(petArt[idleStep],petArtWidth,petArtHeight,petIdleHeight,petIdleFeet,
    campSeat==2?24:petIdleCenterX,74,119,48,localCamp::chiefEquipment());
  uint16_t row[320];
  screen.startWrite();
  for (int y=0;y<240;++y) {
    inner_circle_panel::paint(row,y,frame);
    if (localCamp::circleMenu==CircleMenu::World) {
      const unsigned readiness=localCamp::activation.training.world().readiness;
      // A shield filled from the bottom shows shared Readiness.
      if (y>=65 && y<119) {
        const int half=y<101 ? 23 : (119-y)*23/18;
        pixelUi::span(row,74-half,half*2,0xff45);
        if (half>2) pixelUi::span(row,76-half,half*2-4,
          y>=117-int(readiness*50/100) ? 0x76e5 : 0x2149);
      }
    }
    if (localCamp::circleMenu==CircleMenu::Records && y>=174 && y<190) {
      char wins[32]; snprintf(wins,sizeof wins,"TRIBAL WINS %u",
        unsigned(localCamp::activation.training.tribalWins()));
      pixelUi::rect(row,y,8,174,132,16,pixelUi::card);
      inner_circle_panel::fittedText(row,y,74,177,132,wins,pixelUi::gold);
    }
    if (localCamp::circleMenu==CircleMenu::Trophies && y>=66 && y<117) {
      const unsigned i=localCamp::trophyPosition;
      const bool owned=localCamp::activation.training.legendRecords().wins[i]!=0;
      circleCamp::trophy(row,y,54,70,i,4,owned);
    }
    if (localCamp::circleMenu==CircleMenu::Manage) paintCirclePortrait(row,y,pos,chief,portrait);
    if (localCamp::circleMenu==CircleMenu::Manage &&
        localCamp::activation.training.leaderActivity(pos)!=chieftain::Activity::Idle) {
      const uint32_t left=localCamp::leaderLeft(pos);
      const uint32_t duration=localCamp::activation.training.leaderDuration(pos);
      const unsigned pct=duration ? unsigned(uint64_t(duration-min(duration,left))*100/duration) : 0;
      char timer[20]; snprintf(timer,sizeof timer,"%u:%02u",left/60,left%60);
      chiefPanel::bar(row,y,15,190,118,pct,0x6e67);
      pixelUi::text(row,y,74,208,timer,pixelUi::white,2);
    }
    screen.pushImage(0,y,320,1,row);
  }
  screen.endWrite();
  chiefPortraitAt=millis();
}
void drawChiefPanel(uint32_t now, bool portraitOnly=false) {
  const auto &session=localCamp::activation.training;
  const auto &state=session.current();
  const unsigned left=state.busy()?localCamp::trainingLeft():0;
  chiefPanel::Frame frame(campSeat==2,state,session.groupCount(0),left,
                               localCamp::trainingProgress(left),
                               !strcmp(localCamp::trainingMessage,"Great practice!"));
  frame.cohort=chieftain::growth(session.groupPractice(0));
  const int scale=min(48,132*petIdleHeight/petArtWidth);
  const chiefVisual::Sprite sprite(petArt[idleStep],petArtWidth,petArtHeight,petIdleHeight,petIdleFeet,
    campSeat==2?24:petIdleCenterX,74,104,scale,frame.gear);
  uint16_t row[320];
  screen.startWrite();
  for(int y=portraitOnly?40:0;y<(portraitOnly?105:240);++y) {
    chiefPanel::paint(row,y,frame,sprite);
    if(portraitOnly) screen.pushImage(4,y,140,1,row+4);
    else screen.pushImage(0,y,320,1,row);
  }
  screen.endWrite();
  chiefPortraitAt=now;
#ifdef KING_GAME_146
  king146::requestPresent();
#endif
}
const char *livingName(living_encounters::Id id) {
  using I=living_encounters::Id;
  switch (id) {
    case I::Raiders: return "RAIDERS";
    case I::Beast: return "WILD BEAST";
    case I::Marauders: return "MARAUDERS";
    case I::AshWyrm: return "ASH WYRM";
    case I::IronColossus: return "IRON COLOSSUS";
    case I::MoonStag: return "MOON STAG";
    case I::Visitors: return "VISITORS";
    case I::Recruits: return "RECRUITS";
    case I::Discovery: return "DISCOVERY";
    case I::Shrine: return "SHRINE";
    case I::Storyteller: return "STORYTELLER";
    case I::Feast: return "FEAST";
    default: return "ENCOUNTER";
  }
}
void drawLivingScene(uint32_t now) {
  const auto &session=localCamp::activation.training;
  const auto &event=session.encounter();
  using P=living_encounters::Phase;
  uint16_t row[320];
  tribalScene::Art art;
  art.chief=petArt[(now/100)%(sizeof(idleFrameMs)/sizeof(idleFrameMs[0]))]; art.width=petArtWidth; art.height=petArtHeight;
  art.idleHeight=petIdleHeight; art.idleFeet=petIdleFeet;
  art.center=campSeat==2 ? 24 : petIdleCenterX; art.equipment=localCamp::chiefEquipment();
  for (unsigned i=0;i<4;++i) {
    int id=circleCamp::roleScoutId(session.current().circle.roles[i],40);
    if (id>=40 && id<58) {
      const auto &clip=clearing::clips[id-40];
      if (clip.frames && clip.count>0) art.leaders[i]=clip.frames[(now/100)%clip.count];
    }
  }
  tribalScene::Frame battle;
  static uint32_t lastSerial=0, arrivalAt=0;
  static uint8_t lastParticipants=0;
  if (event.phase==P::Hostile) {
    const auto &d=session.defenseState();
    if (lastSerial!=event.serial) {
      lastSerial=event.serial; lastParticipants=d.participants; arrivalAt=0;
    } else if (d.participants & ~lastParticipants) {
      lastParticipants=d.participants; arrivalAt=now;
    }
    const unsigned duration=d.phase==living_defense::Phase::Intercept ? 20 : 30;
    battle.fight={living_defense::activePower(d),d.enemyPower,2,d.die};
    battle.ms=now; battle.left=session.sceneLeftAt(localCamp::monoSeconds());
    battle.progress=unsigned((duration-min(duration,battle.left))*100/duration);
    for (unsigned i=0;i<4;++i) battle.population[i]=(living_defense::active(d)&(1u<<i)) ? 2 : 0;
  }
  screen.startWrite();
  for (int y=0;y<240;++y) {
    if (event.phase==P::Hostile) {
      battle.paint(row,y,art);
      if (y<14) {
        pixelUi::rect(row,y,185,0,132,14,pixelUi::background);
        pixelUi::text(row,y,251,4,livingName(event.id),pixelUi::gold);
      }
      if (y>=198) {
        pixelUi::rect(row,y,0,198,320,42,pixelUi::background);
        const char *caption=arrivalAt && now-arrivalAt<2200 ? "REINFORCEMENTS ARRIVE" :
          session.defenseState().phase==living_defense::Phase::Intercept ? "PATROL INTERCEPTION" : "CAMP DEFENSE";
        pixelUi::text(row,y,160,211,caption,pixelUi::gold,1);
      }
    } else {
      for (int x=0;x<320;++x) {
        const bool seam=(y%18==0 || (x+(y/18%2)*12)%25==0);
        row[x]=y<55 ? 0x2947 : seam ? 0x2947 : 0x39c9;
      }
      const int wave=tribalScene::wave(now/100,24)/3;
      chiefVisual::Sprite chief(art.chief,art.width,art.height,art.idleHeight,art.idleFeet,
        art.center,94+wave,163,52,art.equipment);
      chief.paint(row,y);
      chiefScene::scoutLeader(row,y,art.leaders[1],180-wave,161,48);
      chiefScene::scoutLeader(row,y,art.leaders[2],231+wave,174,43);
      // A small event emblem identifies the visitor or discovery.
      static constexpr const char *emblems[6][8]={
        {"..####..",".#++++#.","#++##++#","#++++++#",".#++++#.","..####..",".##..##.","........"},
        {"...##...","..#++#..",".#++++#.","..####..",".#++++#.","#++++++#","..#..#..","........"},
        {"...##...","..#++#..",".#++++#.","#++++++#","#++++++#",".#++++#.","..####..","........"},
        {"...##...","..#++#..",".#++++#.","..#++#..","..#++#..",".#++++#.","########","........"},
        {".###.###","#++#+#+#","#++#+++#","#++#+++#","#++#+++#","#++#+++#",".#######","........"},
        {"...##...","..#++#..",".#++++#.","#++++++#",".######.","..#++#..",".######.","........"}
      };
      const unsigned raw=unsigned(event.id);
      if (raw>=0x401 && raw<=0x406 && y>=64 && y<96) {
        const char *line=emblems[raw-0x401][(y-64)/4];
        for (int x=0;x<8;++x) if (line[x]!='.')
          pixelUi::span(row,146+x*4,4,line[x]=='+' ? pixelUi::gold : 0x1083);
      }
      pixelUi::rect(row,y,0,0,320,30,pixelUi::background);
      pixelUi::text(row,y,160,9,livingName(event.id),pixelUi::gold,2);
      pixelUi::rect(row,y,0,190,320,50,pixelUi::background);
      if (event.phase==P::Pending) {
        pixelUi::text(row,y,160,191,"A CAMP ENCOUNTER AWAITS",pixelUi::white);
        pixelUi::rect(row,y,84,202,152,35,pixelUi::border);
        pixelUi::rect(row,y,86,204,148,31,pixelUi::card);
        pixelUi::text(row,y,160,214,"CONTINUE",pixelUi::white,2);
      } else pixelUi::text(row,y,160,210,"WELCOME TO CAMP",pixelUi::gold,2);
    }
    screen.pushImage(0,y,320,1,row);
  }
  screen.endWrite();
  chiefFrameAt=now;
#ifdef KING_GAME_146
  king146::requestPresent();
#endif
}
void drawChiefCombat(uint32_t now, bool entry) {
  static dungeonParty::Formation party;
  const auto &session=localCamp::activation.training;
  const unsigned leader=localCamp::combatLeader();
  const auto activity=session.leaderActivity(leader);
  const bool group=activity==chieftain::Activity::Warleading;
  const auto &combat=session.leaderCombat(leader);
  if (entry) {
    party = dungeonParty::Formation{};
    if (group) {
      tribe::Save group=localCamp::game;
      for (int i=0;i<tribe::slots;++i)
        if (!session.activityMember(leader,i)) group.scouts[i]=0;
      party.prepare(group);
    }
    party.spacedCombat=true;
  }
  party.advance(true,244);
  const unsigned left=localCamp::leaderLeft(leader), pct=session.leaderProgressAt(leader,localCamp::monoSeconds());
  const auto role=session.current().circle.roles[leader];
  warbandCombatScene::Group recruits;
  if (group) {
    recruits.count=warband::project(session,leader).recruits;
    const int id=circleCamp::roleScoutId(role,40);
    if (id>=40 && id<58) {
      const auto &clip=clearing::clips[id-40];
      if (clip.frames && clip.count>0) recruits.frame=clip.frames[(now/100)%clip.count];
    }
  }
  const bool ranged=role==inner_circle::Archetype::Unchosen ? campSeat==1 : role==inner_circle::Archetype::Ranged;
  const chiefScene::Frame frame(group,ranged,now,pct,left,combat,role);
  const uint16_t *scout=nullptr;
  char leaderName[24];
  if (leader) {
    snprintf(leaderName,sizeof leaderName,"LIEUTENANT %u",leader);
    int slot=session.current().circle.followers[leader-1];
      int id=slot>=0 && slot<tribe::slots ? localCamp::scoutArt(slot) : 0;
    id=circleCamp::roleScoutId(role,id);
    if (id>=40 && id<40+18) {
      const auto &clip=clearing::clips[id-40];
      if (clip.frames && clip.count>0) scout=clip.frames[(now/100)%clip.count];
    }
  } else snprintf(leaderName,sizeof leaderName,"%s",campSeat==3?"ROWANVALE":campSeat==1?"PIPMERE":"IRIWICK");
  const auto *sprite=petArt[(now/100)%(sizeof(idleFrameMs)/sizeof(idleFrameMs[0]))];
  uint16_t row[320];
  screen.startWrite();
  for (int y=0;y<240;++y) {
    chiefScene::paint(row,y,frame,party,sprite,petArtWidth,petArtHeight,petIdleHeight,petIdleFeet,
                       campSeat==2?24:petIdleCenterX,leaderName,localCamp::chiefEquipment(),scout,leader!=0,
                       group ? &recruits : nullptr);
    screen.pushImage(0,y,320,1,row);
  }
  screen.endWrite();
  chiefFrameAt=now;
#ifdef KING_GAME_146
  king146::requestPresent();
#endif
}
void drawTribalCombat(uint32_t now) {
  const auto &session=localCamp::activation.training;
  const auto &state=session.tribalState();
  tribalScene::Frame frame;
  frame.fight=state.fight;
  frame.ms=now;
  frame.left=session.tribalRemainingAt(localCamp::monoSeconds());
  const unsigned duration=tribal_combat::fightSeconds(state.fight.skulls);
  frame.progress=duration ? unsigned(uint64_t(duration-min(duration,frame.left))*100/duration) : 0;
  tribalScene::Art art;
  art.chief=petArt[(now/100)%(sizeof(idleFrameMs)/sizeof(idleFrameMs[0]))];
  art.width=petArtWidth; art.height=petArtHeight;
  art.idleHeight=petIdleHeight; art.idleFeet=petIdleFeet;
  art.center=campSeat==2?24:petIdleCenterX;
  art.equipment=localCamp::chiefEquipment();
  for (unsigned i=0;i<4;++i) {
    frame.population[i]=warband::project(session,i).population;
    const int id=circleCamp::roleScoutId(session.current().circle.roles[i],40);
    if (id>=40 && id<58) {
      const auto &clip=clearing::clips[id-40];
      if (clip.frames && clip.count>0) art.leaders[i]=clip.frames[(now/100)%clip.count];
    }
  }
  uint16_t row[320];
  screen.startWrite();
  for (int y=0;y<240;++y) { frame.paint(row,y,art); screen.pushImage(0,y,320,1,row); }
  screen.endWrite();
  chiefFrameAt=now;
#ifdef KING_GAME_146
  king146::requestPresent();
#endif
}
#endif

void render() {
#ifdef KING_GAME_146
  king146::campView=false;
  king146::paintSecondary=nullptr;
  king146::invalidateLayout();
  king146::canvas.beginLabels();
#endif
  screen.setTextColor(TFT_WHITE, panel);
  if (wifi.getConfigPortalActive()) {
    portraitHeight = 0;
    screen.fillScreen(panel);
    screen.drawCentreString(String("Join ") + setupNetwork, 120, 70, 2);
    screen.drawCentreString("Open 192.168.4.1 for Wi-Fi", 120, 100, 2);
    return;
  }
  constexpr const char *statusText[] = {
    "Connecting to Wi-Fi", "Set up Camp over USB", "Synchronizing clock",
    "Reconnecting to Camp", "Authentik sign-in required", "Camp online"
  };
  const auto &player = snapshot.player;
  const bool online = snapshot.status == Status::Online;
#ifdef CYD_CAMP_KING
#ifdef KING_146
  portraitHeight = kingFeet - petTop;
  drawScene(portraitHeight, true);
  drawWoodSign("Rowanvale");
  drawAllowance(163, "5-hour", fiveHourLeft, 0x77d0);
  drawAllowance(192, "Weekly", weeklyLeft, 0x5e9f);
  return;
#else
  constexpr int statusY = 104, statusWidth = 186;
  portraitHeight = 64;

  if (portraitHeight) drawScene(portraitHeight, true);

  screen.fillRoundRect(48, 21, 144, 18, 6, panel);
  String title = *player.name ? String(player.name) : String(petLabel);
  if (title.length() > 22) title = title.substring(0, 19) + "...";
  screen.drawCentreString(title, 120, 26, 1);

  if (!online || showActionStatus) {
    screen.fillRoundRect((displayWidth - statusWidth) / 2, statusY, statusWidth, 26, 6, panel);
    screen.drawCentreString(online ? "Waiting for Camp..." : statusText[static_cast<int>(snapshot.status)],
                            120, statusY + 9, 1);
    if (!online) return;
  } else if (*player.lines) {
    screen.fillRoundRect((displayWidth - statusWidth) / 2, statusY, statusWidth, 26, 6, panel);
    screen.setTextColor(TFT_WHITE, panel);
    infoPages = statusTextPage(player.lines, statusY + 2, infoPage);
    if (infoPage >= infoPages) {
      infoPage = 0;
      statusTextPage(player.lines, statusY + 2, infoPage);
    }
  } else {
    infoPages = 1;
    infoPage = 0;
  }
#endif
#else
  if (landscapeRaid) {
    portraitHeight = 0;
#ifdef LOCAL_CAMP
    clearing::live = false;
#endif
    screen.fillRect(0, 0, 320, 28, panel);
    if (!online) {
      screen.fillRect(0, 196, 320, 44, panel);
      raidFooterValid = false;
      screen.drawCentreString(statusText[static_cast<int>(snapshot.status)], 160, 6, 2);
      return;
    }
#ifdef LOCAL_CAMP
    const bool playingCard = cardRaid.update(player.card);
    if (!playingCard) {
      screen.fillRect(0, 28, 320, 168, panel);
      dungeonParty::Formation party;
      dungeonParty::prepare(party);
      const bool back = player.card.returning;
      const int center = back ? 104 : 216;
      uint16_t line[320];
      const int tick = millis()/100;
      for (int y = 0; y < 156; ++y) {
        std::fill_n(line, 320, panel);
        party.draw(line, y, tick, *player.card.enemy, back);
        if (y < petArtHeight*2) {
          for (int x = 0; x < petArtWidth*2; ++x) {
            auto c = petArt[idleStep][y/2*petArtWidth + (back ? petArtWidth-1-x/2 : x/2)];
            if (c != petTransparent) line[center-petArtWidth+x] = c;
          }
        }
        if(player.card.rescue){
          if(*player.card.enemy && y>=74 && y<143){
            for(int x=174;x<244;x++)line[x]=(y>=91 && y<97 && x<207)?0xff80:0x6906;
          }
          drawCaptives(line,y,tick,player.card.freeStep);
        }
        screen.pushImage(0, 28+y, 320, 1, line);
      }
      screen.drawCentreString(String(player.lines).substring(0, strchr(player.lines, '\n') - player.lines), center, 126, 2);
      screen.drawCentreString(String("Party of ") + player.card.party, center, 145, 2);
      screen.drawRect(center-81, 170, 162, 8, TFT_WHITE);
      screen.fillRect(center-80, 171, 160 * player.card.progress / 100, 6, TFT_GREEN);
    }
#endif
    // Camp sends "Phase - m:ss" followed by "Floor N - Boss".
    const String lines(player.lines);
    const int end = lines.indexOf('\n');
    const String phase = lines.substring(0, end);
    const String encounter = lines.substring(end + 1, lines.indexOf('\n', end + 1));
    const int split = encounter.indexOf(" - ");
    String header = phase;
    if (split > 0 && encounter.startsWith("Floor ")) {
      const String timer = phase.substring(phase.lastIndexOf(' ') + 1);
      header = encounter.substring(split + 3) + " - " + timer + " - " + encounter.substring(0, split);
    }
    const int font = screen.textWidth(header, 2) <= 312 ? 2 : 1;
    screen.drawCentreString(header, 160, font == 2 ? 6 : 10, font);
    // Keep the party count outside the animated rows (28 through 195).
    String footer = petLabel;
#ifdef LOCAL_CAMP
    if(localCamp::event.phase==danger::Rescue){
      footer=player.card.returning ? String("All safe - Party of ")+player.card.party :
        String("Party of ")+player.card.party+"   /   Scouts to rescue: "+localCamp::event.count;
    }else if (player.card.returning && localCamp::winnings)
      footer=String("Scout rescued!  +")+localCamp::winnings+" gold";
    else if (playingCard) footer += String(" - Party ") + player.card.party;
#endif
    // Timer ticks only change the header. Leave unchanged TFT pixels intact.
    const String action = player.count ? player.options[0].label : "";
    if (raidFooterValid && footer == raidFooter && action == raidAction &&
        showActionStatus == raidWaiting) return;
    raidFooter = footer;
    raidAction = action;
    raidWaiting = showActionStatus;
    raidFooterValid = true;
    screen.fillRect(0, 196, 320, 44, panel);
    screen.drawCentreString(footer, player.count?71:160, 210, 2);
    if (showActionStatus) screen.drawCentreString("Waiting for Camp...", 229, 214, 1);
    else if (player.count) button({142, 198, 174}, player.options[0].label);
    return;
  }
#ifdef LOCAL_CAMP
  if (online && localCamp::worldView()) {
    portraitHeight=0; clearing::live=false; drawLivingScene(millis()); return;
  }
  if (online && localCamp::openingChief && !localCamp::blocked) {
    portraitHeight = 0;
    clearing::live = false;
    screen.fillScreen(panel);
    screen.drawCentreString("Opening saved training...",160,108,2);
    return;
  }
#ifdef KING_GAME_146
  if (online && !localCamp::blocked && localCamp::activation.training.rescueActive()) {
    portraitHeight=0; clearing::live=false;
    king146::paintSecondary=kingRescueControls;
    return;
  }
#endif
  if (online && localCamp::chiefScreen && !localCamp::blocked) {
    portraitHeight = 0;
    clearing::live = false;
    infoPages = 1; infoPage = 0;
    if (localCamp::tribalView()) { drawTribalCombat(millis()); return; }
    if (localCamp::combatView()) {
      // On timer redraws keep the current swarm positions; entering from camp
      // or after a boot starts the same immutable roster again.
      drawChiefCombat(millis(), !chiefFrameAt || millis()-chiefFrameAt>500);
      return;
    }
    if (localCamp::circleMenu!=localCamp::CircleMenu::None) {
      drawCirclePanel(player); return;
    }
    chiefFrameAt=0;
    screen.fillScreen(panel);
    if (localCamp::combatMenu != localCamp::CombatMenu::None) {
      screen.setTextColor(0xffda,panel);
      screen.drawCentreString(localCamp::combatMenu == localCamp::CombatMenu::War ?
                              "Lead your tribe" : "Challenge a foe",160,18,2);
      screen.setTextColor(TFT_WHITE,panel);
      screen.drawCentreString("Choose the danger",160,56,2);
      screen.drawCentreString("Harder fights earn more growth",160,80,2);
      screen.drawCentreString("All goblins come home safely",160,105,2);
      for (int i=0;i<3;++i) {
        const int x=54+i*106;
        screen.fillRoundRect(x-46,119,92,69,6,0x2149);
        screen.drawRoundRect(x-46,119,92,69,6,0x6b6d);
        for (int y=0;y<16;++y) {
          uint16_t iconRow[320];
          std::fill_n(iconRow,320,0x2149);
          for (int j=0;j<=i;++j)
            chiefScene::skull(iconRow,y,x-i*10+j*20-8,0,2,0xff45);
          screen.pushImage(x-29,135+y,58,1,iconRow+x-29);
        }
        screen.setTextColor(TFT_WHITE,0x2149);
        screen.drawCentreString(player.options[i].label,x,160,2);
      }
      button(actionPosition(0,1),"Back");
      return;
    }
    if (!localCamp::legacy()) { drawChiefPanel(millis()); return; }
    screen.setTextColor(0xffda, panel);
    screen.drawCentreString(player.name, 160, 9, 2);
    screen.setTextColor(TFT_WHITE, panel);
    // Draw the existing selected Chieftain's resting artwork, not a new identity.
    constexpr int h = 78, w = petArtWidth * h / petArtHeight;
    uint16_t row[w];
    for (int y = 0; y < h; ++y) {
      for (int x = 0; x < w; ++x) {
        uint16_t pixel = pgm_read_word(petArt[0] + y * petArtHeight / h * petArtWidth +
                                      x * petArtWidth / w);
        row[x] = pixel == petTransparent ? panel : pixel;
      }
      screen.pushImage(70-w/2, 35+y, w, 1, row);
    }
    screen.drawCentreString("New training camp",224,49,2);
    screen.drawCentreString("Keep your tribe",224,77,2);
    screen.drawCentreString("Old dungeon & shop",224,105,1);
    screen.drawCentreString("will pause",224,119,1);
    screen.drawCentreString("No return to old saves",224,137,1);
    screen.drawCentreString("Choose when you are ready",160,177,2);
    for (unsigned i = 0; i < player.count; ++i) button(actionPosition(i, player.count), player.options[i].label);
    return;
  }
  chiefFrameAt=0;
#ifdef KING_GAME_146
  if (online && !localCamp::blocked && localCamp::roster && localCamp::trainingSlot<0 &&
      !localCamp::chiefScreen && localCamp::game.phase==tribe::Home && !localCamp::occupied() &&
      player.count<=3) {
    portraitHeight=0; clearing::live=false;
    infoPages=kingMenuView::tribePages(player.lines);
    if (infoPage>=infoPages) infoPage=0;
    page=0;
    king146::paintSecondary=kingTribeControls;
    return;
  }
#endif
  if (online && !localCamp::blocked && !localCamp::openingChief && !localCamp::roster && localCamp::game.phase == tribe::Home &&
      (!localCamp::occupied() || localCamp::fighting())) {
    infoPages = 1;
    infoPage = 0;
    if (localCamp::merchant.open) {
      portraitHeight = 0;
      clearing::live = false;
      const auto &shop = localCamp::merchant;
      const auto &save = localCamp::game;
      bool available = shop.left && shop.offer(save)>=0;
      bool canBuy = available && save.gold>=shop.price;
      screen.fillScreen(panel);
      screen.fillTriangle(124,66,160,4,196,66,0x8007);
      screen.fillCircle(160,48,19,TFT_BLACK);
      screen.fillTriangle(145,42,156,47,154,51,TFT_RED);
      screen.fillTriangle(175,42,164,47,166,51,TFT_RED);
      screen.setTextColor(0xff45,panel);
      screen.drawCentreString("GRIMTOOTH THE SLAVER",160,71,2);
      screen.setTextColor(TFT_WHITE,panel);
      screen.drawCentreString(available ? "Pay up or they stay in chains." :
          !shop.left ? "Sold out. Now scram." : "No room for another recruit.",160,96,2);
      screen.drawCentreString(String("Gold  ")+save.gold+"     |     Goblins left  "+shop.left,160,126,2);
      screen.drawCentreString(canBuy ? "One goblin joins your tribe." :
          available ? "You need 100 gold." : "",160,153,2);
      if (canBuy) button(actionPosition(0,2),player.options[0].label);
      button(actionPosition(1,2),"Leave");
      return;
    }
    screen.fillRect(0,actionTop,displayWidth,displayHeight-actionTop,panel);
#ifdef KING_GAME_146
    king146::campView=true;
#endif
    portraitHeight = actionTop - petTop;
    drawScene(portraitHeight, true);
#ifdef KING_GAME_146
    king146::paintControls=kingCampControls;
    return;
#endif
    if(localCamp::fighting()){
      screen.setTextColor(TFT_WHITE,panel);
      screen.drawCentreString("Defend the camp!",160,207,2);
      return;
    }
    if(!localCamp::legacy() && !localCamp::roster) {
      uint16_t row[320];
      screen.startWrite();
      for(int y=196;y<240;++y) {
        for (int x=0;x<320;++x) row[x]=chiefPanel::background;
        chiefPanel::button(row,y,{4,196,152,40},"CIRCLE");
        chiefPanel::button(row,y,{164,196,152,40},"TRIBE");
        screen.pushImage(0,y,320,1,row);
      }
      screen.endWrite();
      return;
    }
    const int count = actionsOnPage(player);
    for (int i = 0; i < count; ++i){
      auto pos=actionPosition(i,count);
      if(!strcmp(player.options[i].action,"danger")){
        screen.fillRoundRect(pos.x,pos.y,pos.width,buttonHeight,6,0xb882);
        screen.drawRoundRect(pos.x,pos.y,pos.width,buttonHeight,6,0xfeb0);
        screen.setTextColor(TFT_WHITE,0xb882);
        screen.drawCentreString("DANGER",pos.x+pos.width/2,pos.y+12,2);
      }else button(pos,player.options[i].label);
    }
    return;
  }
#endif
#ifdef LOCAL_CAMP
  portraitHeight = 0;
  clearing::live = false;
  screen.fillScreen(panel);
  if (!online) {
    screen.drawCentreString(statusText[static_cast<int>(snapshot.status)],160,100,2);
    return;
  }
  infoPages = statusTextPage(player.lines, 10, infoPage);
  if (infoPage >= infoPages) {
    infoPage = 0;
    statusTextPage(player.lines, 10, 0);
  }
#else
  const char *firstBreak = strchr(player.lines, '\n');
  const bool expandedStatus = firstBreak && (firstBreak[1] || firstBreak - player.lines > textColumns);
  const int height = online ? (expandedStatus ? 84 : (*player.lines ? 116 : 176)) : 164;
  portraitHeight = height;
  drawScene(height, true);
  screen.fillRoundRect(4, 5, 232, 44, 6, panel);
  String title = String(petLabel) + " Clan";
  if (*player.name) title = String(player.name) + " - " + title;
  const int titleFont = screen.textWidth(title, 2) <= 224 ? 2 : 1;
  const int titleY = showActionStatus ? 12 : 19;
  screen.drawCentreString(title, 120, titleY + (titleFont == 1 ? 4 : 0), titleFont);
  if (showActionStatus) {
    screen.drawCentreString("Waiting for Camp...", 120, 33, 2);
  }
  if (!online) {
    screen.fillRoundRect(4, 220, 232, 30, 6, panel);
    screen.drawCentreString(statusText[static_cast<int>(snapshot.status)],
                            120, 228, 2);
    return;
  }

  infoPages = 1;
  if (*player.lines) {
    screen.fillRoundRect(4, 54 + height, 232, statusBottom - (54 + height), 6, panel);
    infoPages = statusTextPage(player.lines, 58 + height, infoPage);
  }
  if (*player.lines && infoPage >= infoPages) {
    infoPage = 0;
    statusTextPage(player.lines, 58 + height, infoPage);
  }
#endif
#endif
  const int count = actionsOnPage(player);
  for (int i = 0; i < count; ++i) {
    button(actionPosition(i, count), player.options[page * visibleOptions + i].label);
  }
#ifdef KING_146
  if (page > 0) button(previousButton, "Prev");
  if (infoPages > 1) button(infoButton, "Info");
#else
  if (page > 0) button(previousButton, "Previous");
  if (infoPages > 1) {
    const String label = String("Info ") + (infoPage + 1) + "/" + infoPages;
    button(infoButton, label.c_str());
  }
#endif
  if (hasNextPage(player)) button(nextButton, "More");
}

int touchTarget() {
#ifdef KING_GAME_146
  int portraitX, portraitY;
  if (!readRoundTouch(portraitX, portraitY)) return -1;
  if (king146::paintSecondary==kingRescueControls)
    return snapshot.player.count && kingMenuView::freeGoblin().contains(portraitX,portraitY) ? 0 : noActionTarget;
  if (king146::paintSecondary==kingWorldControls) {
    const int hit=kingWorldView::actionAt(portraitX,portraitY);
    return hit<0 ? noActionTarget : hit;
  }
  if (king146::paintSecondary==kingCircleControls) {
    const unsigned count=kingCircleFrame.count;
    for (unsigned i=0;i<count;++i)
      if (kingMenuView::circleAction(i).contains(portraitX,portraitY)) return i;
    return kingMenuView::back().contains(portraitX,portraitY) ? int(count) : noActionTarget;
  }
  if (king146::paintSecondary==kingTribeControls) {
    const int count=snapshot.player.count;
    for (int i=0;i<count && i<3;++i)
      if (kingMenuView::tribeAction(i,count).contains(portraitX,portraitY)) return i;
    if (infoPage>0 && kingMenuView::previous().contains(portraitX,portraitY)) return previousTarget;
    if (infoPage+1<infoPages && kingMenuView::next().contains(portraitX,portraitY)) return nextTarget;
    return noActionTarget;
  }
  if (king146::campView) {
    const int x=portraitX,y=portraitY;
    if (kingRescueCampMenu(snapshot.player)) {
      for (int i=0;i<4;++i) if (kingMenuView::campAction(i).contains(x,y)) return i;
      return noActionTarget;
    }
    const int count=actionsOnPage(snapshot.player);
    if (!localCamp::fighting()) {
      for(int i=0;i<count;++i)
        if(kingGameView::nativeRect(kingGameView::action(i,count)).contains(x,y)) return i;
      if(page>0 && kingGameView::nativeRect(kingGameView::navigation(0)).contains(x,y)) return previousTarget;
      if(infoPages>1 && kingGameView::nativeRect(kingGameView::navigation(1)).contains(x,y)) return infoTarget;
      if(hasNextPage(snapshot.player) && kingGameView::nativeRect(kingGameView::navigation(2)).contains(x,y)) return nextTarget;
    }
    portraitX=kingGameView::logicalAt(x);
    portraitY=kingGameView::logicalAt(y);
    const int yLogical=portraitY;
    if(yLogical<kingGameView::sceneTop || yLogical>=kingGameView::sceneBottom) return noActionTarget;
    portraitY-=kingGameView::sceneTop;
  } else {
    int gx,gy;
    if(!kingGameView::legacyPoint(kingGameView::logicalAt(portraitX),
                                 kingGameView::logicalAt(portraitY),gx,gy)) return noActionTarget;
    portraitX=gx; portraitY=gy;
  }
#elif defined(CYD_CAMP_KING)
  int portraitX, portraitY;
  if (!readRoundTouch(portraitX, portraitY)) return -1;
#else
  int x, y;
#ifdef CYD_PET_CAT
  if (!touch.readUncalibrated(screen, x, y)) return -1;
#else
  if (!touch.read(screen, x, y)) return -1;
#endif
  if (landscapeRaid) {
    if (snapshot.player.count && ButtonPosition{142, 198, 174}.contains(x, y)) return 0;
    return noActionTarget;
  }
#ifdef LOCAL_CAMP
  if (bedtimeScreen::active) return noActionTarget;
  interlude::touched=millis();
  const int portraitX = x, portraitY = y;
  if (localCamp::worldView()) {
    return localCamp::activation.training.encounter().phase==living_encounters::Phase::Pending &&
      pixelUi::Rect{84,202,152,35}.contains(x,y) ? 0 : noActionTarget;
  }
  if (clearing::live && !localCamp::chiefScreen && !dimmed.load() && !wifi.getConfigPortalActive()) {
    if (localCamp::saveMode==chief_activation::Mode::Active &&
        pixelUi::Rect{166,90,23,34}.contains(x,y)) return 24;
    if(localCamp::merchant.present && !care::menu && x>=208 && x<292 && y>=56 && y<124)
      for(int i=0;i<snapshot.player.count;++i)
        if(!strcmp(snapshot.player.options[i].action,"shop")) return i;
    if (circleSceneReady && !localCamp::activation.training.tribalBusy() &&
        !care::down && !care::menu && !care::dragging) {
      const int leader=circleScene.hit(x,y);
      if (leader>=0) {
        // Keep the chief's existing pet/lift gestures. A short stationary
        // release opens the leader screen instead of the care popup.
        if (!leader && localCamp::chiefAvailable()) {
          const int hit=care::contact(x,y,millis());
          if (hit>=0 && !care::selected) { careLeaderTouch=0; return hit; }
          if (hit>=0) care::down=false;
        }
        return 20+leader;
      }
    }
    int hit=care::contact(x,y,millis());
    if(hit>=0)return hit;
  }
#else
  const int portraitX = y;
  const int portraitY = cyd::TouchInput::landscapeWidth - 1 - x;
#endif
#endif
  const auto &player = snapshot.player;
#ifdef LOCAL_CAMP
  if (localCamp::combatView() || localCamp::tribalView()) {
    return pixelUi::Rect{84,198,152,38}.contains(portraitX,portraitY) ? 0 : noActionTarget;
  }
  if (localCamp::chiefScreen && localCamp::circleMenu!=localCamp::CircleMenu::None) {
    const int hit=inner_circle_panel::hit(portraitX,portraitY,player.count-1);
    return hit<0?noActionTarget:hit;
  }
  if (localCamp::chiefScreen && localCamp::combatMenu != localCamp::CombatMenu::None) {
    for (int i=0;i<3;++i) {
      const int x=54+i*106;
      if (portraitX>=x-46 && portraitX<x+46 && portraitY>=119 && portraitY<188) return i;
    }
    return actionPosition(0,1).contains(portraitX,portraitY) ? 3 : noActionTarget;
  }
#endif
#ifdef LOCAL_CAMP
  if(localCamp::chiefScreen && !localCamp::legacy() && !localCamp::combatView() && !localCamp::tribalView()) {
    const int hit=chiefPanel::hit(portraitX,portraitY,player.count);
    return hit<0?noActionTarget:hit;
  }
#endif
  const int count = actionsOnPage(player);
  for (int i = 0; i < count; ++i) {
    if (actionPosition(i, count).contains(portraitX, portraitY)) return i;
  }
#ifdef LOCAL_CAMP
  if (localCamp::chiefScreen) return noActionTarget;
#endif
  if (page > 0 && previousButton.contains(portraitX, portraitY)) return previousTarget;
  if (hasNextPage(player) && nextButton.contains(portraitX, portraitY)) return nextTarget;
  if (infoPages > 1 && infoButton.contains(portraitX, portraitY)) return infoTarget;
#ifdef LOCAL_CAMP
  if (clearing::live && portraitY>=0 && portraitY<actionTop) {
    int object = life::hit(portraitX,portraitY);
    if (object>=0) return 10+object;
  }
#endif
  return noActionTarget;
}

void touchAction(int target) {
  if (snapshot.status != Status::Online || pending) return;
  const auto &player = snapshot.player;
#ifdef KING_GAME_146
  const bool kingTribe=king146::paintSecondary==kingTribeControls;
  if (kingTribe && (target==previousTarget || target==nextTarget)) {
    if (target==previousTarget && infoPage>0) --infoPage;
    if (target==nextTarget && infoPage+1<infoPages) ++infoPage;
    redraw=true;
    return;
  }
#endif
#ifdef LOCAL_CAMP
  if (target==24) {
    Command command{};
    command.seat=campSeat; command.revision=player.revision;
    strcpy(command.action,"worldopen");
    pending=xQueueOverwrite(commands,&command)==pdTRUE;
    if (pending) actionStartedAt=millis();
    return;
  }
  if (target>=20 && target<24) {
    Command command{};
    command.seat=campSeat; command.revision=player.revision;
    snprintf(command.action,sizeof command.action,"icopen%d",target-20);
    pending=xQueueOverwrite(commands,&command)==pdTRUE;
    if (pending) actionStartedAt=millis();
    return;
  }
#endif
  bool direct = false;
#ifdef LOCAL_CAMP
  direct = localCamp::chiefScreen;
#endif
#ifdef KING_GAME_146
  direct = direct || kingTribe;
  direct = direct || king146::paintSecondary==kingRescueControls ||
           (king146::campView && kingRescueCampMenu(player));
#endif
  if (!direct) {
    if (target == previousTarget && page > 0) --page;
    if (target == nextTarget && hasNextPage(player)) ++page;
    if (target == infoTarget) infoPage = (infoPage + 1) % infoPages;
  }
  const unsigned option = direct ? target : page * visibleOptions + target;
  int limit = visibleOptions;
#ifdef LOCAL_CAMP
  if (direct) limit = player.count;
  else if (landscapeRaid || actionsOnPage(player)==3) limit = 3;
#endif
  if (target < limit && option < player.count) {
    Command command{};
    command.seat = campSeat;
    command.revision = player.revision;
    strlcpy(command.action, player.options[option].action, sizeof(command.action));
    // A player action takes priority over any queued wake-up refresh.
    pending = xQueueOverwrite(commands, &command) == pdTRUE;
    if (pending) actionStartedAt = millis();
    return;
  }
  redraw = true;
}

}  // namespace

void setup() {
#ifdef KING_146
  king146::beginPower();
#endif
  Serial.begin(115200);
#ifdef LOCAL_CAMP
#ifdef KING_GAME_146
  Serial.println("Goblin-King-Game-v1");
#endif
  Serial.printf("Standalone Camp %s\n", petLabel);
#elif defined(KING_146)
  Serial.println("Rowanvale Codex monitor");
#else
  Serial.printf("M920 Camp pet: %s, seat %u\n", petLabel, campSeat);
#endif
  // USB provisioning can start Wi-Fi before the normal connection path.
#if defined(KING_146)
  WiFi.setHostname("Goblin-King");
#elif defined(WAVESHARE_LCD_2) && defined(CYD_PET_CAT)
  WiFi.setHostname("Goblin-Cat");
#elif defined(WAVESHARE_LCD_2)
  WiFi.setHostname("Goblin-Ant");
#endif
  cydOta::configureOta(true);
#ifdef KING_146
  king146::begin();
#ifdef KING_GAME_146
  petArt=kingSdArt::load(kingFallbackArt);
  dungeonParty::bindAnimation();
#endif
#else
#ifdef WAVESHARE_LCD_2
  pinMode(41, OUTPUT);
  digitalWrite(41, HIGH); // Deselect TF on the shared display bus.
#endif
  screen.init();
#ifdef LOCAL_CAMP
  screen.setRotation(1);
#else
  screen.setRotation(2);
#endif
#endif
  screen.setSwapBytes(true);
  pinMode(TFT_BL, OUTPUT);
  digitalWrite(TFT_BL, TFT_BACKLIGHT_ON);
  {
    Preferences prefs;
    BacklightSettings saved;
    if (prefs.begin(configNamespace, true) &&
        prefs.getBytes("backlight-v1", &saved, sizeof(saved)) == sizeof(saved) &&
        saved.bright >= 1 && saved.bright <= 100 && saved.dim <= saved.bright &&
        saved.idleSeconds <= 3600) {
      backlight = saved;
    }
  }
  backlightPwm = ledcSetup(backlightChannel, 5000, 8) > 0;
  if (backlightPwm) ledcAttachPin(TFT_BL, backlightChannel);
  setBacklight(false);
  lastInteraction = millis();
  pinMode(bootPin, INPUT_PULLUP);
#if defined(KING_146)
  // Display and touch share the reset expander.
#elif defined(CYD_CAMP_KING)
  Wire.begin(4, 5);
  pinMode(touchReset, OUTPUT);
  digitalWrite(touchReset, LOW);
  delay(10);
  digitalWrite(touchReset, HIGH);
  delay(50);
  pinMode(touchInterrupt, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(touchInterrupt), signalTouch, FALLING);
#else
  touch.begin();
#if !defined(WAVESHARE_LCD_2) || defined(LOCAL_CAMP)
  cardRaid.begin();
#ifdef LOCAL_CAMP
  dungeonParty::bindAnimation();
#endif
#endif
#endif
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
#if defined(WAVESHARE_LCD_2) && defined(LOCAL_CAMP)
  WiFi.setSleep(false); // No reliable VBUS input: prioritize OTA reachability.
#endif
  WiFi.begin();
#ifdef LOCAL_CAMP
  sntp_set_time_sync_notification_cb(localCamp::timeSynced);
  configTzTime("EST5EDT,M3.2.0/2,M11.1.0/2","time.cloudflare.com","pool.ntp.org");
#else
  configTime(0, 0, "time.cloudflare.com", "pool.ntp.org");
#endif
  wifi.setConfigPortalBlocking(false);
  wifi.setConfigPortalTimeout(120);
  wifi.setDebugOutput(false);
#if defined(KING_146) || (defined(WAVESHARE_LCD_2) && !defined(LOCAL_CAMP))
#ifndef KING_146
  if (!wifi.getWiFiIsSaved()) wifi.startConfigPortal(setupNetwork);
#endif
#endif
  updates = xQueueCreate(1, sizeof(Snapshot));
  commands = xQueueCreate(1, sizeof(Command));
#ifdef LOCAL_CAMP
  localCamp::blocked = !localCamp::begin();
  if(!localCamp::blocked && localCamp::legacy()) localCamp::blocked=!localCamp::loadEvent();
  if(!localCamp::blocked && localCamp::legacy()) localCamp::blocked=!localCamp::loadTraining();
  if(!localCamp::blocked) care::begin();
  ArduinoOTA.onStart([]() {
#if defined(WAVESHARE_LCD_2) && !defined(KING_146)
    rival_runtime::invalidate();
#endif
    // ArduinoOTA onStart executes after authentication and Update.begin(),
    // before image data. Abort leaves no bootable new image if storage
    // cannot be safely checkpointed, or an SD/non-app update is requested.
    if (ArduinoOTA.getCommand() != U_FLASH || artPack::pending || maintenance::authorized ||
        !localCamp::checkpointForOta()) {
      Update.abort();
      return;
    }
    // Flush deferred optional care/friendship writes, without overwriting
    // an unreadable optional record. Existing saved badges persist in radio.
    auto &db = localCamp::storage;
    if (care::dirty && care::writable) {
      if (db.putBytes("care1", care::saved, sizeof care::saved) != sizeof care::saved) {
        Update.abort(); return;
      }
      care::dirty = false;
    }
    if (life::dirty) {
      life::transfer(false);
      if (db.putBytes("friends1", life::history, sizeof life::history) != sizeof life::history) {
        Update.abort(); return;
      }
      life::dirty = false;
    }
  });
  if (!updates || !commands) {
#elif defined(KING_146)
  backlight.idleSeconds = 0;
  if (!updates || !commands) {
#else
  if (!updates || !commands || xTaskCreate(poll, "camp-http", 14336, nullptr, 1, nullptr) != pdPASS) {
#endif
    screen.fillScreen(TFT_BLACK);
    screen.drawString("Unable to start Camp", 8, 20, 2);
    for (;;) delay(1000);
  }
}

void loop() {
#ifdef KING_146
  king146::servicePower();
#ifndef KING_GAME_146
  pollUsage();
  if ((fiveHourLeft >= 0 || weeklyLeft >= 0) && millis() - usageReceived >= 90000) {
    fiveHourLeft = weeklyLeft = -1;
    redraw = true;
  }
#endif
#endif
  provision();
  wifi.process();
#if defined(WAVESHARE_LCD_2) && defined(LOCAL_CAMP)
  cydOta::recoverNetwork(wifi.getConfigPortalActive());
#endif
  cydOta::serviceOta(WiFi.status() == WL_CONNECTED, wifi.getConfigPortalActive()
#ifdef LOCAL_CAMP
                     , localCamp::otaSafe()
#endif
                     );
#ifdef LOCAL_CAMP
#ifndef KING_GAME_146
  maintenance::poll();
#else
  kingManagement::poll();
#endif
#if defined(WAVESHARE_LCD_2) && !defined(KING_146)
  const auto &rivalTraining=localCamp::activation.training;
  const bool rivalRadio=multiplayer::rivalRadioNeeded(rivalTraining.rivalRallyId(),
                                                     rivalTraining.rivalCoop().counter);
  rival_runtime::service(!rivalRadio || wifi.getConfigPortalActive() || Update.isRunning() ||
                         maintenance::authorized || artPack::pending, millis());
  rival_runtime::serviceLive(millis());
#endif
#endif
  static uint32_t bootPressed = 0;
  if (digitalRead(bootPin) == LOW) {
    wakeBacklight();
    if (!bootPressed) bootPressed = millis();
  } else if (bootPressed) {
    if (millis() - bootPressed >= 3000) {
      wifi.startConfigPortal(setupNetwork);
      redraw = true;
    }
    bootPressed = 0;
  }

#if defined(LOCAL_CAMP) || defined(KING_146)
  static bool portal = false;
  if (portal != wifi.getConfigPortalActive()) {
    portal = !portal;
    redraw = true;
  }
#endif
#ifdef LOCAL_CAMP
  localCamp::tick();
  defense::prepare(!localCamp::blocked && localCamp::fighting());
#endif
  static int pressed = -1;
  static unsigned touches = 0, misses = 0;
  static Snapshot next{};
  if (xQueueReceive(updates, &next, 0) == pdTRUE) {
    if (pending && next.completed != snapshot.completed) pending = false;
    if (next.status != Status::Online) next.player = snapshot.player;
    if (memcmp(&snapshot, &next, sizeof(snapshot)) != 0) {
      const bool menuChanged = snapshot.player.count != next.player.count ||
          memcmp(snapshot.player.options, next.player.options, sizeof(next.player.options)) != 0;
      if (pressed >= 0 && (snapshot.status != next.status ||
          snapshot.player.revision != next.player.revision || menuChanged)) {
        pressed = noActionTarget;
      }
      if (menuChanged) {
        page = 0;
        infoPage = 0;
      }
      snapshot = next;
      redraw = true;
    }
  }
#ifdef LOCAL_CAMP
  const bool sleeping = bedtimeScreen::scheduled() && !localCamp::worldView();
  if (sleeping != bedtimeScreen::active) {
    localCamp::checkpointTraining(true);
    bedtimeScreen::active = sleeping;
    care::down = care::dragging = care::menu = clearing::live = false;
    if (pressed >= 0) pressed = noActionTarget;
    raidFooterValid = false;
    redraw = true;
    if (sleeping) {
      bedtimeScreen::draw();
#ifdef KING_GAME_146
      king146::requestPresent();
#endif
    }
    else {
      screen.fillScreen(panel);
      wakeBacklight();
    }
  }
  care::poll(millis(),clearing::live&&!localCamp::chiefScreen&&!dimmed.load()&&!wifi.getConfigPortalActive());
  // The board has no VBUS input. Use the existing charge estimate for the
  // alert's plugged-in behavior, and allow a battery alert to dim after 30s.
  static uint32_t alertSerial=0;
  const auto &worldEvent=localCamp::activation.training.encounter();
  const bool pendingWorld=localCamp::worldView() &&
    worldEvent.phase==living_encounters::Phase::Pending;
  if (pendingWorld && (alertSerial!=worldEvent.serial ||
      (idleClock::chargeEstimate().powered && dimmed.load()))) {
    alertSerial=worldEvent.serial;
    wakeBacklight();
  }
  if (!pendingWorld) alertSerial=0;
#endif
  const int target = touchTarget();
  if (target >= 0) {
    const bool waking = dimmed.load();
    wakeBacklight();
    misses = 0;
    if (waking) pressed = noActionTarget;
    else if (pressed < 0) pressed = target;
    else if (pressed != target) pressed = noActionTarget;
    if (touches < 2) ++touches;
  } else if (pressed >= 0 && ++misses >= 2) {
#ifdef LOCAL_CAMP
    if(care::down) {
      if(pressed==16 && clearing::live && !wifi.getConfigPortalActive() && careLeaderTouch==0 &&
         !care::dragging && !care::menu && !care::stroke.pet()) {
        care::down=false;
        pressed=20;
      }
      else if(pressed==16 && clearing::live && !wifi.getConfigPortalActive()) care::release(millis());
      else care::down=care::dragging=false;
    }
    careLeaderTouch=-1;
    if (pressed>=10 && pressed<15 && touches>=2 && clearing::live && !wifi.getConfigPortalActive())
      life::tap(pressed-10,millis());
#endif
#if !defined(KING_146) || defined(KING_GAME_146)
    if ((pressed < noActionTarget || (pressed>=20 && pressed<=24)) && touches >= 2 &&
        !wifi.getConfigPortalActive()) touchAction(pressed);
#endif
    pressed = -1;
    touches = 0;
  }
  if (wifi.getConfigPortalActive()) {
    wakeBacklight();
  }
#ifdef LOCAL_CAMP
  else if (sleepPolicy::shouldDim(dimmed.load(), pendingWorld,
             idleClock::chargeEstimate().powered, millis()-lastInteraction, backlight.idleSeconds)) {
#else
  else if (!dimmed.load() && backlight.idleSeconds &&
             millis() - lastInteraction >= backlight.idleSeconds * 1000UL) {
#endif
    setBacklight(true);
  }
#ifdef LOCAL_CAMP
  if (idleClock::update(millis(), sleeping, localCamp::trainingBusy() || localCamp::openingChief) || sleeping) {
    delay(10);
    return;
  }
  if(multiplayer::enabled && nearby::visible && !dimmed.load() && !wifi.getConfigPortalActive()) nearby::animate();
#endif
  if(pressed==16 && care::down && millis()-clearing::lastFrame>=60)
    drawScene(portraitHeight,false);
  if (pressed < 0 && (!dimmed.load() || backlight.dim != 0)) {
    const uint32_t now = millis();
    const bool waiting = pending && now - actionStartedAt >= actionStatusDelayMs;
    if (showActionStatus != waiting) {
      showActionStatus = waiting;
      redraw = true;
    }
#if !defined(CYD_CAMP_KING) || defined(KING_146)
    // Keep the last known orientation and frame until Camp confirms the return.
    const bool watching = snapshot.player.onExpedition && !wifi.getConfigPortalActive();
    if (watching != landscapeRaid) {
      landscapeRaid = watching;
#ifndef KING_146
      raidFooterValid = false;
#ifndef LOCAL_CAMP
      screen.setRotation(watching ? 1 : 2);
#endif
#endif
      screen.fillScreen(panel);
      page = infoPage = 0;
      if (watching) screen.drawCentreString("Loading Dungeon...", screen.width() / 2, 104, 2);
      redraw = true;
    }
    if (!watching || dimmed.load()) scene.ready.store(false);
#endif
    if (redraw) {
      render();
#ifdef KING_146
      king146::requestPresent();
#endif
      lastIdleFrame = now;
      redraw = false;
    }
#if !defined(CYD_CAMP_KING) || defined(KING_146)
    if (watching && !dimmed.load() && scene.ready.load()) paintRaid();
#ifndef CYD_CAMP_KING
    if (watching && !dimmed.load() && snapshot.status == Status::Online) cardRaid.draw(millis());
#endif
#endif
#ifdef LOCAL_CAMP
    if (localCamp::worldView() && !dimmed.load() && !wifi.getConfigPortalActive() &&
        now-chiefFrameAt>=120) {
      drawLivingScene(now);
    } else
#endif
    if (portraitHeight && !wifi.getConfigPortalActive() && !dimmed.load() &&
               now - lastIdleFrame >= idleFrameMs[idleStep]) {
      idleStep = (idleStep + 1) % (sizeof(idleFrameMs) / sizeof(idleFrameMs[0]));
      drawScene(portraitHeight, false);
#ifdef KING_146
      king146::requestPresent();
#endif
      lastIdleFrame = now;
    }
#ifdef LOCAL_CAMP
    else if (localCamp::tribalView() && !dimmed.load() && !wifi.getConfigPortalActive() &&
             now-chiefFrameAt>=120) {
      drawTribalCombat(now);
    }
    else if (localCamp::combatView() && !dimmed.load() && !wifi.getConfigPortalActive() &&
             now-chiefFrameAt>=120) {
      drawChiefCombat(now, !chiefFrameAt || now-chiefFrameAt>500);
    }
    else if (localCamp::chiefScreen && !localCamp::legacy() && !localCamp::blocked &&
             localCamp::circleMenu==localCamp::CircleMenu::Manage && !dimmed.load() &&
             !wifi.getConfigPortalActive() && now-chiefPortraitAt>=100) {
      idleStep=(idleStep+1)%(sizeof(idleFrameMs)/sizeof(idleFrameMs[0]));
      drawCirclePortrait(now);
    }
    else if (localCamp::chiefScreen && !localCamp::legacy() && !localCamp::blocked &&
             localCamp::circleMenu==localCamp::CircleMenu::None &&
             !localCamp::openingChief && localCamp::combatMenu==localCamp::CombatMenu::None &&
             !localCamp::combatView() && !dimmed.load() && !wifi.getConfigPortalActive() &&
             now-chiefPortraitAt>=idleFrameMs[idleStep]) {
      idleStep=(idleStep+1)%(sizeof(idleFrameMs)/sizeof(idleFrameMs[0]));
      drawChiefPanel(now,true);
    }
    else if (portraitHeight && (clearing::live || localCamp::fighting()) && !dimmed.load() &&
             !wifi.getConfigPortalActive() && now - clearing::lastFrame >= 120) {
      drawScene(portraitHeight, false);
    }
#endif
  }
#ifdef KING_GAME_146
  // Coalesce all drawing in this loop into one transfer. Static screens
  // retain their last frame without consuming display bandwidth.
  if (king146::presentLatch.take(!dimmed.load())) {
    king146::present();
  }
#endif
  delay(10);
}
