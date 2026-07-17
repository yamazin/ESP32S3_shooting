#include "system_control.h"
#include "config.h"

static volatile bool _hit_scan_enable = false;
static volatile bool _sw_scan_enable = false;
static volatile bool _stopwatch_enable = false;

bool isHitScanEnabled() {
    return _hit_scan_enable;
}

void setHitScanEnable(bool enable) {
    _hit_scan_enable = enable;
}

bool isSwScanEnabled() {
    return _sw_scan_enable;
}

void setSwScanEnable(bool enable) {
    _sw_scan_enable = enable;
}

bool isStopwatchEnabled() {
    return _stopwatch_enable;
}

void setStopwatchEnable(bool enable) {
    _stopwatch_enable = enable;
}

static volatile bool _hit_flag = false;

bool isHitFlagSet() {
    return _hit_flag;
}

void setHitFlag(bool set) {
    _hit_flag = set;
}

static volatile int _freezeTime = 1000;

int getFreezeTime() {
    return _freezeTime;
}

void setFreezeTime(int time) {
    _freezeTime = time;
}

static volatile GameMode _mode = GameMode::B_SHOOTING;
static bool _selectView = true;

GameMode getGameMode() {
    return _mode;
}

void setGameMode(GameMode mode) {
    _mode = mode;
}

bool isSelectViewActive() {
    return _selectView;
}

void setSelectViewActive(bool active) {
    _selectView = active;
}

// SETTINGS画面はセレクト画面のサブ状態(_selectViewはtrueのまま重ねて使う)。
// main loopの分岐はセレクト扱いで済み、入力ルーティングと描画だけが切り替わる。
static bool _settingsView = false;

bool isSettingsViewActive() {
    return _settingsView;
}

void setSettingsViewActive(bool active) {
    _settingsView = active;
}

static bool _gameActive = false;

bool isGameActive() {
    return _gameActive;
}

void setGameActive(bool active) {
    _gameActive = active;
}

static volatile int _stopwatch = 0;

int getStopwatch() {
    return _stopwatch;
}

void setStopwatch(int value) {
    _stopwatch = value;
}

void decrementStopwatch() {
    _stopwatch--;
}
