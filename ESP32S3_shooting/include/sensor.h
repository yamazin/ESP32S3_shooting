#ifndef SENSOR_H
#define SENSOR_H

// Attach GPIO interrupts for all 6 phototransistor pins. Call once in setup().
void sensor_setup();

// Process pending speed measurements. Call every loop iteration.
// Sets hitFlag/hitTarget/speed when a valid hit is detected.
void sensor_idle();

#endif // SENSOR_H
