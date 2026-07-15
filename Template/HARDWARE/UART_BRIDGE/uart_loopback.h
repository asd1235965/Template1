/**
  ******************************************************************************
  * @file    uart_loopback.h
  * @brief   自环通信模块头文件
  *
  * 基于环形缓冲区的 USART2 自环通信驱动。
  * STM32 通过 USART2(PA2-TX/PA3-RX) 发送数据并接收响应，
  * 接收数据通过环形缓冲区暂存，供主循环处理。
  *
  * 支持两种模式:
  *   1. 软件自环模式 (LOOPBACK_MODE_ENABLE = 1): 发送时自动将数据回写入
  *      接收环形缓冲区，无需外部跳线即可验证字环通信通路。
  *   2. 硬件模式 (LOOPBACK_MODE_ENABLE = 0): 连接蓝牙模块 RDA5876 或
  *      外部短接 PA2-PA3，MCU 主动发送命令并接收真实回复。
  *
  * 硬件连接:
  *   USART2_TX - PA2  (Pin16 / BT_UART_TX)
  *   USART2_RX - PA3  (Pin17 / BT_UART_RX)
  ******************************************************************************
  */

#ifndef __UART_LOOPBACK_H
#define __UART_LOOPBACK_H

#include "stm32f10x.h"
#include "ringbuf.h"

/* ========== 自环模式配置 ========== */

/**
  * @brief 软件自环模式开关
  *        1 = 启用: 发送时自动将数据回写至接收环缓冲 (无需外部接线)
  *        0 = 禁用: 通过外部回路或蓝牙模块真实收发
  */
#define LOOPBACK_MODE_ENABLE    0

/* ========== 波特率配置 ========== */

/** @brief USART2 通信波特率 */
#define LOOPBACK_BAUDRATE  115200

/* ========== 外部全局变量 ========== */

/** @brief USART2 接收环形缓冲区 (中断写入 / 软件自环写入) */
extern RingBuf_t g_rx_ring;

/* ========== 函数声明 ========== */

/** @brief 初始化 USART2 (PA2-TX, PA3-RX) 及环形缓冲区接收中断 */
void UART_Loopback_Init(void);

/**
  * @brief  通过 USART2 发送一个字节 (阻塞)
  *         软件自环模式下同时将数据回写至接收环缓冲
  * @param  data : 待发送的字节
  */
void UART_SendByte(uint8_t data);

/**
  * @brief  通过 USART2 发送缓冲区数据
  * @param  buf : 数据缓冲区指针
  * @param  len : 数据长度
  */
void UART_SendBuffer(uint8_t *buf, uint16_t len);

/**
  * @brief  通过 USART2 发送字符串
  * @param  str : 以 '\0' 结尾的字符串
  */
void UART_SendString(char *str);

/**
  * @brief  从环形缓冲区读取一个已接收的字节
  * @param  data : 输出参数，存放读取到的字节
  * @retval 1 : 成功读取到数据; 0 : 缓冲区为空
  */
uint8_t UART_ReadByte(uint8_t *data);

/** @brief 清空接收环形缓冲区 */
void UART_FlushRx(void);

/** @brief 返回接收环形缓冲区中有效数据字节数 */
uint16_t UART_RxDataCount(void);

#endif /* __UART_LOOPBACK_H */
