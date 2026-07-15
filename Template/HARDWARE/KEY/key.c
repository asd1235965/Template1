#include "key.h"

void KEY_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    /* 使能 GPIOB 和 GPIOC 时钟 */
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOC, ENABLE);

    /* 配置按键 A、B (PC4, PC5) — 上拉输入 */
    GPIO_InitStructure.GPIO_Pin = KEY_A_GPIO_PIN | KEY_B_GPIO_PIN;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_Init(GPIOC, &GPIO_InitStructure);

    /* 配置按键 X (PB0) — 上拉输入 */
    GPIO_InitStructure.GPIO_Pin = KEY_X_GPIO_PIN;
    GPIO_Init(GPIOB, &GPIO_InitStructure);
}

uint8_t KEY_A_Read(void)
{
    return GPIO_ReadInputDataBit(KEY_A_GPIO_PORT, KEY_A_GPIO_PIN);
}

uint8_t KEY_B_Read(void)
{
    return GPIO_ReadInputDataBit(KEY_B_GPIO_PORT, KEY_B_GPIO_PIN);
}

uint8_t KEY_X_Read(void)
{
    return GPIO_ReadInputDataBit(KEY_X_GPIO_PORT, KEY_X_GPIO_PIN);
}
