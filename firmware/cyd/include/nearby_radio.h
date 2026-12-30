#pragma once
#include "radio_transport.h"
namespace nearby {
Link link;
bool visible=false, fault=false;
uint32_t badges=0, sent=0, selected=0;
const uint8_t other[] = {0xb8,0x1f,0x3f,campSeat==1?0xc8:0xc9,
                         campSeat==1?0x33:0x13,campSeat==1?0x28:0x98};
const char *const titles[]={"Nearby","Ant visits Cat","Cat visits Ant","Co-op expedition","Friendly duel"};

bool radio() {
  static_assert(sizeof(Packet)==radio_wire::legacySize,"Review legacy radio layout");
  return radio_transport::begin(other) && radio_transport::addPeer(other);
}
void choose(Mode mode) {
  link.open(esp_random(),badges,mode);
  selected=millis();
}
void action(const char *key,Preferences &store) {
  if(!strcmp(key,"near")) {
    visible=true;
    fault=!radio();
    badges=store.getUInt("badges-v1",0);
    choose(Lobby);
  } else if(!strcmp(key,"home")) visible=false;
  else if(!strcmp(key,"cancel")) choose(Lobby);
  else if(!strcmp(key,"ant")) choose(AntVisits);
  else if(!strcmp(key,"cat")) choose(CatVisits);
  else if(!strcmp(key,"coop")) choose(Quest);
  else if(!strcmp(key,"duel")) choose(Duel);
}
bool service(Preferences &store) {
  uint32_t now=millis();
  static uint32_t lastRetry=0;
  if (visible && !radio_transport::active() && now-lastRetry>=1000) {
    lastRetry=now;
    fault=!radio();
    if (!fault) choose(Lobby);
  }
  if(!visible || fault || now-sent<(campSeat==1?103u:113u)) return false;
  sent=now;
  Packet p;
  uint32_t merged=badges;
  if(radio_transport::pollLegacy(&p,sizeof p) && link.receive(p,now)) merged|=p.badges;
  if((link.paired && !link.live(now)) ||
     (!link.paired && link.out.mode && now-selected>45000)) choose(Lobby);
  link.tick(now);
  merged|=link.reward();
  // Publish only durable rewards. Union also repairs a missed final packet.
  if(merged!=badges) {
    if(store.putUInt("badges-v1",merged)!=4 || store.getUInt("badges-v1",0)!=merged)
      return fault=true;
    badges=link.out.badges=merged;
  }
  ++link.out.sequence;
  radio_transport::send(other,reinterpret_cast<const uint8_t*>(&link.out),sizeof(Packet));
  return true;
}
void describe(Player &p) {
  if(fault) {
    strcpy(p.lines,"Nearby unavailable. Reopen to retry.\n");
    p.options[p.count++]=Option{"home","Back"};
    return;
  }
  bool live=link.live(millis());
  if(!link.out.mode) {
    snprintf(p.lines,sizeof(p.lines),"Nearby   /   Star badges %d of 32\n%s\n%s\nChoose the same trip on both screens.\n",
      __builtin_popcount(badges),live?(campSeat==1?"Cat found":"Ant found"):"Open Tribe > Nearby on both camps",
      live?titles[link.peer.mode]:"Use the same Wi-Fi channel");
    p.options[p.count++]=Option{"home","Back"};
    if(live) {
      p.options[p.count++]=Option{"coop","Co-op expedition"};
      p.options[p.count++]=Option{"ant","Ant visits Cat"};
      p.options[p.count++]=Option{"cat","Cat visits Ant"};
      p.options[p.count++]=Option{"duel","Friendly duel"};
    }
  } else {
    snprintf(p.lines,sizeof(p.lines),"%s\n%s\n",titles[link.out.mode],
      link.paired?"": "Choose this trip on the other camp");
    p.options[p.count++]=Option{"cancel","Return home"};
  }
}
}
