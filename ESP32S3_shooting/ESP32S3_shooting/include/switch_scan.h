#ifndef SWITCH_SCAN_H
#define SWITCH_SCAN_H

#include <Arduino.h>

/**
 * @brief Interrupt service routine for button scanning.
 * Should be called periodically (e.g., every 500us).
 */
void IRAM_ATTR switch_scan_int();

/**
 * @brief Handle momentary button push actions.
 * Usually called in the main loop.
 */
void switch_push();

/**
 * @brief Handle long-press button actions (mode switching).
 * Usually called in the main loop.
 */
void switch_hold();

#endif // SWITCH_SCAN_H
