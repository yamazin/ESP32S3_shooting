#include "config.h"
#include "points.h"
#include "settings.h"

static float   _speed_kmh       = 0.0f;
static uint8_t _pt              = 0;
static uint8_t _hit_target      = 0;
static bool    _is_point_positive = true;
static int     _game_hit_count  = 0;
static int     _game_point      = 0;

void calculatePoints(float speed_kmh) {
    _speed_kmh = speed_kmh;
    // 閾値はSETTINGS画面で変更できる値(TH1<TH2<TH3、NVS保存)を参照する
    if      (speed_kmh >= getSpeedTh3()) _pt = 3;
    else if (speed_kmh >= getSpeedTh2()) _pt = 2;
    else if (speed_kmh >= getSpeedTh1()) _pt = 1;
    else                                 _pt = 0;
}

// Returns speed as int km/h for legacy display code
int getPower() {
    return (int)(_speed_kmh + 0.5f);
}

float getSpeedKmh() {
    return _speed_kmh;
}

void setSpeedKmh(float s) {
    _speed_kmh = s;
}

uint8_t getPt() {
    return _pt;
}

void setPt(uint8_t p) {
    _pt = p;
}

uint8_t getHitTarget() {
    return _hit_target;
}

void setHitTarget(uint8_t t) {
    _hit_target = t;
}

bool isPointPositive() {
    return _is_point_positive;
}

void setPointPositive(bool positive) {
    _is_point_positive = positive;
}

int getGameHitCount() {
    return _game_hit_count;
}

void addGameHitCount(int delta) {
    _game_hit_count += delta;
}

void setGameHitCount(int count) {
    _game_hit_count = count;
}

int getGamePoint() {
    return _game_point;
}

void addGamePoint(int delta) {
    _game_point += delta;
}

void setGamePoint(int point) {
    _game_point = point;
}
