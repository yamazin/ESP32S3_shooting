#include "display_scheduler.h"
#include "display.h"

// Written by ISR (requestDraw), read/cleared by main loop (updateDisplay)
static volatile uint8_t draw_requests = 0;

void requestDraw(DrawTask task) {
    draw_requests |= task;
}

void clearDrawRequests() {
    draw_requests = 0;
}

void updateDisplay() {
    if (draw_requests == 0) return;

    // Process tasks one by one in priority order.
    // Each call executes only ONE task per loop if it's heavy, 
    // or we can chain some light ones.
    
    // 1. Highest Priority: Stopwatch (Real-time update)
    if (draw_requests & TASK_STOPWATCH) {
        LCD_stopwatch();
        draw_requests &= ~TASK_STOPWATCH;
        return; // Execute only one heavy task per loop iteration
    }

    // 2. Start View
    if (draw_requests & TASK_SHOOTING_START) {
        LCD_shooting_startview();
        draw_requests &= ~TASK_SHOOTING_START;
        return;
    }

    // 3. Shooting Idle (Hit display etc.)
    if (draw_requests & TASK_SHOOTING) {
        LCD_shooting_idle();
        draw_requests &= ~TASK_SHOOTING;
        return;
    }

    // 4. SpeedKing
    if (draw_requests & TASK_SPEEDKING) {
        LCD_speedKing_idle();
        draw_requests &= ~TASK_SPEEDKING;
        return;
    }

    // 5. SpeedKingX
    if (draw_requests & TASK_SPEEDKING_X) {
        LCD_speedKingX_idle();
        draw_requests &= ~TASK_SPEEDKING_X;
        return;
    }
}
