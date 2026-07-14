#ifndef ENCODER_H
#define ENCODER_H

#include <Arduino.h>

// スイッチ付きロータリーエンコーダー(EC11想定)
//   回転      : セレクト画面でモード選択(CW=次、CCW=前)
//   押し(短)  : セレクト画面=ゲーム開始 / ゲーム中=同モード再スタート
//   押し(長)  : ゲーム中=セレクト画面へ戻る(本体スイッチ長押しと同じ)

// ピン初期化。setup()で1回呼ぶ。
void encoder_setup();

// タイマーISRから200µs毎に呼ぶ(クアドラチャデコード + SWデバウンス)。
void IRAM_ATTR encoder_scan_int();

// メインループから毎回呼ぶ(蓄積された回転・押下イベントの処理)。
void encoder_idle();

#endif // ENCODER_H
