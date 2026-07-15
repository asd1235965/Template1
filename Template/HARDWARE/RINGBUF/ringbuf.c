/**
  ******************************************************************************
  * @file    ringbuf.c
  * @brief   环形缓冲区驱动程序实现
  *
  * 实现基于数组的循环队列，支持锁安全的单生产者/单消费者操作。
  * 生产者(串口中断)调用 RingBuf_Put 写入;
  * 消费者(主循环)调用 RingBuf_Get 读取。
  ******************************************************************************
  */

#include "ringbuf.h"

/** @brief 初始化环形缓冲区，将 head 和 tail 归零 */
void RingBuf_Init(RingBuf_t *rb)
{
    rb->head = 0;
    rb->tail = 0;
}

/** @brief 写入一个字节到环形缓冲区 */
uint8_t RingBuf_Put(RingBuf_t *rb, uint8_t data)
{
    uint16_t next = (rb->head + 1) % RINGBUF_SIZE;
    if (next == rb->tail) {
        return 0;   /* 缓冲区满 */
    }
    rb->buffer[rb->head] = data;
    rb->head = next;
    return 1;
}

/** @brief 从环形缓冲区读取一个字节 */
uint8_t RingBuf_Get(RingBuf_t *rb, uint8_t *data)
{
    if (rb->head == rb->tail) {
        return 0;   /* 缓冲区空 */
    }
    *data = rb->buffer[rb->tail];
    rb->tail = (rb->tail + 1) % RINGBUF_SIZE;
    return 1;
}

/** @brief 返回缓冲区中有效数据字节数 */
uint16_t RingBuf_DataCount(RingBuf_t *rb)
{
    if (rb->head >= rb->tail)
        return rb->head - rb->tail;
    else
        return RINGBUF_SIZE - (rb->tail - rb->head);
}

/** @brief 返回缓冲区空闲空间字节数 (保留一个空位用于区分满/空) */
uint16_t RingBuf_FreeCount(RingBuf_t *rb)
{
    return RINGBUF_SIZE - RingBuf_DataCount(rb) - 1;
}

/** @brief 清空环形缓冲区 */
void RingBuf_Flush(RingBuf_t *rb)
{
    rb->head = 0;
    rb->tail = 0;
}
