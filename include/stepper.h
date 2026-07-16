#pragma once

// TMC2209 + NEMA11 スライダー制御
// (NEMA11_TMC2209_ESP32_homing プロジェクトから移植)

// ドライバ初期化 + UART接続確認。失敗時はエラー表示して停止する。setup()で1回呼ぶ。
void stepper_setup();

// StallGuardによる両端検出ホーミング(ブロッキング)。完了後は中央で待機し、
// 通常動作設定(SpreadCycle/1‑16マイクロステップ/速度)へ切り替える。
void stepper_homing();

// ホーミング完了済みか
bool isHomingDone();

// 自動運転の動き方(NEMA11プロジェクト由来の2種類)
enum StepperMotionMode {
    STEPPER_MOTION_SWEEP,   // 左右の往復(正弦波、円運動の投影)
    STEPPER_MOTION_RANDOM,  // ランダム区画移動
};

// 指定した動き方で自動運転を開始する(ホーミング未完了時は何もしない)
void stepper_motion_start(StepperMotionMode mode);

// 自動運転を止め、減速停止する
void stepper_motion_stop();

// 毎ループ呼ぶこと。stepper.run() と自動運転時の目標位置更新を行う。
void stepper_idle();
