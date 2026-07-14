# B-BATTLE STATION — ESP32S3_shooting

`ESP32_shooting_c`(ESP32 DOIT DevKit V1)を **ESP32-S3-DevKitC-1** に移植し、
TMC2209ステッピングモーター制御(NEMA11スライダー)とスイッチ付きロータリーエンコーダーを追加した版。

## ハードウェア構成

| コンポーネント | 詳細 |
|---|---|
| MCU | ESP32-S3-DevKitC-1 (N16R8) |
| ディスプレイ | HUB75 64×32 LEDマトリクス (FM6126A、S3ではLCD_CAM DMA駆動) |
| ターゲット | 3個、各ターゲットにフォトトランジスタ×2 + WS2812 RGB LED×1 |
| モーター | NEMA11 + TMC2209 (UART制御、StallGuardセンサーレスホーミング) |
| 操作 | モードスイッチ×1 (BOOT共有) + スイッチ付きロータリーエンコーダー |

## ピンアサイン (全29ピン)

| GPIO | 機能 | 信号 | 備考 |
|---|---|---|---|
| 0 | スイッチ | モードスイッチ (BUTTON_PIN) | BOOTボタン共有、INPUT_PULLUP |
| 1 | TMC2209 | DIR | |
| 2 | TMC2209 | STEP | |
| 3 | HUB75 | D | ストラップピン(パネル側はハイZで安全) |
| 4 | HUB75 | R1 | |
| 5 | HUB75 | G1 | |
| 6 | HUB75 | B1 | |
| 7 | HUB75 | R2 | |
| 8 | HUB75 | C | |
| 9 | HUB75 | OE | |
| 10 | HUB75 | CLK | |
| 11 | センサー | ターゲット2 S2 | |
| 12 | エンコーダー | A相 | INPUT_PULLUP |
| 13 | エンコーダー | B相 | INPUT_PULLUP |
| 14 | エンコーダー | プッシュSW | INPUT_PULLUP |
| 15 | HUB75 | G2 | |
| 16 | HUB75 | B2 | |
| 17 | HUB75 | A | |
| 18 | HUB75 | B | |
| 21 | センサー | ターゲット2 S1 | |
| 38 | センサー | ターゲット0 S2 | ※v1.1基板はオンボードRGB LED共有 |
| 39 | センサー | ターゲット0 S1 | |
| 40 | TMC2209 | UART_TX | → PDN_UART(1kΩ経由) |
| 41 | TMC2209 | UART_RX | ← PDN_UART(直結) |
| 42 | TMC2209 | EN | |
| 45 | NeoPixel | データ(3個直列) | ストラップピン(WS2812 DINはハイZで安全) |
| 46 | HUB75 | LAT | ストラップピン(パネル側はハイZで安全) |
| 47 | センサー | ターゲット1 S2 | |
| 48 | センサー | ターゲット1 S1 | ※v1.0基板はオンボードRGB LED共有 |

未使用: 19,20(USB-OTG用に解放) / 35,36,37(N16R8のオクタルPSRAM占有・使用禁止) / 43,44(UART0=書き込み・シリアルモニタ予約)

HUB75のE端子は32px高パネル(1/16スキャン)では不要のため未接続(-1)。
TMC2209のDIAGピンは未配線(ストール検知はUARTのSG_RESULT読みのみで完結)。

## 起動フロー

1. NeoPixel/タイマーISR/HUB75初期化
2. **"calibrating..."表示** → `stepper_setup()`(UART接続確認) → `stepper_homing()`(StallGuard両端検出→中央待機、ブロッキング)
3. 完了後モード選択画面へ遷移(タイトル枠を一周なぞる起動アニメーション付き)
4. UART接続失敗/ストール未検知タイムアウト時は画面にERROR表示して停止

## ソフトウェア構成

```
main.cpp            エントリポイント、100µsタイマーISR、メインループ
├── sensor.cpp      フォトトランジスタ速度検出 (GPIO割り込みベース)
├── switch_scan.cpp モードスイッチ デバウンス処理
├── encoder.cpp     ロータリーエンコーダー (回転=モード選択/押し=決定/長押し=セレクトへ戻る)
├── stepper.cpp     TMC2209初期化・ホーミング・移動モード (NEMA11プロジェクトから移植)
├── game_logic.cpp  ゲームモード別ステートマシン
├── display.cpp     HUB75描画 + NeoPixelフィードバック + calibrating/エラー表示
├── display_scheduler.cpp 描画タスクキュー
├── points.cpp      速度→ポイント変換、ゲームスコア管理
├── system_control.cpp グローバルフラグ管理
├── LED_idle.cpp    アイドル時のLEDアニメーション
└── config.h        全ピン定義・定数（ここを変更すれば閾値調整可）
```

## エンコーダー操作 (encoder.cpp)

- ISRから200µs毎にA/B相をサンプリングし状態遷移テーブルでデコード(1デテント=4カウント、EC11想定)
- 回転方向が逆に感じる場合は `config.h` の `ENC_A_PIN`/`ENC_B_PIN` を入れ替える
- セレクト画面: 回転=モード選択(双方向)、押し=ゲーム開始
- ゲーム中: 押し=同モード再スタート、長押し=セレクト画面へ戻る(本体スイッチと同じ)

## ステッピングモーター (stepper.cpp)

初期化・ホーミング・通常動作設定・移動モードのロジックは
`NEMA11_TMC2209_ESP32_homing-main/ESP32_NEMA11/src/main.cpp` からそのまま移植
(定数・実測コメント含む。ピンのみconfig.hへ変更)。

- ホーミング後はスライダーは中央で停止したまま
- `stepper_motion_start()` でランダム区画移動/正弦波往復を抽選して自動運転開始、
  `stepper_motion_stop()` で減速停止(**現状ゲームロジックからは未接続**。
  ゲーム中に動かす場合は `activateGame()` 等から呼ぶ)
- `stepper_idle()` はメインループから毎回呼ばれる(`stepper.run()` 実行)

## 元プロジェクトとの差分

- HUB75ライブラリ: v2.0.7はS3非対応のため **v3.0.12以降** を使用(platformio.ini)
- HUB75ピンは `HUB75_I2S_CFG::i2s_pins` で明示指定(旧ESP32はライブラリのデフォルトピンを使用していた)
- 旧 `LED_PIN`(GPIO2内蔵LED)は削除(GPIO2はTMC STEPに転用)
- `start_shooting_mode()`: SPEED_KING/X3だけスタート演出をスキップする旧経路を削除し、
  全モードで演出→`activateGame()`経由に統一(旧経路はactivateGame未呼び出しで
  スキャン無効のままゲーム開始も復帰も不能になるバグがあった)
- 上記以外のゲームロジック・センサー・スコアリングは`ESP32_shooting_c`から無変更

## 速度スコアリング

| 速度 | ポイント |
|---|---|
| 18 km/h 以上 | 3pt |
| 12 km/h 以上 | 2pt |
| 5 km/h 以上 | 1pt |
| 5 km/h 未満 | 0pt |

閾値は `config.h` の `SPEED_THR_PT*_KMPH` で変更可能。

## ゲームモード一覧

| モード | 内容 |
|---|---|
| B_SHOOTING (1) | 基本モード、3ターゲット自由射撃 |
| CLASSIC (2) | クラシックモード（フリーズ400ms） |
| FLASH_BAN (3) | ランダムターゲット点灯 |
| FLASH_BAN_EX (4) | 複数同時点灯 |
| FLASH_BAN_B (5) | 誤射ペナルティあり |
| FLASH_BAN_EX_B (6) | EX+誤射ペナルティ |
| SPEED_KING (7) | タイム計測、25回試行 |
| SPEED_KING_X3 (8) | 3ターゲット同時計測、20回試行 ※一旦廃止(セレクト対象外、ロジックは残置。config.hのNUM_SELECTABLE_MODESを8に戻せば復活) |
