#ifndef __LED_H
#define __LED_H

#include "stm32f10x.h"

#define LED_PWM_MAX  999

void LED_Init(void);
void LED_SetRGB(uint16_t red, uint16_t green, uint16_t blue);

#endif
