#ifndef COLORS_H
#define COLORS_H

#include "globals.h"

// Common color definitions for the HUB75 Matrix
// Note: These are macros that call dma_display->color565 at runtime to ensure
// they are evaluated after the display object is initialized in setup().

#define myBLACK   (dma_display->color565(0, 0, 0))
#define myWHITE   (dma_display->color565(255, 255, 255))
#define myRED     (dma_display->color565(255, 0, 0))
#define myGREEN   (dma_display->color565(0, 255, 0))
#define myBLUE    (dma_display->color565(0, 0, 255))
#define myYELLOW  (dma_display->color565(176, 176, 0))  // True Yellow (減光: 255だと明るすぎ)
#define myMAGENTA (dma_display->color565(255, 0, 255))  // Original "myYELLOW" value

// NeoPixel LED color definitions (8-bit RGB -> uint32_t)
#define LED_BLACK   (pixels.Color(0, 0, 0))
#define LED_WHITE   (pixels.Color(255, 255, 255))
#define LED_RED     (pixels.Color(255, 0, 0))
#define LED_GREEN   (pixels.Color(0, 255, 0))
#define LED_BLUE    (pixels.Color(0, 0, 255))
#define LED_CYAN    (pixels.Color(0, 255, 255))
#define LED_YELLOW  (pixels.Color(255, 255, 0))
#define LED_ORANGE  (pixels.Color(255, 100, 0))
#define LED_DIM_CYAN (pixels.Color(0, 15, 15))
#define LED_MID_GREEN (pixels.Color(0, 150, 0))
#define LED_DIM_RED   (pixels.Color(100, 0, 0))

#endif // COLORS_H
