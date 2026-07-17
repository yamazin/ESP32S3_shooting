// ゲーム全般設定(SETTINGS画面)
// セレクト画面でSETTINGSを選んで決定(エンコーダーpush/スイッチhold)すると開く。
//  - MOT      : ゲーム中のスライダー動作 (SLIDE=左右往復 / RANDOM=ランダム区画移動)
//  - TH1〜TH3 : ヒット速度のポイント閾値 [km/h]。TH1<TH2<TH3を常に強制し、
//               編集時は隣の閾値を超えない範囲でクランプする
//  - TRY      : SPEED_KINGの試合回数 (10〜30)
// 項目は5つで1画面(4行)に入り切らないため、カーソルが下端を越えるとページめくりする。
// 操作: 回転=項目選択 → push=編集開始 → 回転=値変更 → push=確定+セーブ → 長押し=セレクトへ
#include <Preferences.h>
#include "config.h"
#include "system_control.h"
#include "display.h"
#include "settings.h"

#define TH_MIN 1
#define TH_MAX 30
#define TRY_MIN 10
#define TRY_MAX 30
#define TRY_DEFAULT 25          // 従来の固定値(tryCount<26)と同じ

#define NUM_SETTING_ITEMS 5     // MOT / TH1 / TH2 / TH3 / TRY

// NVS未保存時のデフォルト(config.hの従来値)
static uint8_t _motion = 0;  // 0=SLIDE(往復) / 1=RANDOM
static uint8_t _th1 = (uint8_t)SPEED_THR_PT1_KMPH;
static uint8_t _th2 = (uint8_t)SPEED_THR_PT2_KMPH;
static uint8_t _th3 = (uint8_t)SPEED_THR_PT3_KMPH;
static uint8_t _trials = TRY_DEFAULT;

static uint8_t _cursor  = 0;      // 0=MOT 1=TH1 2=TH2 3=TH3 4=TRY
static bool    _editing = false;

static Preferences prefs;

StepperMotionMode getMotionSetting() {
    return _motion ? STEPPER_MOTION_RANDOM : STEPPER_MOTION_SWEEP;
}
float getSpeedTh1() { return _th1; }
float getSpeedTh2() { return _th2; }
float getSpeedTh3() { return _th3; }
int   getSpeedKingTrials() { return _trials; }

void settings_load() {
    prefs.begin("bbs", false);
    _motion = prefs.getUChar("motion", _motion) ? 1 : 0;
    _th1    = prefs.getUChar("th1", _th1);
    _th2    = prefs.getUChar("th2", _th2);
    _th3    = prefs.getUChar("th3", _th3);
    _trials = prefs.getUChar("try", _trials);
    prefs.end();

    // 壊れた値はデフォルトへ(範囲外、またはTH1<TH2<TH3を満たさない)
    if (_th1 < TH_MIN || _th3 > TH_MAX || _th1 >= _th2 || _th2 >= _th3) {
        _th1 = (uint8_t)SPEED_THR_PT1_KMPH;
        _th2 = (uint8_t)SPEED_THR_PT2_KMPH;
        _th3 = (uint8_t)SPEED_THR_PT3_KMPH;
    }
    if (_trials < TRY_MIN || _trials > TRY_MAX) _trials = TRY_DEFAULT;
    Serial.printf("[settings] load: motion=%s th=%d/%d/%d try=%d\n",
                  _motion ? "RANDOM" : "SLIDE", _th1, _th2, _th3, _trials);
}

static void settings_save() {
    prefs.begin("bbs", false);
    prefs.putUChar("motion", _motion);
    prefs.putUChar("th1", _th1);
    prefs.putUChar("th2", _th2);
    prefs.putUChar("th3", _th3);
    prefs.putUChar("try", _trials);
    prefs.end();
    Serial.printf("[settings] save: motion=%s th=%d/%d/%d try=%d\n",
                  _motion ? "RANDOM" : "SLIDE", _th1, _th2, _th3, _trials);
}

void settings_open() {
    _cursor  = 0;
    _editing = false;
    setSettingsViewActive(true);
    display_settings(_cursor, _editing);
    Serial.println("[settings] open");
}

void settings_rotate(int d) {
    if (!_editing) {
        // 項目選択(全項目を通してラップアラウンド)。ページはdisplay_settings側が
        // cursor/4で算出するので、下端を越えると自動的にページめくりになる。
        // 早回しでdが±2以上になっても正しく巡回する
        const int n = NUM_SETTING_ITEMS;
        _cursor = (uint8_t)((((int)_cursor + d) % n + n) % n);
    } else {
        switch (_cursor) {
            case 0: if (d != 0) _motion = !_motion; break;  // 2値トグル
            case 1: _th1 = (uint8_t)constrain((int)_th1 + d, TH_MIN,        (int)_th2 - 1); break;
            case 2: _th2 = (uint8_t)constrain((int)_th2 + d, (int)_th1 + 1, (int)_th3 - 1); break;
            case 3: _th3 = (uint8_t)constrain((int)_th3 + d, (int)_th2 + 1, TH_MAX); break;
            case 4: _trials = (uint8_t)constrain((int)_trials + d, TRY_MIN, TRY_MAX); break;
            default: break;
        }
    }
    display_settings(_cursor, _editing);
}

void settings_push() {
    if (!_editing) {
        _editing = true;           // 編集開始(値が黄色になる)
    } else {
        _editing = false;          // 確定してセーブ、項目選択に戻る
        settings_save();
    }
    display_settings(_cursor, _editing);
}

void settings_close() {
    if (_editing) {                // 編集途中の長押しは値を確定してからセーブ
        _editing = false;
        settings_save();
    }
    setSettingsViewActive(false);
    Serial.println("[settings] close");
}
