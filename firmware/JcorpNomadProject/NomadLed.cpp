// 2026-11-27: T-Display-S3 has no software-controlled RGB status LED.
// GPIO38 belongs to the LCD backlight. Keep the firmware's LED hooks inert.
#include "NomadLed.h"

void ledSet(uint8_t, uint8_t, uint8_t) {}
void ledRainbowStep(uint16_t) {}
