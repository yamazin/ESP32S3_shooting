#pragma once
#include <Arduino.h>
#include "stepper.h"

// ゲーム全般設定(セレクト画面のSETTINGSエントリから開く設定画面)
// 設定値はNVS(Preferences)に永続化され、電源を切っても保持される。

// setup()で1回呼ぶ。NVSから復元(未保存・不正値ならconfig.hのデフォルト)
void settings_load();

// --- 設定値の参照 ---
StepperMotionMode getMotionSetting();  // ゲーム中のスライダー動作(SLIDE=往復/RANDOM=ランダム区画)
float getSpeedTh1();                   // ポイント閾値 [km/h] (TH1<TH2<TH3を保証)
float getSpeedTh2();
float getSpeedTh3();
int   getSpeedKingTrials();            // SPEED_KINGの試合回数(10〜30)

// --- SETTINGS画面の操作 ---
// 状態はモジュール内で管理(cursor=項目0〜3, editing=編集中か)。
// 呼び出し側(encoder/switch_scan)はイベントを渡すだけでよい。
void settings_open();         // 設定画面を開く(settingsViewActive=true+描画)
void settings_rotate(int d);  // 回転: 項目選択(非編集時) / 値変更(編集時)
void settings_push();         // 押し: 編集開始 / 編集確定+セーブ
void settings_close();        // 長押し: 編集中なら確定+セーブし、設定画面を抜ける
