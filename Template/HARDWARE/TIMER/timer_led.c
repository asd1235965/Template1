#include "timer_led.h"

/* ─────────────────────────────────────────────
 *  学习目标: STM32 定时器基础
 *
 *  硬件: LEDR = PC7 (TIM3_CH2)
 *
 *  TIM2: 定时器中断, 每 1 秒翻转 LED
 *  TIM3: PWM 输出, 固定 50% 亮度
 *
 *  时钟计算:
 *   72MHz (系统时钟)
 *   → APB1 分频器 (/2=36MHz, 但 TIM 有 x2 倍频 → 72MHz)
 *   → TIM2_PSC = 7199  → 72MHz / (7199+1) = 10kHz
 *   → TIM2_ARR = 9999  → 10kHz / (9999+1) = 1Hz = 1秒
 * ───────────────────────────────────────────── */

void TIM_LED_Init(void)
{
    /* ─── 1. 配置 LED 引脚 (PC7 = TIM3_CH2) ─── */
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOC | RCC_APB2Periph_AFIO, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM2 | RCC_APB1Periph_TIM3, ENABLE);

    GPIO_PinRemapConfig(GPIO_FullRemap_TIM3, ENABLE);

    /* 三步: GPIO低电平 → 启TIM3 → 切AF_PP */
    GPIO_InitTypeDef gpio;
    gpio.GPIO_Pin = GPIO_Pin_7;
    gpio.GPIO_Mode = GPIO_Mode_Out_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOC, &gpio);
    GPIO_ResetBits(GPIOC, GPIO_Pin_7);

    /* ─── 2. 配置 TIM2 — 定时器中断 (1秒) ─── */
    TIM_TimeBaseInitTypeDef tim;
    TIM_TimeBaseStructInit(&tim);                     // 先恢复默认

    /* ▲ 关键参数 ▲
     * TIM_Prescaler : 预分频 (72MHz / (PSC+1) = 定时器频率)
     * TIM_Period    : 自动重载值 (频率 / (ARR+1) = 最终频率)
     * 目标: 1Hz = 72MHz / (7199+1) / (9999+1)
     */
    tim.TIM_Prescaler = 7199;
    tim.TIM_CounterMode = TIM_CounterMode_Up;
    tim.TIM_Period = 9999;
    tim.TIM_ClockDivision = 0;
    TIM_TimeBaseInit(TIM2, &tim);

    /* 使能 TIM2 更新中断 */
    TIM_ITConfig(TIM2, TIM_IT_Update, ENABLE);

    /* 启动 TIM2 */
    TIM_Cmd(TIM2, ENABLE);

    /* ─── 3. 配置 TIM3 — PWM (固定 50% 亮度) ─── */
    TIM_OCInitTypeDef oc;
    oc.TIM_OCMode = TIM_OCMode_PWM1;
    oc.TIM_OutputState = TIM_OutputState_Enable;
    oc.TIM_OCPolarity = TIM_OCPolarity_High;
    oc.TIM_Pulse = 0;
    TIM_OC2Init(TIM3, &oc);

    TIM_OC2PreloadConfig(TIM3, TIM_OCPreload_Enable);
    TIM_ARRPreloadConfig(TIM3, ENABLE);

    /* TIM3 时基: 1kHz PWM */
    TIM_TimeBaseStructInit(&tim);
    tim.TIM_Prescaler = 71;     // 72MHz / 72 = 1MHz
    tim.TIM_Period = 999;       // 1MHz / 1000 = 1kHz
    tim.TIM_CounterMode = TIM_CounterMode_Up;
    TIM_TimeBaseInit(TIM3, &tim);

    TIM_GenerateEvent(TIM3, TIM_EventSource_Update);
    TIM_Cmd(TIM3, ENABLE);

    /* 等稳定后切 AF_PP */
    volatile uint32_t i;
    for (i = 0; i < 1000; i++);

    gpio.GPIO_Mode = GPIO_Mode_AF_PP;
    GPIO_Init(GPIOC, &gpio);

    /* 设置 50% 占空比 */
    TIM_SetCompare2(TIM3, 500);
}

/* ─── TIM2 中断服务函数 ───
 *  每 1 秒进入一次, 翻转 LEDR (PC7) 的状态。
 *  注意: TIM_OC2 是 PWM 输出, 不能直接翻转。
 *  这里通过改变 PWM 占空比来 "闪烁"。
 *
 *  想让 LED 完全亮灭, 可以用两种方法:
 *   方法A: 改 CCR 为 0 或 999 (PWM 全关/全开)
 *   方法B: 重新配置 GPIO 模式 (麻烦)
 *
 *  这里用方法A:
 *   亮: CCR=999 (占空比 100%)
 *   灭: CCR=0   (占空比 0%)
 */
void TIM2_IRQHandler(void)
{
    if (TIM_GetITStatus(TIM2, TIM_IT_Update))
    {
        static uint8_t led_on = 0;

        if (led_on)
            TIM_SetCompare2(TIM3, 0);       // 灭
        else
            TIM_SetCompare2(TIM3, 999);     // 亮

        led_on = !led_on;

        TIM_ClearITPendingBit(TIM2, TIM_IT_Update);
    }
}
