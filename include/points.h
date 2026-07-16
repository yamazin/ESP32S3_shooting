#pragma once
#include <Arduino.h>

/**
 * @brief Calculate points based on speed and update internal pt variable.
 * @param speed_kmh Ball speed in km/h
 */
void calculatePoints(float speed_kmh);

/**
 * @brief Get the last measured speed as int km/h (for display).
 * @return int speed [km/h]
 */
int getPower();

/**
 * @brief Get the last measured speed as float km/h.
 * @return float speed [km/h]
 */
float getSpeedKmh();

/**
 * @brief Store the measured speed.
 * @param s speed [km/h]
 */
void setSpeedKmh(float s);

/**
 * @brief Get the current point gain value.
 * @return uint8_t current pt
 */
uint8_t getPt();

/**
 * @brief Set the current point gain value.
 * @param p new pt value
 */
void setPt(uint8_t p);

/**
 * @brief Get the current hit target index.
 * @return uint8_t index of the target hit
 */
uint8_t getHitTarget();

/**
 * @brief Set the current hit target index.
 * @param t index of the target
 */
void setHitTarget(uint8_t t);


/**
 * @brief Check if the points should be displayed as positive (+) or negative (-).
 * @return true for positive (+), false for negative (-)
 */
bool isPointPositive();

/**
 * @brief Set whether bits should be displayed as positive (+) or negative (-).
 * @param positive true for positive, false for negative
 */
void setPointPositive(bool positive);

/**
 * @brief Get the current total game hit count.
 * @return int total hits
 */
int getGameHitCount();

/**
 * @brief Add to the total game hit count.
 * @param delta number of hits to add (can be negative)
 */
void addGameHitCount(int delta);

/**
 * @brief Set the total game hit count.
 * @param count new hit count
 */
void setGameHitCount(int count);

/**
 * @brief Get the current total game points.
 * @return int total points
 */
int getGamePoint();

/**
 * @brief Add to the total game points.
 * @param delta points to add (can be negative)
 */
void addGamePoint(int delta);

/**
 * @brief Set the total game points.
 * @param point new total points
 */
void setGamePoint(int point);
