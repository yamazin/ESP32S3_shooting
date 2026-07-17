#include "config.h"
#include "system_control.h"
#include "switch_scan.h"
#include "game_logic.h"
#include "display.h"
#include "stepper.h"
#include "settings.h"

//スイッチ管理
static int lastSteadyState = HIGH;       // the previous steady state from the input pin
static int lastFlickerableState = HIGH;  // the previous flickerable state from the input pin
static int currentState;                // the current reading from the input pin
static int holdTimer = 0;                // the current reading from the input pin

static unsigned long lastDebounceTime = 0;  // the last time the output pin was toggled

static volatile bool pushFlag = false;
static volatile bool holdFlag = false;

void IRAM_ATTR switch_scan_int() {
  uint16_t holdTime;
  // read the state of the switch/button:
  currentState = digitalRead(BUTTON_PIN);

  if (currentState != lastFlickerableState) {
    lastDebounceTime = millis();
    lastFlickerableState = currentState;
  }

  if ((millis() - lastDebounceTime) > DEBOUNCE_TIME) {
    if(lastSteadyState == HIGH && currentState == LOW){
      //Serial.println("The button is pressed");
      holdTimer = millis();
    }

    else if(lastSteadyState == LOW && currentState == HIGH) {
      holdTime = millis() - holdTimer;
      if(holdTime > HOLD_TIME){
        //Serial.println("The button is holded");        
        holdFlag = true;
      } else {
        //Serial.println("The button is released");
        pushFlag = true;
      }
    }
    lastSteadyState = currentState;    
  }
}

//スイッチ　一瞬押し動作
void switch_push() {
  if(pushFlag){
    if (isSettingsViewActive()) {
      // 設定画面では本体スイッチのpushは使わない(回転が無く項目操作できないため、
      // 操作はエンコーダーに集約。誤操作防止で読み捨てる)
    } else if (isSelectViewActive()) {
      //カーソル移動
      int m = static_cast<int>(getGameMode());
      m++;
      if (m > NUM_SELECTABLE_MODES) {
        m = 1;
      }
      setGameMode(static_cast<GameMode>(m));
      display_select_mode();
    } else {
      start_shooting_mode();
    }
    pushFlag = false;
  }
}

//スイッチ長押し（モード変更が必ず発生）
//mode 0:select   mode 1-6:battle category
void switch_hold() {
  if(holdFlag) {
    if (isSettingsViewActive()) {
      settings_close();       // 編集中なら確定+セーブしてセレクト画面へ戻る
      display_select_mode();
    } else if(isSelectViewActive()) {
      if (getGameMode() == GameMode::SETTINGS) {
        settings_open();      // SETTINGS選択中のholdは設定画面へ
      } else {
        start_shooting_mode();
        setSelectViewActive(false);
      }
    } else {
      stepper_motion_stop();  // セレクト画面へ戻る → スライダー停止
      display_select_mode();
      setStopwatchEnable(false);
      setSelectViewActive(true);
    }
    holdFlag = false;
  }
}