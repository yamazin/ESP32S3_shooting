#pragma once
#include <Arduino.h>

/**
 * @brief Run idle LED animation for shooting mode.
 */
void LED_shooting_idle();

/**
 * @brief Run idle LED animation for flashban mode.
 */
void LED_flashban_idle();

/**
 * @brief Set the LED flag 1 for a specific target.
 * @param index target index (0-2)
 * @param value flag value
 */
void setLedFlag1(int index, bool value);

/**
 * @brief Get the LED flag 1 for a specific target.
 * @param index target index (0-2)
 * @return flag value
 */
bool getLedFlag1(int index);

/**
 * @brief Set the LED flag 2 for a specific target.
 * @param index target index (0-2)
 * @param value flag value
 */
void setLedFlag2(int index, bool value);

/**
 * @brief Get the LED flag 2 for a specific target.
 * @param index target index (0-2)
 * @return flag value
 */
bool getLedFlag2(int index);
