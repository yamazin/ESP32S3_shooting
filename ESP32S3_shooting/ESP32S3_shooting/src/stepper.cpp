// TMC2209 + NEMA11 スライダー制御
// NEMA11_TMC2209_ESP32_homing-main/ESP32_NEMA11/src/main.cpp からの移植。
// 初期化・ホーミング・通常動作設定・移動モード(ランダム区画/正弦波)のロジックは
// オリジナルのまま。ピンをESP32-S3版ピンマップ(config.h)に変更し、
// エラー時にHUB75へ表示する処理を追加した。
// ※DIAGピンは新ピンマップでは未配線(ストール検知はUARTのSG_RESULT読みのみで完結)。

#include <AccelStepper.h>
#include <TMCStepper.h>
#include "config.h"
#include "display.h"
#include "stepper.h"

// =============================================
// TMC2209 設定
// =============================================
#define DRIVER_ADDRESS  0b00    // MS1=LOW, MS2=LOW → アドレス0
#define R_SENSE         0.11f   // センス抵抗値 [Ω]（モジュールにより異なる）
#define RMS_CURRENT     900     // モーター電流 [mA]
#define MICROSTEPS      2       // ホーミング時マイクロステッピング

// =============================================
// モーション設定
// =============================================
#define HOMING_SPEED    750     // ホーミング速度 [steps/sec]
// 起動時に既に壁際にいる場合、加速中の「SG_RESULT監視前」の区間で壁に押し込まれ続けデシンクする問題がある
// (この対策としてSG未回復タイムアウト時の引き離しリトライをmoveUntilStallに実装済み)。
// 速度750は監視開始(95%到達)までの走行距離を約340stepsに抑えるためにも都合が良い
// (1000だと約600steps必要で、壁際リトライの引き離し量が可動域に対して大きくなりすぎる)。
#define HOMING_ACCEL    750     // ホーミング加速度 [steps/sec²]
// watchdog開始位置が比率通りに移動したことから、watchdog切替直後のログ連続出力によるブロッキングが
// 原因と判明・修正済み(lastDebugTimeをここでも更新)。巡航速度付近の95%に戻す。
#define HOMING_WATCHDOG_SPEED_RATIO 0.95f
#define HOMING_STALL_TIMEOUT_MS 2000       // 監視開始後この時間内にストール確定しなければ異常停止
// SG回復待ち(未armed)専用の短縮タイムアウト。センター付近スタートだと壁までの助走が足りず
// ゲート未通過のまま壁に到達するのが常態のため、早めに見切って引き離しリトライへ移行する。
// 実測では正常ケースのarm完了は監視開始から100〜150ms(回復ゲート100ms+α)。マージン2倍で300ms。
#define HOMING_RECOVERY_TIMEOUT_MS 300
#define HOMING_BACKOFF  10      // ストール後に引き戻すステップ数
#define MARGIN_STEPS    50      // 端からの安全マージン [steps]
#define PERIOD_MS       4000    // 往復周期 [ms]（片道2秒）※速度計算用に残す
#define NUM_SECTIONS    6       // 動作範囲の区画数
#define MOVE_INTERVAL   1000    // ランダム移動間隔 [ms]
#define SINE_PERIOD_MS  4500    // 正弦波往復モードの周期 [ms]（円運動の投影）

// StallGuard感度 (0–255): 値が大きいほど敏感
// フリー走行時SG>100、壁ストール時SG<100 となる値
#define STALL_THRESHOLD 50

// =============================================
// インスタンス
// =============================================
static HardwareSerial TMCSerial(2);
static TMC2209Stepper driver(&TMCSerial, R_SENSE, DRIVER_ADDRESS);
static AccelStepper stepper(AccelStepper::DRIVER, TMC_STEP_PIN, TMC_DIR_PIN);

// =============================================
// グローバル変数
// =============================================
static long rightEnd = 0;              // 右端ステップ位置（ホーミングで決定）
static bool homingDone = false;

bool isHomingDone() { return homingDone; }

// =============================================
// ユーティリティ
// =============================================
// 通信/ストール検知の異常時にモーターを止めて停止する
static void haltOnError(const char* msg, const char* dispMsg) {
    digitalWrite(TMC_EN_PIN, HIGH);
    Serial.println(msg);
    display_fatal_error(dispMsg);
    while (true) { delay(1000); }
}

// --- ストール判定の有効化(アーミング)ゲート ---
// 2026-07-16 TMC2209モジュール交換後、巡航SG_RESULTが約126〜128に低下(旧個体は170〜230)し、
// 95%速度到達直後に残っているマイクロステップリップル(homing_notes.pdf §2.2)が閾値100を割って
// 誤ストール確定する問題が発生(左右対称にpos=±344で「壁」を検知していた)。
// 対策: watchdog開始後、SGが健全値(SG_RECOVERY_SG)をSG_RECOVERY_COUNT回連続で示して
// 「リップルが収まり自由走行している」ことを確認してから初めてストール判定を有効化する。
static const uint16_t SG_RECOVERY_SG    = 110;  // 巡航SGより低く、リップル/低速帯より高い値
static const int      SG_RECOVERY_COUNT = 20;   // ×5ms = 100ms連続で健全なら自由走行と判断
                                                // (加速リップルの瞬間スパイクで早まってarmしないよう時間窓を維持)

// 壁際スタート対策: 壁に押し付いた状態で始まるとSGが一度も回復せずタイムアウトする。
// その場合は壁から引き離して再試行する。引き離し量は監視開始までの走行距離(約340steps)より大きく取る。
// 2026-07-16 実機観察により、壁から遠いほうが成功しやすいため400→600に拡大(可動域は実測822steps)。
#define WALL_START_RETRY_BACKOFF 600

// 可動域の妥当性チェック(1/2マイクロステップ基準)。実測: 即時確定時822前後、研削オーバーシュート込みで
// 最大965。これを外れる値は途中の脱調(ステップロス→過大測定)や誤検知(→過小測定)なので測り直す。
// レールやベルトなど機構を変更した場合はここを見直すこと。
#define HOMING_RANGE_MIN 700
#define HOMING_RANGE_MAX 1050
#define HOMING_MAX_ATTEMPTS      2

// =============================================
// 非同期SG_RESULT読み取り
// TMCStepperのread()は送信前後に計4msの固定delay()(replyDelay=2, constexprで変更不可)を含み、
// 5ms間隔ポーリングではstepper.run()を飢えさせ実速度を崩壊させる。
// そのためホーミング監視ループでは、リクエスト送信→run()を回しながら受信待ち→揃ったらパース、
// というノンブロッキング読み取りで代替する(設定系は従来どおりTMCStepperを使用)。
// =============================================
static uint8_t tmcCRC(const uint8_t* d, uint8_t n) {
    uint8_t crc = 0;
    for (uint8_t i = 0; i < n; i++) {
        uint8_t b = d[i];
        for (uint8_t j = 0; j < 8; j++) {
            if ((crc >> 7) ^ (b & 1)) crc = (crc << 1) ^ 0x07;
            else                      crc <<= 1;
            b >>= 1;
        }
    }
    return crc;
}

// SG_RESULT(reg 0x41)の読み取りリクエストを送信(ノンブロッキング、TXはHWバッファ任せ)
static void sgRequestSend() {
    while (TMCSerial.available()) TMCSerial.read();   // 前回の残骸をフラッシュ
    uint8_t dg[4] = {0x05, 0x00, 0x41, 0};
    dg[3] = tmcCRC(dg, 3);
    TMCSerial.write(dg, 4);
}

// 返信を確認する。単線UARTのため自分のエコー4バイト+応答8バイト=12バイトが揃ってからパース。
// 戻り値: 0以上=SG_RESULT値 / -1=未着またはCRC不一致(読み捨て)
static int sgRequestPoll() {
    if (TMCSerial.available() < 12) return -1;
    uint8_t buf[12];
    TMCSerial.readBytes(buf, 12);
    const uint8_t* r = buf + 4;                       // 応答部: sync, 0xFF, reg, data[4], crc
    if ((r[0] & 0x0F) != 0x05 || r[1] != 0xFF) return -1;
    if (tmcCRC(r, 7) != r[7]) return -1;
    uint32_t data = (uint32_t)r[3] << 24 | (uint32_t)r[4] << 16 | (uint32_t)r[5] << 8 | r[6];
    return (int)(data & 0x3FF);                       // SG_RESULTは10bit
}

enum StallResult { STALL_FOUND, SG_NEVER_RECOVERED };

// 1回分の探索。ストール確定でSTALL_FOUND、SG未回復のままタイムアウトならSG_NEVER_RECOVERED を返す。
// (SG回復後にタイムアウトした場合は従来どおり異常停止)
static StallResult tryMoveUntilStall(int direction) {
    stepper.moveTo(stepper.currentPosition() + direction * 1000000L);

    unsigned long lastDebugTime = 0;
    unsigned long lastStallCheck = 0;
    unsigned long watchdogStartTime = 0;
    unsigned long sgRequestTime = 0;
    bool watchdog = false;
    bool armed = false;         // SG回復を確認しストール判定が有効になったか
    bool sgPending = false;     // 非同期SG読み取りの返信待ち中か
    int recoveryCount = 0;
    int stallCount = 0;
    uint16_t lastSG = 0;    // 表示用。SG_RESULTのUART読み取りをストール判定側と共有し、二重読み取りを避ける
    const int STALL_COUNT_THRESHOLD = 3;   // 連続N回で確定。ノイズ余裕のため2→3に
    // 2026-07-16 115200bps時代は5ms間隔だとSG_RESULTのUART読み(1回2〜数msブロッキング)がstepper.run()を
    // 飢えさせ実速度が計画713→約220steps/sに崩壊していた(→速度比例のSGも30〜50に低下し誤ストール)。
    // UARTを460800bpsに引き上げてブロッキングを約1/4に短縮したため5msに復帰
    // (確定15ms≒11steps。20msポーリングでは壁で約50stepsオーバーランしていた)。
    const unsigned long STALL_CHECK_MS  = 5;
    // 実測では本物の壁接触はSG_RESULTが0〜10程度まで落ちる(ノイズ由来の誤検知は70〜96程度)。
    // 3回連続確認(15ms)を待つ間に脱調が進み信号が回復し確定できないことがあったため、
    // 極端に低い値は1発で即確定する高速パスを設ける。
    const uint16_t STALL_IMMEDIATE_SG = 20;

    while (true) {
        stepper.run();

        unsigned long now = millis();

        if (!watchdog && abs(stepper.speed()) >= HOMING_SPEED * HOMING_WATCHDOG_SPEED_RATIO) {
            watchdog = true;
            watchdogStartTime = now;
            lastStallCheck = now;   // watchdog開始直後の1発ノイズで即確定しないよう、ここから5ms計測を始める
            // この直後に旧lastDebugTimeのままデバッグ表示printも即座に発生すると、
            // println連続でシリアル送信がブロックしstepper.run()が滞り、実際に一瞬脱調する。
            // そのためここでlastDebugTimeも更新し、次の表示は通常間隔まで待たせる。
            lastDebugTime = now;
            Serial.println(">> ストール監視 開始 (SG回復待ち)");
        }

        unsigned long timeoutMs = armed ? HOMING_STALL_TIMEOUT_MS : HOMING_RECOVERY_TIMEOUT_MS;
        if (watchdog && now - watchdogStartTime >= timeoutMs) {
            if (!armed) {
                // SGが一度も健全値に戻らなかった = 最初から壁に押し付いていた可能性が高い
                stepper.setCurrentPosition(stepper.currentPosition());  // 目標を破棄し停止
                Serial.println(">> SG未回復のままタイムアウト → 壁際スタートの疑い");
                return SG_NEVER_RECOVERED;
            }
            haltOnError(">>> エラー: 監視開始からタイムアウトしてもストールを検知できませんでした。異常停止します。",
                        "CAL TIMEOUT");
        }

        // 非同期SG読み取り: 5ms周期でリクエスト送信し、返信はrun()を回しながら待つ
        if (watchdog && !sgPending && now - lastStallCheck >= STALL_CHECK_MS) {
            lastStallCheck = now;
            sgRequestSend();
            sgPending = true;
            sgRequestTime = now;
        }

        int sgValue = -1;
        if (sgPending) {
            sgValue = sgRequestPoll();
            if (sgValue >= 0) {
                sgPending = false;
            } else if (now - sgRequestTime > 4) {
                sgPending = false;   // 応答なし/CRC不一致 → 読み捨てて次周期で再送
            }
        }

        if (sgValue >= 0) {
            lastSG = (uint16_t)sgValue;

            if (!armed) {
                // リップル収束待ち: 健全値を連続で確認できるまでストール判定はしない
                if (lastSG >= SG_RECOVERY_SG) {
                    if (++recoveryCount >= SG_RECOVERY_COUNT) {
                        armed = true;
                        lastDebugTime = now;    // 直後のログ連続出力によるブロッキング防止(watchdog開始時と同じ理由)
                        Serial.println(">> SG回復確認 → ストール判定 有効化");
                    }
                } else {
                    recoveryCount = 0;
                }
            } else if (lastSG < STALL_IMMEDIATE_SG) {
                stepper.setCurrentPosition(stepper.currentPosition());
                Serial.printf(">> ストール確定! (即時, SG=%u)\n", lastSG);
                return STALL_FOUND;
            } else if (lastSG < STALL_THRESHOLD * 2) {
                stallCount++;
                if (stallCount >= STALL_COUNT_THRESHOLD) {
                    stepper.setCurrentPosition(stepper.currentPosition());
                    Serial.printf(">> ストール確定! (連続%d回 × %dms)\n",
                                  stallCount, (int)STALL_CHECK_MS);
                    return STALL_FOUND;
                }
            } else {
                stallCount = 0;
            }
        }

        // 監視中もデバッグ出力は100ms間隔のまま(20msにするとprintfのTXブロッキングがrun()を妨げる)
        unsigned long debugInterval = 100;
        if (now - lastDebugTime >= debugInterval) {
            lastDebugTime = now;
            if (!watchdog) lastSG = driver.SG_RESULT();   // watchdog前はここでのみ読み取る
            bool stall = (lastSG < STALL_THRESHOLD * 2);
            Serial.printf("[SG_RESULT: %3u | STALL: %d | count: %d | pos: %ld | watchdog: %d | armed: %d]\n",
                          lastSG, stall, stallCount, stepper.currentPosition(), watchdog, armed);
        }
    }
}

// モーターを指定方向に動かし、ストールを検出したら止める
// direction: +1=右, -1=左
// 壁際スタートでSGが回復しない場合は、逆方向に引き離してから1回だけ再試行する。
static void moveUntilStall(int direction) {
    for (int attempt = 1; attempt <= HOMING_MAX_ATTEMPTS; attempt++) {
        if (tryMoveUntilStall(direction) == STALL_FOUND) return;

        if (attempt >= HOMING_MAX_ATTEMPTS) {
            haltOnError(">>> エラー: 引き離し再試行後もSGが回復しませんでした。異常停止します。",
                        "CAL SG FAIL");
        }

        Serial.printf(">> 壁から%dステップ引き離して再試行します\n", WALL_START_RETRY_BACKOFF);
        stepper.move(-direction * WALL_START_RETRY_BACKOFF);
        while (stepper.distanceToGo() != 0) {
            stepper.run();
        }
        delay(200);
    }
}

// 指定ステップだけ引き戻す（ブロックから離脱）
static void backOff(int steps) {
    stepper.move(steps);
    while (stepper.distanceToGo() != 0) {
        stepper.run();
    }
    delay(100);
}

// =============================================
// 初期化 (ドライバ設定 + UART接続確認)
// =============================================
void stepper_setup() {
    pinMode(TMC_EN_PIN, OUTPUT);
    digitalWrite(TMC_EN_PIN, HIGH);

    // 2026-07-16 460800bpsに引き上げ(TMC2209はデータグラム毎に自動ボー検出、〜500kbps対応)。
    // SG_RESULT読みのブロッキングが約1/4になり、ホーミング中の5msポーリングでも
    // stepper.run()が飢えなくなる(=ストール確定が速くなり壁でのオーバーラン減)。
    TMCSerial.begin(460800, SERIAL_8N1, TMC_UART_RX, TMC_UART_TX);
    driver.begin();
    driver.toff(4);
    driver.rms_current(RMS_CURRENT);
    // 2026-07-16 TMC2209モジュール交換でホーミング不安定化。原因はI_scale_analog=1(デフォルト)だと
    // モジュール上の半固定抵抗(Vref)がRMS_CURRENTに掛け算で効き、個体交換で実電流が変わるため。
    // 内部基準に切り替えて電流をレジスタ値で確定させる(半固定抵抗の位置は以後無関係)。
    driver.I_scale_analog(false);
    driver.microsteps(MICROSTEPS);
    driver.en_spreadCycle(false);
    driver.pwm_autoscale(true);
    driver.pwm_autograd(true);
    driver.TPWMTHRS(0);

    digitalWrite(TMC_EN_PIN, LOW);
    delay(200);

    uint8_t conn = driver.test_connection();
    Serial.printf("UART接続テスト : %s (code=%d)\n", conn == 0 ? "OK" : "NG", conn);
    Serial.printf("ドライババージョン: 0x%02X (期待値: 0x21)\n", driver.version());

    if (conn != 0) {
        haltOnError("!!! UART通信エラー。ホーミングは実行しません !!!", "TMC UART NG");
    }
}

// =============================================
// ホーミング
// =============================================
void stepper_homing() {
    Serial.println("--- ホーミング開始 ---");

    // StealthChop2のまま維持（StallGuard4に必須）
    driver.en_spreadCycle(false);
    driver.SGTHRS(STALL_THRESHOLD);
    delay(200);

    Serial.printf("[homing] en_spreadCycle : %d (期待値: 0=StealthChop)\n", driver.en_spreadCycle());
    Serial.printf("[homing] TPWMTHRS       : 0x%08X (期待値: 0)\n", driver.TPWMTHRS());
    Serial.printf("[homing] SGTHRS         : %d\n", STALL_THRESHOLD);
    Serial.printf("[homing] I_scale_analog : %d (期待値: 0=内部基準)\n", driver.I_scale_analog());
    Serial.printf("[homing] rms_current    : %d mA (期待値: %d)\n", driver.rms_current(), RMS_CURRENT);
    Serial.printf("[homing] irun/ihold     : %d/%d, vsense=%d\n", driver.irun(), driver.ihold(), driver.vsense());

    stepper.setMaxSpeed(HOMING_SPEED);
    stepper.setAcceleration(HOMING_ACCEL);

    // === Step1+2: 左端→右端 (可動域が妥当な値になるまで最大2回) ===
    for (int attempt = 1; ; attempt++) {
        // === Step1: 左端へ ===
        // 表示は観客視点の移動方向(キャリッジ座標系と左右が逆)
        display_calibrating("right...");
        Serial.println("左端を探索中...");
        moveUntilStall(-1);
        backOff(HOMING_BACKOFF);
        stepper.setCurrentPosition(0);
        Serial.println("左端検知 → 原点設定");
        delay(300);

        // === Step2: 右端へ ===
        display_calibrating("left...");
        Serial.println("右端を探索中...");
        moveUntilStall(+1);
        backOff(-HOMING_BACKOFF);
        rightEnd = stepper.currentPosition();
        Serial.printf("右端検知: %ld steps (可動域)\n", rightEnd);
        delay(300);

        if (rightEnd >= HOMING_RANGE_MIN && rightEnd <= HOMING_RANGE_MAX) break;

        if (attempt >= 2) {
            haltOnError(">>> エラー: ホーミングやり直し後も可動域が想定範囲外です。異常停止します。",
                        "CAL RANGE NG");
        }
        Serial.printf(">> 可動域%ldが想定範囲(%d〜%d)外 → 途中で脱調した疑い。ホーミングをやり直します\n",
                      rightEnd, HOMING_RANGE_MIN, HOMING_RANGE_MAX);
    }

    // === Step3: 中央へ移動 ===
    display_calibrating("complete!");
    long center = rightEnd / 2;
    stepper.setMaxSpeed(rightEnd / 2.0f);
    stepper.setAcceleration(rightEnd / 2.0f);
    stepper.moveTo(center);
    while (stepper.distanceToGo() != 0) {
        stepper.run();
    }
    Serial.println("中央へ移動完了");
    delay(500);

    // =============================================
    // 通常動作設定（ホーミング完了後に適用）
    // =============================================
    // 高速往復はSpreadCycleの方がトルクが安定する（StealthChopは低速・静音向け）
    driver.en_spreadCycle(true);
    driver.TPWMTHRS(0);        // SpreadCycle固定（自動切り替えなし）
    driver.pwm_autoscale(true);
    driver.pwm_autograd(true);
    const int RUN_MICROSTEPS = 16;
    driver.microsteps(RUN_MICROSTEPS);
    long scaleFactor = RUN_MICROSTEPS / MICROSTEPS;  // 8
    stepper.setCurrentPosition(stepper.currentPosition() * scaleFactor);
    rightEnd = rightEnd * scaleFactor;
    long travelSteps = rightEnd - 2 * MARGIN_STEPS;
    // 速度は片道をPERIOD_MS/2で走り切る程度に設定
    float runSpeed = travelSteps / (PERIOD_MS / 2000.0f) * 3.6f;  // 1.2f × 3倍
    // 加速度を速度の3倍に設定してキビキビした動きに（脱調する場合は倍率を下げる）
    float runAccel = runSpeed * 3.0f;
    stepper.setMaxSpeed(runSpeed);
    stepper.setAcceleration(runAccel);
    Serial.printf("通常動作設定: 1/%d マイクロステップ / 可動域: 0〜%ld steps / 速度: %.0f steps/sec / 加速度: %.0f steps/sec²\n",
                  RUN_MICROSTEPS, rightEnd, runSpeed, runAccel);

    homingDone = true;
}

// =============================================
// 動作モード（motion_startのたびに抽選する）
// =============================================
enum MotionMode { MODE_RANDOM, MODE_SINE };
static MotionMode motionMode = MODE_RANDOM;
static bool motionActive = false;

static float sineCenter = 0;
static float sineAmplitude = 0;
static unsigned long sineStartTime = 0;

static long sectionPositions[NUM_SECTIONS];
static int currentSection = -1;
static unsigned long lastMoveTime = 0;

// 正弦波往復（円運動の投影）の初期化。速度・加速度上限は正弦波の理論最大値に余裕を持たせて設定する
static void startSineMotion() {
    long travelSteps = rightEnd - 2 * MARGIN_STEPS;
    sineAmplitude = travelSteps / 2.0f;
    sineCenter = MARGIN_STEPS + sineAmplitude;
    sineStartTime = millis();

    float omega = 2.0f * PI / (SINE_PERIOD_MS / 1000.0f);
    float sineMaxSpeed = sineAmplitude * omega * 1.3f;         // 理論最大速度に30%余裕
    float sineMaxAccel = sineAmplitude * omega * omega * 1.3f; // 理論最大加速度に30%余裕
    stepper.setMaxSpeed(sineMaxSpeed);
    stepper.setAcceleration(sineMaxAccel);

    Serial.printf("動作モード: 正弦波往復 / 周期%dms / 中心%.0f / 振幅%.0f / 速度上限%.0f / 加速度上限%.0f\n",
                  SINE_PERIOD_MS, sineCenter, sineAmplitude, sineMaxSpeed, sineMaxAccel);
}

// 毎ループ呼び出し、現在時刻に応じた正弦波上の目標位置を追従させる
static void sineMotionUpdate() {
    float t = (millis() - sineStartTime) / 1000.0f;
    float omega = 2.0f * PI / (SINE_PERIOD_MS / 1000.0f);
    long target = sineCenter + (long)(sineAmplitude * sinf(omega * t));
    stepper.moveTo(target);
}

static void initSections() {
    long travelSteps = rightEnd - 2 * MARGIN_STEPS;
    for (int i = 0; i < NUM_SECTIONS; i++) {
        // 各区画の中心座標
        sectionPositions[i] = MARGIN_STEPS + (long)(travelSteps * (2 * i + 1) / (2.0f * NUM_SECTIONS));
    }
    Serial.println("区画座標:");
    for (int i = 0; i < NUM_SECTIONS; i++) {
        Serial.printf("  区画%d: %ld steps\n", i, sectionPositions[i]);
    }
}

// 通常動作の速度・加速度に戻す(正弦波モードが上限値を書き換えるため)
static void restoreRunSpeed() {
    long travelSteps = rightEnd - 2 * MARGIN_STEPS;
    float runSpeed = travelSteps / (PERIOD_MS / 2000.0f) * 3.6f;
    float runAccel = runSpeed * 3.0f;
    stepper.setMaxSpeed(runSpeed);
    stepper.setAcceleration(runAccel);
}

void stepper_motion_start(StepperMotionMode mode) {
    if (!homingDone) return;
    motionMode = (mode == STEPPER_MOTION_RANDOM) ? MODE_RANDOM : MODE_SINE;
    if (motionMode == MODE_SINE) {
        startSineMotion();
    } else {
        Serial.println("動作モード: ランダム区画移動");
        restoreRunSpeed();
        initSections();
        currentSection = -1;
        lastMoveTime = 0;
    }
    motionActive = true;
}

void stepper_motion_stop() {
    if (!motionActive) return;
    motionActive = false;
    restoreRunSpeed();
    stepper.stop();  // 現在の速度から減速停止
    Serial.println("動作モード: 停止");
}

void stepper_idle() {
    if (!homingDone) return;

    stepper.run();

    if (!motionActive) return;

    if (motionMode == MODE_SINE) {
        sineMotionUpdate();
        return;
    }

    unsigned long now = millis();
    if (now - lastMoveTime >= MOVE_INTERVAL) {
        lastMoveTime = now;

        // 現在と異なる区画をランダムに選択
        int nextSection;
        do {
            nextSection = random(NUM_SECTIONS);
        } while (nextSection == currentSection);

        currentSection = nextSection;
        stepper.moveTo(sectionPositions[nextSection]);
        Serial.printf("→ 区画%d (%ld steps)\n", nextSection, sectionPositions[nextSection]);
    }
}
