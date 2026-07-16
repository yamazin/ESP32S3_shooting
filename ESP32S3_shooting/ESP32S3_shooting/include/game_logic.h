#pragma once
#include "system_control.h"

// Accessed from the timer ISR in main.cpp
extern volatile long speedTimer;
extern volatile uint8_t speedTimerFlag;

// Game setup
void changePowerMode(bool strong);
void start_shooting_mode();
void activateGame();

// Per-mode idle functions (called from main loop)
void hit_idle();
void flashban_func_idle();
void flashbanex_func_idle();
void speedKing_func_idle();
void speedKingX_func_idle();

// State getters used by SpeedKing display
uint8_t getTryCount();
int     getSpeedTimerBuf();
long    getSpeedTimerSum();
