#include "globals.h"
#include "LED_idle.h"
#include "points.h"
#include "colors.h"

static bool _led_flag1[3] = {false, false, false};  //点灯フラグ
static bool _led_flag2[3] = {false, false, false};  //消灯フラグ

void setLedFlag1(int index, bool value) {
  if (index >= 0 && index < 3) _led_flag1[index] = value;
}

bool getLedFlag1(int index) {
  if (index >= 0 && index < 3) return _led_flag1[index];
  return false;
}

void setLedFlag2(int index, bool value) {
  if (index >= 0 && index < 3) _led_flag2[index] = value;
}

bool getLedFlag2(int index) {
  if (index >= 0 && index < 3) return _led_flag2[index];
  return false;
}

void LED_shooting_idle() {
  static long countdown[3] = {0};

  //点灯処理
  for (int i = 0; i < 3; i++) {
    if (_led_flag1[i]) {
      switch (getPt()) {
        case 0:  pixels.setPixelColor(i, LED_DIM_CYAN); break;
        case 1:  pixels.setPixelColor(i, LED_MID_GREEN); break;
        case 2:  pixels.setPixelColor(i, LED_ORANGE); break;
        case 3:  pixels.setPixelColor(i, LED_WHITE); break;
        case 4:  pixels.setPixelColor(i, LED_RED); break;
        default: break;
      }
      pixels.show();
      countdown[i] = millis();
      _led_flag1[i] = false;
      _led_flag2[i] = true;
    }
  }

  //消灯処理
  for (uint8_t i = 0; i < 3; i++) {
    if (_led_flag2[i]) {
      if (millis() - countdown[i] > 150) {
        pixels.setPixelColor(i, LED_BLACK);
        pixels.show();
        _led_flag2[i] = false;
      }
    }
  }
}

void LED_flashban_idle(){
  static long countdown[3] = {0};

  //点灯処理
  for (int i = 0; i < 3; i++) {
    if (_led_flag1[i]) {
      switch (getPt()) {
        case 0:  pixels.setPixelColor(i, LED_DIM_CYAN); break;
        case 1:  pixels.setPixelColor(i, LED_MID_GREEN); break;
        case 2:  pixels.setPixelColor(i, LED_ORANGE); break;
        case 3:  pixels.setPixelColor(i, LED_WHITE); break;
        case 4:  pixels.setPixelColor(i, LED_RED); break;
        default: break;
      }
      pixels.show();
      countdown[i] = millis();
      _led_flag1[i] = false;
      _led_flag2[i] = true;
    }
  }

  //消灯処理
  for (uint8_t i = 0; i < 3; i++) {
    if (_led_flag2[i]) {
      if (millis() - countdown[i] > 150) {
        pixels.setPixelColor(i, LED_BLACK);
        pixels.show();
        _led_flag2[i] = false;
      }
    }
  }
}