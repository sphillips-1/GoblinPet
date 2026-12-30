#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
using std::min;

class String {
  std::string value;
public:
  String(const char *s) : value(s) {}
  unsigned length() const { return value.size(); }
  void remove(unsigned n) { value.erase(n); }
  void toCharArray(char *out, unsigned n) const {
    if (n) { std::strncpy(out,value.c_str(),n); out[n-1]=0; }
  }
  String operator+(const char *s) const { return String((value+s).c_str()); }
  String &operator+=(const char *s) { value+=s; return *this; }
};
class TFT_eSPI {};
class TFT_eSprite {
public:
  inline static int physicalTransactions=0;
  explicit TFT_eSprite(TFT_eSPI *) {}
  void startWrite() { ++physicalTransactions; }
  void endWrite() { ++physicalTransactions; }
  void setTextColor(uint16_t) {}
  void setTextColor(uint16_t,uint16_t) {}
  int drawCentreString(const String &,int,int,int) { return 0; }
  int drawString(const String &,int,int,int) { return 0; }
  int textWidth(const String &,int) const { return 0; }
};
