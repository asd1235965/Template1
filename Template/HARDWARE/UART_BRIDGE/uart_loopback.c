/**
  ******************************************************************************
  * @file    uart_loopback.c
  * @brief   自环通信模块实现
  *
  * USART2 自环通信驱动，基于环形缓冲区实现非阻塞接收。
  *
  * 软件自环模式 (LOOPBACK_MODE_ENABLE == 1):
  *   UART_SendByte 在通过 USART2 发送的同时，将数据也写入 g_rx_ring
  *   环形缓冲区。主循环通过 UART_ReadByte 读取自己"发出去"的数据，
  *   从而无需外部接线即可验证环形缓冲区的完整收发通路。
  *
  * 硬件模式 (LOOPBACK_MODE_ENABLE == 0):
  *   真实 USART2 收发，需要外部回路或蓝牙模块配合。
  ******************************************************************************
  */

#include "uart_loopback.h"

/* ========== 全局环形缓冲区 ========== */

/** @brief USART2 接收环形缓冲区 */
RingBuf_t g_rx_ring;

/* ========== USART2 初始化 ========== */

/**
  * @brief  初始化 USART2 自环通信
  * @note   TX: PA2 (复用推挽输出)
  *         RX: PA3 (浮空输入)
  *         中断优先级: 抢占 3, 子优先级 2
  */
void UART_Loopback_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;
    USART_InitTypeDef USART_InitStructure;
    NVIC_InitTypeDef NVIC_InitStructure;

    /* 初始化环形缓冲区 */
    RingBuf_Init(&g_rx_ring);

    /* 使能 USART2 (APB1) 和 GPIOA (APB2) 时钟 */
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_USART2, ENABLE);
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);

    /* USART2_TX: PA2 */
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_2;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF_PP;
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    /* USART2_RX: PA3 */
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_3;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    /* NVIC 配置 */
    NVIC_InitStructure.NVIC_IRQChannel = USART2_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 3;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority = 2;
    NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&NVIC_InitStructure);

    /* USART 参数: 8N1, 无硬件流控, 收发使能 */
    USART_InitStructure.USART_BaudRate = LOOPBACK_BAUDRATE;
    USART_InitStructure.USART_WordLength = USART_WordLength_8b;
    USART_InitStructure.USART_StopBits = USART_StopBits_1;
    USART_InitStructure.USART_Parity = USART_Parity_No;
    USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    USART_InitStructure.USART_Mode = USART_Mode_Rx | USART_Mode_Tx;
    USART_Init(USART2, &USART_InitStructure);

    /* 使能接收中断 */
    USART_ITConfig(USART2, USART_IT_RXNE, ENABLE);

    /* 使能 USART2 */
    USART_Cmd(USART2, ENABLE);
}

/* ========== 发送函数 (阻塞) ========== */

/**
  * @brief  通过 USART2 发送一个字节
  *         软件自环模式下同时将数据回写入接收环缓冲
  */
void UART_SendByte(uint8_t data)
{
    /* 软件自环: 将发送数据同时写入接收环缓冲 */
#if (LOOPBACK_MODE_ENABLE == 1)
    RingBuf_Put(&g_rx_ring, data);
#endif

    /* 真实 USART2 发送 */
    while (!(USART2->SR & USART_FLAG_TXE));
    USART2->DR = data;
}

/** @brief 通过 USART2 发送数据缓冲区 */
void UART_SendBuffer(uint8_t *buf, uint16_t len)
{
    for (uint16_t i = 0; i < len; i++) {
        UART_SendByte(buf[i]);
    }
}

/** @brief 通过 USART2 发送字符串 */
void UART_SendString(char *str)
{
    while (*str) {
        UART_SendByte((uint8_t)*str++);
    }
}

/* ========== 读取函数 ========== */

/** @brief 从接收环形缓冲区读取一个字节 */
uint8_t UART_ReadByte(uint8_t *data)
{
    return RingBuf_Get(&g_rx_ring, data);
}

/** @brief 清空接收环形缓冲区 */
void UART_FlushRx(void)
{
    RingBuf_Flush(&g_rx_ring);
}

/** @brief 返回接收环形缓冲区中有效数据字节数 */
uint16_t UART_RxDataCount(void)
{
    return RingBuf_DataCount(&g_rx_ring);
}

/* ========== 中断服务函数 ========== */

/**
  * @brief  USART2 中断服务函数
  *         将接收到的字节存入 g_rx_ring 环形缓冲区
  */
void USART2_IRQHandler(void)
{
    if (USART_GetITStatus(USART2, USART_IT_RXNE)) {
        uint8_t data = (uint8_t)(USART2->DR & 0xFF);
        RingBuf_Put(&g_rx_ring, data);
        USART_ClearITPendingBit(USART2, USART_IT_RXNE);
    }
}
