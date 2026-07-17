#pragma once
#include "Arduino.h"

/**
 * @brief Game modes enum to replace magic numbers.
 */
enum class GameMode {
    B_SHOOTING = 1,
    CLASSIC = 2,
    FLASH_BAN = 3,
    FLASH_BAN_EX = 4,
    FLASH_BAN_B = 5,
    FLASH_BAN_EX_B = 6,
    SPEED_KING = 7,
    SETTINGS = 8,       // ゲームではなく設定画面のエントリ(セレクト巡回に含めるため連番)
    SPEED_KING_X3 = 9   // 一旦廃止(セレクト対象外、ロジックは残置)
};

/**
 * @brief Initialize system control module.
 */
void initSystemControl();

/**
 * @brief Check if the hit scan is enabled.
 * @return true if enabled
 */
bool isHitScanEnabled();

/**
 * @brief Enable or disable the hit scan.
 * @param enable true to enable
 */
void setHitScanEnable(bool enable);

/**
 * @brief Check if the switch scan is enabled.
 * @return true if enabled
 */
bool isSwScanEnabled();

/**
 * @brief Enable or disable the switch scan.
 * @param enable true to enable
 */
void setSwScanEnable(bool enable);

/**
 * @brief Check if the stopwatch is enabled.
 * @return true if enabled
 */
bool isStopwatchEnabled();

/**
 * @brief Enable or disable the stopwatch.
 * @param enable true to enable
 */
void setStopwatchEnable(bool enable);

/**
 * @brief Check if the hit flag is set.
 * @return true if set
 */
bool isHitFlagSet();

/**
 * @brief Set or clear the hit flag.
 * @param set true to set the flag
 */
void setHitFlag(bool set);

/**
 * @brief Get the hit detection freeze time.
 * @return freeze time in 100us units
 */
int getFreezeTime();

/**
 * @brief Set the hit detection freeze time.
 * @param time freeze time in 100us units
 */
void setFreezeTime(int time);

/**
 * @brief Get the current game mode.
 * @return current GameMode
 */
GameMode getGameMode();

/**
 * @brief Set the game mode.
 * @param mode GameMode to set
 */
void setGameMode(GameMode mode);

/**
 * @brief Check if we are in select view.
 * @return true if in select view
 */
bool isSelectViewActive();

/**
 * @brief Set the select view active status.
 * @param active true to activate select view
 */
void setSelectViewActive(bool active);

/**
 * @brief Check if the SETTINGS screen is active (sub-state of select view).
 * @return true if settings screen is shown
 */
bool isSettingsViewActive();

/**
 * @brief Set the SETTINGS screen active status.
 * @param active true to activate settings screen
 */
void setSettingsViewActive(bool active);

/**
 * @brief Check if the game is active (countdown finished).
 * @return true if game is active
 */
bool isGameActive();

/**
 * @brief Set the game active status.
 * @param active true if game is active
 */
void setGameActive(bool active);

/**
 * @brief Get the current stopwatch value.
 * @return seconds remaining
 */
int getStopwatch();

/**
 * @brief Set the stopwatch value.
 * @param value seconds
 */
void setStopwatch(int value);

/**
 * @brief Decrement the stopwatch by 1.
 */
void decrementStopwatch();
