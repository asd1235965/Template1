#ifndef __JOYSTICK_H
#define __JOYSTICK_H

#include "stm32f10x.h"

#define L3_PRESSED   0
#define L3_RELEASED  1

void JOYSTICK_Init(void);
void JOYSTICK_ReadXY(uint16_t *lx, uint16_t *ly);
uint8_t JOYSTICK_L3_IsPressed(void);

#endif
