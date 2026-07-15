/**
  ******************************************************************************
  * @file    ringbuf.h
  * @brief   环形缓冲区驱动程序头文件
  *
  * 提供通用环形缓冲区(循环队列)的数据结构及操作函数。
  * 适用于单生产者(中断) / 单消费者(主循环)的锁安全场景。
  ******************************************************************************
  * @attention
  *
  * 环形缓冲区大小为 RINGBUF_SIZE 字节，
  * 实际可存储的数据量为 RINGBUF_SIZE - 1 字节。
  * head 指向下一写入位置，tail 指向下一读取位置。
  * head == tail 表示空; (head+1) % SIZE == tail 表示满。
  *
  ******************************************************************************
  */

#ifndef __RINGBUF_H
#define __RINGBUF_H

#include "stm32f10x.h"

/** @brief 环形缓冲区大小 (字节) */
#define RINGBUF_SIZE    256

/**
  * @brief 环形缓冲区结构体
  * @note  head/tail 使用 volatile 防止编译器优化中断与主循环的共享访问
  */
typedef struct {
    volatile uint8_t  buffer[RINGBUF_SIZE]; /**< 数据存储区 */
    volatile uint16_t head;                 /**< 写入偏移 (生产者) */
    volatile uint16_t tail;                 /**< 读取偏移 (消费者) */
} RingBuf_t;

/** @brief 初始化环形缓冲区 */
void RingBuf_Init(RingBuf_t *rb);

/**
  * @brief  向环形缓冲区写入一个字节
  * @param  rb   : 缓冲区对象指针
  * @param  data : 待写入的字节
  * @retval 1 : 成功; 0 : 缓冲区已满
  */
uint8_t RingBuf_Put(RingBuf_t *rb, uint8_t data);

/**
  * @brief  从环形缓冲区读取一个字节
  * @param  rb   : 缓冲区对象指针
  * @param  data : 输出参数，读取到的字节
  * @retval 1 : 成功; 0 : 缓冲区为空
  */
uint8_t RingBuf_Get(RingBuf_t *rb, uint8_t *data);

/** @brief 返回缓冲区中当前有效数据的字节数 */
uint16_t RingBuf_DataCount(RingBuf_t *rb);

/** @brief 返回缓冲区中剩余空闲空间的字节数 */
uint16_t RingBuf_FreeCount(RingBuf_t *rb);

/** @brief 清空环形缓冲区 (重置 head/tail) */
void RingBuf_Flush(RingBuf_t *rb);

#endif /* __RINGBUF_H */
