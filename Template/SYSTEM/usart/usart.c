/**
  ******************************************************************************
  * @file    usart.c
  * @brief   printf 重定向支持
  *
  * 仅保留 fputc 函数用于 printf 输出。
  * USART2 自环通信的初始化与中断处理请参考 uart_loopback.c。
  *
  * @note   不使用半主机模式
  ******************************************************************************
  */

#include "sys.h"
#include "usart.h"

#if 1
#pragma import(__use_no_semihosting)

struct __FILE {
    int handle;
};

FILE __stdout;

int _sys_exit(int x) { x = x; }

int fputc(int ch, FILE *f)
{
    while ((USART1->SR & 0x40) == 0);
    USART1->DR = (uint8_t)ch;
    return ch;
}
#endif
