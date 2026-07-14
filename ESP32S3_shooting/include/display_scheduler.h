#ifndef DISPLAY_SCHEDULER_H
#define DISPLAY_SCHEDULER_H

#include <Arduino.h>

/**
 * @brief Enum for drawing tasks, ordered by priority (highest first).
 */
enum DrawTask {
    TASK_STOPWATCH      = 0x01,
    TASK_SHOOTING_START = 0x02,
    TASK_SHOOTING       = 0x04,
    TASK_SPEEDKING      = 0x08,
    TASK_SPEEDKING_X    = 0x10,
    // Add more tasks as needed
};

/**
 * @brief Request a drawing task to be performed.
 * @param task The task bit to set.
 */
void requestDraw(DrawTask task);

/**
 * @brief Process pending drawing tasks using priority and time-slicing.
 * Call this once per loop iteration.
 */
void updateDisplay();

/**
 * @brief Clear all pending draw requests.
 */
void clearDrawRequests();

#endif // DISPLAY_SCHEDULER_H
