#include "config.h"
#include "system_control.h"
#include "game_logic.h"
#include "display.h"
#include "encoder.h"
#include "stepper.h"
#include "settings.h"

// ---- クアドラチャデコード ----
// 200µs毎(5kHz)にA/B相をサンプリングし、状態遷移テーブルで±1カウントを蓄積。
// EC11系は1デテント=4カウントなので、±4たまった時点で1デテントとして通知する。
// 回転方向が逆の場合はconfig.hのENC_A_PIN/ENC_B_PINを入れ替えること。
static const int8_t QDEC_TABLE[16] = {
     0, +1, -1,  0,
    -1,  0,  0, +1,
    +1,  0,  0, -1,
     0, -1, +1,  0
};

static portMUX_TYPE enc_mux = portMUX_INITIALIZER_UNLOCKED;

static uint8_t          prevAB = 0;
static int8_t           qAccum = 0;
static volatile int16_t detents = 0;   // ISRが加算、encoder_idleが消費

// ---- プッシュスイッチ(switch_scan.cppと同じデバウンス/長押しロジック) ----
static int lastSteadyState = HIGH;
static int lastFlickerableState = HIGH;
static int currentState;
static unsigned long holdTimer = 0;
static unsigned long lastDebounceTime = 0;

static volatile bool pushFlag = false;
static volatile bool holdFlag = false;

void encoder_setup() {
    pinMode(ENC_A_PIN, INPUT_PULLUP);
    pinMode(ENC_B_PIN, INPUT_PULLUP);
    pinMode(ENC_SW_PIN, INPUT_PULLUP);
    prevAB = (digitalRead(ENC_A_PIN) << 1) | digitalRead(ENC_B_PIN);
}

void IRAM_ATTR encoder_scan_int() {
    // --- 回転 ---
    uint8_t ab = (digitalRead(ENC_A_PIN) << 1) | digitalRead(ENC_B_PIN);
    if (ab != prevAB) {
        qAccum += QDEC_TABLE[(prevAB << 2) | ab];
        prevAB = ab;
        if (qAccum >= 4) {
            portENTER_CRITICAL_ISR(&enc_mux);
            detents++;
            portEXIT_CRITICAL_ISR(&enc_mux);
            qAccum = 0;
        } else if (qAccum <= -4) {
            portENTER_CRITICAL_ISR(&enc_mux);
            detents--;
            portEXIT_CRITICAL_ISR(&enc_mux);
            qAccum = 0;
        }
    }

    // --- プッシュスイッチ ---
    currentState = digitalRead(ENC_SW_PIN);

    if (currentState != lastFlickerableState) {
        lastDebounceTime = millis();
        lastFlickerableState = currentState;
    }

    if ((millis() - lastDebounceTime) > DEBOUNCE_TIME) {
        if (lastSteadyState == HIGH && currentState == LOW) {
            holdTimer = millis();
        } else if (lastSteadyState == LOW && currentState == HIGH) {
            if (millis() - holdTimer > HOLD_TIME) {
                holdFlag = true;
            } else {
                pushFlag = true;
            }
        }
        lastSteadyState = currentState;
    }
}

void encoder_idle() {
    // スイッチスキャン無効中(ゲーム開始演出中など)はイベントを破棄する
    if (!isSwScanEnabled()) {
        portENTER_CRITICAL(&enc_mux);
        detents = 0;
        portEXIT_CRITICAL(&enc_mux);
        pushFlag = false;
        holdFlag = false;
        return;
    }

    portENTER_CRITICAL(&enc_mux);
    int16_t d = detents;
    detents = 0;
    portEXIT_CRITICAL(&enc_mux);

    // --- SETTINGS画面: 回転=項目選択/値編集、押し=編集開始/確定セーブ、長押し=セレクトへ戻る ---
    if (isSettingsViewActive()) {
        if (d != 0) settings_rotate(d);
        if (pushFlag) {
            pushFlag = false;
            settings_push();
        }
        if (holdFlag) {
            holdFlag = false;
            settings_close();
            display_select_mode();
        }
        return;
    }

    // --- 回転: セレクト画面でのモード選択 ---
    if (d != 0 && isSelectViewActive()) {
        const int n = NUM_SELECTABLE_MODES;
        int m = static_cast<int>(getGameMode()) - 1;  // 0..n-1
        m = ((m + d) % n + n) % n;                    // 双方向ラップアラウンド
        setGameMode(static_cast<GameMode>(m + 1));
        // モード名のスライドイン方向を回転方向に一致させる(左回転=左から、右回転=右から)
        // ※detentsの符号と体感の左右は実機確認で決定(2026-07-16): d<0=左回転
        display_select_mode(false, d < 0 ? -1 : +1);
    }

    // --- 押し(短): セレクト=ゲーム開始(SETTINGS選択中は設定画面へ) / ゲーム中=同モード再スタート ---
    if (pushFlag) {
        pushFlag = false;
        if (isSelectViewActive()) {
            if (getGameMode() == GameMode::SETTINGS) {
                settings_open();   // selectViewActiveはtrueのまま(サブ状態)
            } else {
                start_shooting_mode();
                setSelectViewActive(false);
            }
        } else {
            start_shooting_mode();
        }
    }

    // --- 押し(長): ゲーム中=セレクト画面へ戻る ---
    if (holdFlag) {
        holdFlag = false;
        if (!isSelectViewActive()) {
            stepper_motion_stop();  // セレクト画面へ戻る → スライダー停止
            display_select_mode();
            setStopwatchEnable(false);
            setSelectViewActive(true);
        }
    }
}
