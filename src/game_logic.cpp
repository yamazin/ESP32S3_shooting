#include "globals.h"
#include "system_control.h"
#include "points.h"
#include "LED_idle.h"
#include "display_scheduler.h"
#include "game_logic.h"
#include "colors.h"
#include "stepper.h"
#include "settings.h"

static uint8_t random_shot_pending = 9;
static uint8_t set_shot_pending = 9;

volatile long speedTimer = 100;
volatile uint8_t speedTimerFlag = 0;
static int speedTimerBuf = 0;
static long speedTimerSum = 0;
static uint8_t tryCount = 0;

uint8_t getTryCount()   { return tryCount; }
int getSpeedTimerBuf()  { return speedTimerBuf; }
long getSpeedTimerSum() { return speedTimerSum; }

void start_shooting_mode() {
  // SETTINGSはゲームモードではないので開始しない(通常経路では到達しないが、
  // SETTINGS >= FLASH_BAN が成立してしまうため安全弁として弾く)
  if (getGameMode() == GameMode::SETTINGS) return;

  setHitScanEnable(false);
  setSwScanEnable(false);
  setStopwatchEnable(false);
  stepper_motion_stop();  // スタート演出中はスライダーを止める(activateGameで再開)

  setGameHitCount(0);
  setGamePoint(0);

  if (getGameMode() == GameMode::CLASSIC) {
    setFreezeTime(4000);
  } else {
    setFreezeTime(1000);
  }

  if (getGameMode() >= GameMode::FLASH_BAN) {
    random_shot_pending = 9;
    set_shot_pending = 9;
  }

  // 全モード共通でスタート演出(READY!?→FIGHT!!)を経由し、演出末尾のactivateGame()で
  // スキャン再有効化とステートマシン初期化を行う。
  // 旧コードはSPEED_KING/X3のみ即gameActive=trueにしていたが、その経路では
  // activateGame()が一切呼ばれないため、スイッチ/エンコーダー無効・ヒットスキャン無効・
  // random_shot_pending=9のままとなりゲーム開始も復帰も不能になる
  // (LCD_shooting_startviewはSPEED_KING用の初期画面(try/speed/ave)も持っている)。
  setGameActive(false);
  requestDraw(TASK_SHOOTING_START);
}

void activateGame() {
  setHitScanEnable(true);
  setSwScanEnable(true);
  setStopwatch(GAME_DURATION_SEC + 1);  // 61スタート(1秒ごとの描画+デクリメントで実質60秒遊べる)
  setStopwatchEnable(true);
  if (getGameMode() >= GameMode::FLASH_BAN) {
    random_shot_pending = 0;
  }
  if (getGameMode() == GameMode::FLASH_BAN_EX || getGameMode() == GameMode::FLASH_BAN_EX_B) {
    set_shot_pending = 0;
  }
  // スライダーの自動運転はスタート演出の赤シグナル2回目点灯時に開始済み(LCD_shooting_startview)
  setGameActive(true);
}

void hit_idle() {
  // ターゲットごとの直近ヒット時刻。CLASSICモードのフリーズ時間(400ms)中は
  // 同一ターゲットへの連続ヒットを無効化する（B_SHOOTINGはフリーズ時間が
  // 100msとごく短いため実質フリー連射のまま）。
  static unsigned long lastHitTime[3] = {0, 0, 0};

  if (isHitFlagSet()) {
    uint8_t target = getHitTarget();
    unsigned long freezeMs = getFreezeTime() / 10; // 100us単位 → ms

    if (millis() - lastHitTime[target] < freezeMs) {
      setHitFlag(false);
      return;
    }
    lastHitTime[target] = millis();

    setLedFlag1(target, true);
    Serial.println("shooting:hit!");

    calculatePoints(getSpeedKmh());
    setPointPositive(true);

    if (getPt()) {
      addGamePoint(getPt());
      addGameHitCount(1);
    }

    requestDraw(TASK_SHOOTING);

    setHitFlag(false);
  }
}

// State machine for FLASH_BAN / FLASH_BAN_B:
//  0        → LED off → 2
//  2        → wait 100ms → LED purple → 3
//  3        → wait 20ms → 1
//  1        → wait for hit
//               correct: calc, LED off, flag → 5
//               bad (B mode): red on → 6
//  5        → wait 200ms → 0 (next target)
//  6-9      → red blink sequence (75+75+150+100 ms) → 1 (same target, no re-roll)
void flashban_func_idle() {
  static uint8_t target = 0;
  static uint8_t bad_tgt = 0;
  static unsigned long timer = 0;

  switch (random_shot_pending) {
    case 0: // ターゲット選定・LED消灯してタイマー開始 → 2
      Serial.println("target set");
      target = random(0, 3);
      setLedFlag1(target, false);
      setLedFlag2(target, false);
      pixels.setPixelColor(target, LED_BLACK);
      pixels.show();
      timer = millis();
      random_shot_pending = 2;
      break;

    case 2: // 100ms待機後、ターゲットLEDを紫点灯 → 3
      if (millis() - timer >= 100) {
        pixels.setPixelColor(target, pixels.Color(100, 20, 100));
        pixels.show();
        timer = millis();
        random_shot_pending = 3;
      }
      break;

    case 3: // 20ms待機後、ヒット待ちへ → 1
      if (millis() - timer >= 20) {
        random_shot_pending = 1;
      }
      break;

    case 1: // ヒット待機。正解→5、誤(Bモード)→6、誤(非B)→無視して継続
      if (isHitFlagSet()) {
        if (getHitTarget() == target) {
          setHitFlag(false);
          pixels.setPixelColor(target, LED_BLACK);
          pixels.show();
          calculatePoints(getSpeedKmh());
          setPointPositive(true);
          if (getPt()) {
            addGamePoint(getPt());
            addGameHitCount(1);
          }
          Serial.println("hit!");
          setLedFlag1(target, true);
          requestDraw(TASK_SHOOTING);
          timer = millis();
          random_shot_pending = 5;
        } else {
          if (getGameMode() == GameMode::FLASH_BAN_B) {
            bad_tgt = getHitTarget();
            setHitFlag(false);
            calculatePoints(getSpeedKmh());
            pixels.setPixelColor(bad_tgt, pixels.Color(100, 0, 0));
            pixels.show();
            timer = millis();
            random_shot_pending = 6;
          } else {
            setHitFlag(false);
          }
        }
      }
      break;

    case 5: // 正解ヒット後200ms待機（NeoPixelフィードバック表示中）→ 0
      if (millis() - timer >= 200) {
        random_shot_pending = 0;
      }
      break;

    case 6: // 誤ターゲット赤点滅①：赤点灯済み、75ms待機後消灯 → 7
      if (millis() - timer >= 75) {
        pixels.setPixelColor(bad_tgt, LED_BLACK);
        pixels.show();
        timer = millis();
        random_shot_pending = 7;
      }
      break;

    case 7: // 誤ターゲット赤点滅②：消灯済み、75ms待機後再点灯 → 8
      if (millis() - timer >= 75) {
        pixels.setPixelColor(bad_tgt, pixels.Color(100, 0, 0));
        pixels.show();
        timer = millis();
        random_shot_pending = 8;
      }
      break;

    case 8: // 誤ターゲット赤点滅③：点灯済み、150ms待機後消灯・setLedFlag1 → 9
      if (millis() - timer >= 150) {
        pixels.setPixelColor(bad_tgt, LED_BLACK);
        pixels.show();
        setLedFlag1(bad_tgt, true);
        timer = millis();
        random_shot_pending = 9;
      }
      break;

    case 9: // 誤ターゲット赤点滅④：100ms待機後に減点処理・表示更新 → 1（同じターゲットのヒット待ちに戻る）
      if (millis() - timer >= 100) {
        setPointPositive(false);
        if (getPt()) {
          addGamePoint(-getPt());
          addGameHitCount(-1);
        }
        requestDraw(TASK_SHOOTING);
        Serial.println("bad target!");
        random_shot_pending = 1;
      }
      break;

    default:
      break;
  }
}

// State machine for FLASH_BAN_EX / FLASH_BAN_EX_B:
//  0        → init tgt_on[], set interval → 1 (fall through)
//  1        → continuous: spawn targets, expire targets, check hits
//               correct hit: calc, LED off → 5
//               bad hit (EX_B): red on → 6
//  5        → wait 200ms → 1
//  6-9      → red blink sequence (75+75+150+100 ms) → 1
void flashbanex_func_idle() {
  static uint8_t tgt = 0;
  static bool tgt_on[3] = {false, false, false};
  static long tgt_countdown[3] = {0};
  static long tgt_duration[3] = {0};
  static long count_interval = 0;
  static long count_set = 0;
  static uint8_t bad_tgt = 0;
  static unsigned long timer = 0;

  switch (set_shot_pending) {
    case 0: // 初期化：tgt_onリセット・出現インターバル設定 → 1（fall through）
      tgt_on[0] = tgt_on[1] = tgt_on[2] = false;
      count_interval = random(FLASHBAN_EX_SPAWN_MIN_MS, FLASHBAN_EX_SPAWN_MAX_MS);
      count_set = millis();
      set_shot_pending = 1;
      // fall through
    case 1: // 継続ループ：インターバルでターゲット出現、タイムアウト消灯、ヒット判定
      if ((millis() - count_set) > count_interval) {
        tgt = random(0, 3);
        tgt_on[tgt] = true;
        tgt_countdown[tgt] = millis();
        tgt_duration[tgt] = random(FLASHBAN_EX_ACTIVE_MIN_MS, FLASHBAN_EX_ACTIVE_MAX_MS);
        pixels.setPixelColor(tgt, pixels.Color(100, 20, 100));
        pixels.show();
        count_interval = random(FLASHBAN_EX_SPAWN_MIN_MS, FLASHBAN_EX_SPAWN_MAX_MS);
        count_set = millis();
      }

      for (uint8_t i = 0; i < 3; i++) {
        if (tgt_on[i]) {
          if (millis() - tgt_countdown[i] > tgt_duration[i]) {
            tgt_on[i] = false;
            pixels.setPixelColor(i, LED_BLACK);
            pixels.show();
          }
        }
      }

      if (isHitFlagSet()) {
        if (tgt_on[getHitTarget()]) {
          uint8_t hitTgt = getHitTarget();
          setHitFlag(false);
          pixels.setPixelColor(hitTgt, LED_BLACK);
          pixels.show();
          calculatePoints(getSpeedKmh());
          setPointPositive(true);
          if (getPt()) {
            addGamePoint(getPt());
            addGameHitCount(1);
          }
          setLedFlag1(hitTgt, true);
          tgt_on[hitTgt] = false;
          requestDraw(TASK_SHOOTING);
          timer = millis();
          set_shot_pending = 5;
        } else {
          if (getGameMode() == GameMode::FLASH_BAN_EX_B) {
            bad_tgt = getHitTarget();
            setHitFlag(false);
            calculatePoints(getSpeedKmh());
            pixels.setPixelColor(bad_tgt, pixels.Color(100, 0, 0));
            pixels.show();
            timer = millis();
            set_shot_pending = 6;
          } else {
            setHitFlag(false);
          }
        }
      }
      break;

    case 5: // 正解ヒット後200ms待機（NeoPixelフィードバック表示中）→ 1
      if (millis() - timer >= 200) {
        set_shot_pending = 1;
      }
      break;

    case 6: // 誤ターゲット赤点滅①：赤点灯済み、75ms待機後消灯 → 7
      if (millis() - timer >= 75) {
        pixels.setPixelColor(bad_tgt, LED_BLACK);
        pixels.show();
        timer = millis();
        set_shot_pending = 7;
      }
      break;

    case 7: // 誤ターゲット赤点滅②：消灯済み、75ms待機後再点灯 → 8
      if (millis() - timer >= 75) {
        pixels.setPixelColor(bad_tgt, pixels.Color(100, 0, 0));
        pixels.show();
        timer = millis();
        set_shot_pending = 8;
      }
      break;

    case 8: // 誤ターゲット赤点滅③：点灯済み、150ms待機後消灯・setLedFlag1 → 9
      if (millis() - timer >= 150) {
        pixels.setPixelColor(bad_tgt, LED_BLACK);
        pixels.show();
        setLedFlag1(bad_tgt, true);
        timer = millis();
        set_shot_pending = 9;
      }
      break;

    case 9: // 誤ターゲット赤点滅④：100ms待機後に減点処理・表示更新 → 1
      if (millis() - timer >= 100) {
        setPointPositive(false);
        if (getPt()) {
          addGamePoint(-getPt());
          addGameHitCount(-1);
        }
        requestDraw(TASK_SHOOTING);
        set_shot_pending = 1;
      }
      break;

    default:
      break;
  }
}

// State machine for SPEED_KING:
//  0        → init, LED red on target 1 → 1
//  1        → wait for hit
//               correct: calc (if tryCount>0), LED black → 10
//               wrong (tryCount>0): speedTimer+=100, LED red → 13
//  10-12    → flash sequence (100+100+20 ms), tryCount++ → 2
//  13-15    → red blink sequence (100+100+100 ms) → 1
//  2        → set next timer interval → 3
//  3        → wait for speedTimer countdown → light new target → 1
void speedKing_func_idle() {
  static uint8_t target = 0;
  static uint8_t bad_tgt = 0;
  static unsigned long timer = 0;

  switch (random_shot_pending) {
    case 0: // 初期化：カウンタリセット、ターゲット1番を赤点灯 → 1
      tryCount = 0;
      speedTimer = 0;
      speedTimerSum = 0;
      target = 1;
      pixels.setPixelColor(target, pixels.Color(150, 20, 20));
      pixels.show();
      random_shot_pending = 1;
      break;

    case 1: // ヒット待機。正解→10、誤(tryCount>0)→タイマーペナルティ後13
      if (isHitFlagSet()) {
        if (getHitTarget() == target) {
          setHitFlag(false);
          if (tryCount == 0) {
            Serial.println("speedking game start!");
          } else {
            calculatePoints(getSpeedKmh());
            speedTimerFlag = 0;
            speedTimerBuf = speedTimer;
            speedTimerSum += speedTimer;
            Serial.println("hit timer: ");
            Serial.println(speedTimerBuf);
          }
          pixels.setPixelColor(target, LED_BLACK);
          pixels.show();
          timer = millis();
          random_shot_pending = 10;
        } else {
          if (tryCount > 0) {
            speedTimer += 100;
            requestDraw(TASK_SHOOTING);
          }
          bad_tgt = getHitTarget();
          setHitFlag(false);
          pixels.setPixelColor(bad_tgt, pixels.Color(100, 0, 0));
          pixels.show();
          timer = millis();
          random_shot_pending = 13;
        }
      }
      break;

    case 10: // 正解ヒット①：100ms待機後にポイント対応色で点灯 → 11
      if (millis() - timer >= 100) {
        switch (getPt()) {
          case 0: pixels.setPixelColor(target, pixels.Color(0, 15, 15));    break;
          case 1: pixels.setPixelColor(target, pixels.Color(0, 150, 0));    break;
          case 2: pixels.setPixelColor(target, pixels.Color(255, 100, 0));  break;
          case 3: pixels.setPixelColor(target, pixels.Color(255, 255, 255));break;
          case 4: pixels.setPixelColor(target, pixels.Color(255, 0, 0));    break;
          default: break;
        }
        pixels.show();
        timer = millis();
        random_shot_pending = 11;
      }
      break;

    case 11: // 正解ヒット②：100ms待機後に消灯 → 12
      if (millis() - timer >= 100) {
        pixels.setPixelColor(target, LED_BLACK);
        pixels.show();
        timer = millis();
        random_shot_pending = 12;
      }
      break;

    case 12: // 正解ヒット③：20ms待機後にtryCountインクリメント・表示更新 → 2
      if (millis() - timer >= 20) {
        tryCount++;
        Serial.println("tryCount: ");
        Serial.println(tryCount);
        requestDraw(TASK_SHOOTING);
        random_shot_pending = 2;
      }
      break;

    case 13: // 誤ヒット赤点滅①：赤点灯済み、100ms待機後消灯 → 14
      if (millis() - timer >= 100) {
        pixels.setPixelColor(bad_tgt, LED_BLACK);
        pixels.show();
        timer = millis();
        random_shot_pending = 14;
      }
      break;

    case 14: // 誤ヒット赤点滅②：消灯済み、100ms待機後再点灯 → 15
      if (millis() - timer >= 100) {
        pixels.setPixelColor(bad_tgt, pixels.Color(100, 0, 0));
        pixels.show();
        timer = millis();
        random_shot_pending = 15;
      }
      break;

    case 15: // 誤ヒット赤点滅③：点灯済み、100ms待機後消灯、ヒット待ちへ → 1
      if (millis() - timer >= 100) {
        pixels.setPixelColor(bad_tgt, LED_BLACK);
        pixels.show();
        random_shot_pending = 1;
      }
      break;

    case 2: // インターバル設定：試合回数(SETTINGSのTRY)以内なら次タイマーセット→3、完了なら→4
      // tryCountは開始合図の1ヒット分を含むため+1(TRY=25なら26で打ち切り=計測25回)
      if (tryCount < getSpeedKingTrials() + 1) {
        speedTimer = random(50, 350);
        Serial.println("timer: ");
        Serial.println(speedTimer);
        setHitScanEnable(false);
        speedTimerFlag = 1;
        random_shot_pending = 3;
      } else {
        random_shot_pending = 4;
        // 全試行完了してもスライダーは止めない(停止はリスタート時とセレクト復帰時のみ)
      }
      break;

    case 3: // ISRカウントダウン待機。speedTimer==0でターゲットを紫点灯 → 1
      if (speedTimer == 0) {
        target = random(0, 3);
        Serial.print("tgt:"); Serial.println(target);
        pixels.setPixelColor(target, pixels.Color(100, 20, 100));
        pixels.show();
        setHitScanEnable(true);
        speedTimerFlag = 2;
        random_shot_pending = 1;
      }
      break;

    default:
      break;
  }
}

// State machine for SPEED_KING_X3:
//  0        → init, LED red x3 → 10
//  10       → wait 100ms → enable scan → 1
//  1        → wait for hit
//               no trial active: start trial, LED cyan x3
//               trial active, not all hit: record target, LED color
//               trial active, all hit: capture timer → 11
//  11-12    → LED off sequence (100+100 ms), tryCount++ → 2
//  2        → set next timer → 3
//  3        → wait for speedTimer countdown → LED cyan x3 → 13
//  13       → wait 100ms → enable scan → 1
void speedKingX_func_idle() {
  static uint8_t target = 0;
  static uint8_t on_target[3] = {0};
  static uint8_t average_power = 0;
  static bool speedKingX_isTrialActive = false;
  static unsigned long timer = 0;

  switch (random_shot_pending) {
    case 0: // 初期化：全変数リセット、全LED赤点灯でスタート演出 → 10
      setHitScanEnable(false);
      speedKingX_isTrialActive = false;
      tryCount = 0;
      on_target[0] = on_target[1] = on_target[2] = false;
      average_power = 0;
      speedTimer = 0;
      speedTimerSum = 0;
      target = 9;

      pixels.setPixelColor(0, pixels.Color(100, 0, 0));
      pixels.setPixelColor(1, pixels.Color(100, 0, 0));
      pixels.setPixelColor(2, pixels.Color(100, 0, 0));
      pixels.show();
      timer = millis();
      random_shot_pending = 10;
      Serial.println("speedking mode:1");
      break;

    case 10: // スタート演出：100ms待機後にヒットスキャン有効化 → 1
      if (millis() - timer >= 100) {
        setHitScanEnable(true);
        random_shot_pending = 1;
      }
      break;

    case 1: // ヒット待機。未試行開始→シアン点灯、試行中→的ごとに色表示、3的完了→11
      if (isHitFlagSet()) {
        setHitFlag(false);
        if (!speedKingX_isTrialActive) {
          pixels.setPixelColor(0, pixels.Color(0, 15, 15));
          pixels.setPixelColor(1, pixels.Color(0, 15, 15));
          pixels.setPixelColor(2, pixels.Color(0, 15, 15));
          pixels.show();
          Serial.println("speedkingX start!");
          speedKingX_isTrialActive = true;
        } else if ((on_target[0] == 0) || (on_target[1] == 0) || (on_target[2] == 0)) {
          // 試行中：ヒットした的をポイント対応色で点灯
          target = getHitTarget();
          on_target[target] = true;
          calculatePoints(getSpeedKmh());
          average_power += getPt();
          switch (getPt()) {
            case 0: pixels.setPixelColor(target, pixels.Color(0, 15, 15));    break;
            case 1: pixels.setPixelColor(target, pixels.Color(0, 150, 0));    break;
            case 2: pixels.setPixelColor(target, pixels.Color(255, 100, 0));  break;
            case 3: pixels.setPixelColor(target, pixels.Color(255, 255, 255));break;
            case 4: pixels.setPixelColor(target, pixels.Color(255, 0, 0));    break;
            default: break;
          }
          pixels.show();
        } else {
          // 3的すべてヒット完了：タイマー確定
          speedTimerFlag = 0;
          speedTimerBuf = speedTimer;
          speedTimerSum += speedTimer;
          Serial.println("hit timer: ");
          Serial.println(speedTimerBuf);
          timer = millis();
          random_shot_pending = 11;
          Serial.println("speedking mode:2");
        }
      }
      break;

    case 11: // 試行完了①：100ms待機後に全LED消灯 → 12
      if (millis() - timer >= 100) {
        pixels.setPixelColor(0, LED_BLACK);
        pixels.setPixelColor(1, LED_BLACK);
        pixels.setPixelColor(2, LED_BLACK);
        pixels.show();
        timer = millis();
        random_shot_pending = 12;
      }
      break;

    case 12: // 試行完了②：100ms待機後にtryCountインクリメント・on_targetリセット → 2
      if (millis() - timer >= 100) {
        tryCount++;
        on_target[0] = on_target[1] = on_target[2] = false;
        speedKingX_isTrialActive = false;
        average_power = 0;
        Serial.println("tryCount: ");
        Serial.println(tryCount);
        requestDraw(TASK_SHOOTING);
        random_shot_pending = 2;
        Serial.println("speedking mode:2");
      }
      break;

    case 2: // インターバル設定：tryCount<21なら次タイマーセット→3、完了なら→4
      if (tryCount < 21) {
        speedTimer = random(50, 200);
        Serial.println("timer: ");
        Serial.println(speedTimer);
        setHitScanEnable(false);
        speedTimerFlag = 1;
        random_shot_pending = 3;
        Serial.println("speedking mode:3");
      } else {
        random_shot_pending = 4;
        // 全試行完了してもスライダーは止めない(停止はリスタート時とセレクト復帰時のみ)
        Serial.println("speedking mode:4");
      }
      break;

    case 3: // ISRカウントダウン待機。speedTimer==0で全LEDシアン点灯 → 13
      if (speedTimer == 0) {
        pixels.setPixelColor(0, pixels.Color(0, 15, 15));
        pixels.setPixelColor(1, pixels.Color(0, 15, 15));
        pixels.setPixelColor(2, pixels.Color(0, 15, 15));
        pixels.show();
        timer = millis();
        random_shot_pending = 13;
        Serial.println("speedking mode:13");
      }
      break;

    case 13: // 次試行準備：100ms待機後にヒットスキャン有効化・タイマーアップ開始 → 1
      if (millis() - timer >= 100) {
        setHitScanEnable(true);
        speedTimerFlag = 2;
        random_shot_pending = 1;
        Serial.println("speedking mode:1");
      }
      break;

    default:
      break;
  }
}
