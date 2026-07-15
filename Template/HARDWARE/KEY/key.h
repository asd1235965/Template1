#ifndef __KEY_H
#define __KEY_H

#include "stm32f10x.h"

/* 按键引脚定义 */
#define KEY_A_GPIO_PORT   GPIOC
#define KEY_A_GPIO_PIN    GPIO_Pin_4

#define KEY_B_GPIO_PORT   GPIOC
#define KEY_B_GPIO_PIN    GPIO_Pin_5

#define KEY_X_GPIO_PORT   GPIOB
#define KEY_X_GPIO_PIN    GPIO_Pin_0

/* 按键状态 (上拉输入: 按下=0, 释放=1) */
#define KEY_PRESSED   0
#define KEY_RELEASED  1

void KEY_Init(void);
uint8_t KEY_A_Read(void);
uint8_t KEY_B_Read(void);
uint8_t KEY_X_Read(void);

#endif
