#include <Arduino.h>

// ===== ESP32-S3-DevKitC-1 版 =====
// ESP32 HUB75 LED MATRIX library: v2.0.7 (ESP32-S3はLCD_CAM DMAで駆動)
#include <Adafruit_NeoPixel.h>
#include <Adafruit_GFX.h>
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>

// ---------------- ピンマップ (ESP32-S3-DevKitC-1 修正版) ----------------

// スイッチ / NeoPixel
#define BUTTON_PIN     0    // モードスイッチ (BOOTボタン共有、INPUT_PULLUP)
#define LED_NEOPIXEL  45    // NeoPixelデータ (3個直列) ※ストラップピン(WS2812 DINはハイZで安全)
#define NUMPIXELS      3

// ロータリーエンコーダー (スイッチ付き、すべてINPUT_PULLUP)
// 2026-07-16 実機確認の結果、元の割り当て(A=12/B=13)が希望の回転方向と確定
#define ENC_A_PIN     12    // A相
#define ENC_B_PIN     13    // B相
#define ENC_SW_PIN    14    // プッシュスイッチ

// フォトトランジスタ: S1=手前(先に通過), S2=奥(後に通過)、センサー間距離30mm
#define PIN_S1_0      39    // ターゲット0 S1
#define PIN_S2_0      38    // ターゲット0 S2 ※v1.1基板はオンボードRGB LED共有
#define PIN_S1_1      48    // ターゲット1 S1 ※v1.0基板はオンボードRGB LED共有
#define PIN_S2_1      47    // ターゲット1 S2
#define PIN_S1_2      21    // ターゲット2 S1
#define PIN_S2_2      11    // ターゲット2 S2

// TMC2209 ステッピングモータードライバ
#define TMC_DIR_PIN    1    // DIR
#define TMC_STEP_PIN   2    // STEP
#define TMC_UART_TX   40    // → PDN_UART (1kΩ経由)
#define TMC_UART_RX   41    // ← PDN_UART (直結)
#define TMC_EN_PIN    42    // EN

// HUB75ディスプレイ (E端子は32px高/1/16スキャンパネルでは不要のため-1)
// 【重要】基板v1.xのHUB75コネクタは変種ピン配列(DIP式番号振り)を参照して設計されており、
// 実パネルに対して G↔B が入れ替わり、制御3信号は CLK→OE / LAT→CLK / OE→LAT と回転して
// 配線されている。ここのGPIO割り当てで全て補正済み。
// (2026-07 HUB75_benchプロジェクトでの切り分け+テスター導通確認により確定)
#define HUB75_R1_PIN   4
#define HUB75_G1_PIN   6    // 基板ネット名"B1" (G1↔B1入れ替わり補正)
#define HUB75_B1_PIN   5    // 基板ネット名"G1"
#define HUB75_R2_PIN   7
#define HUB75_G2_PIN  16    // 基板ネット名"B2" (G2↔B2入れ替わり補正)
#define HUB75_B2_PIN  15    // 基板ネット名"G2"
#define HUB75_A_PIN   17
#define HUB75_B_PIN   18
#define HUB75_C_PIN    8
#define HUB75_D_PIN    3    // ストラップピン(パネル側はハイZで安全)
#define HUB75_E_PIN   -1
#define HUB75_LAT_PIN  9    // 基板ネット名"OE"  (制御3信号はCLK/LAT/OEが回転して配線されている)
#define HUB75_OE_PIN  10    // 基板ネット名"CLK" (→パネルOE。ここが効かないと輝度制御不能+ゴースト発生)
#define HUB75_CLK_PIN 19    // 基板ネット名"LAT"。元GPIO46(入力専用で使用不可)からジャンパー線でGPIO19に移設済み

// 未使用: 20(USB-OTG用に解放) / 35,36,37(N16R8のオクタルPSRAM占有) / 43,44(UART0予約)
// GPIO46: 入力専用ピンのため出力用途では使用不可(ジャンパーでGPIO19に移設。ネットは実はパネルCLK)

// ---------------- 速度検出定数 ----------------
#define SENSOR_DIST_M        0.030f    // Distance between S1 and S2 [m]
// ポイント閾値のデフォルト値。実際の判定はSETTINGS画面で変更できる値(NVS保存)を使う
#define SPEED_THR_PT1_KMPH   5.0f     // Threshold for 1 pt [km/h]
#define SPEED_THR_PT2_KMPH  12.0f     // Threshold for 2 pt [km/h]
#define SPEED_THR_PT3_KMPH  18.0f     // Threshold for 3 pt [km/h]
#define DT_MIN_US            2000LL   // Min valid travel time [µs] (~40 km/h at 30mm)
#define DT_MAX_US         1000000LL   // Max valid travel time [µs] (timeout ~0.1 km/h)
#define S1_DEBOUNCE_US        500LL   // S1 electrical debounce [µs]
#define LOCKOUT_US          10000LL   // Post-detection lockout per target [µs]

#define DEBOUNCE_TIME 50 // the debounce time in millisecond, increase this time if it still chatters
#define HOLD_TIME   800 //switch hold time

#define GAME_DURATION_SEC 60 // ゲーム時間（SPEED_KING/SPEED_KING_X3以外）[秒]

// セレクト画面で選択できるモード数(GameMode 1〜N)。8番はSETTINGS(設定画面)。
// SPEED_KING_X3(9)は一旦廃止のためセレクト対象外(ロジック自体は残置)。
#define NUM_SELECTABLE_MODES 8

#define FLASHBAN_EX_ACTIVE_MIN_MS 1000  // FLASH_BAN_EX/EX_Bでターゲットが点灯し続ける時間の最小値[ms]
#define FLASHBAN_EX_ACTIVE_MAX_MS 2500  // FLASH_BAN_EX/EX_Bでターゲットが点灯し続ける時間の最大値[ms]
#define FLASHBAN_EX_SPAWN_MIN_MS  1000  // FLASH_BAN_EX/EX_Bでターゲットが新規出現する間隔の最小値[ms]
#define FLASHBAN_EX_SPAWN_MAX_MS  2000  // FLASH_BAN_EX/EX_Bでターゲットが新規出現する間隔の最大値[ms]

#define PANEL_RES_X 64      // Number of pixels wide of each INDIVIDUAL panel module.
#define PANEL_RES_Y 32     // Number of pixels tall of each INDIVIDUAL panel module.
#define PANEL_CHAIN 1      // Total number of panels chained one to another

// パネル輝度 0-255 (OEデューティ比)。白表示時の消費電流はほぼ輝度に比例する
#define PANEL_BRIGHTNESS 128
