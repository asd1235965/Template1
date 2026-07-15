#ifndef __NAU8822_H
#define __NAU8822_H

#include "sys.h"

/*
 * ============================================================
 *  NAU8822 / NAU88C22  控制接口驱动（2 线 I2C 模式）
 * ============================================================
 *
 *  芯片角色：I2C 从机（只能被 STM32 主机读写）
 *
 *  固定 7 位地址：0x1A（二进制 0011010）
 *    写地址字节 = 0x34 = (0x1A << 1) | 0
 *    读地址字节 = 0x35 = (0x1A << 1) | 1
 *
 *  每个控制寄存器的数据宽度是 9 bit（不是常见的 8 bit）
 *  写寄存器时拆成 2 个字节发送：
 *    第 1 字节 = [A6 A5 A4 A3 A2 A1 A0 D8]
 *    第 2 字节 = [D7 D6 D5 D4 D3 D2 D1 D0]
 *
 *  代码换算：
 *    b1 = (reg << 1) | ((data >> 8) & 0x01);
 *    b2 = data & 0xFF;
 *
 *  依赖：底层软件 I2C（myiic.c），引脚 PB6/PB7
 * ============================================================
 */

/* I2C 地址字节（已含 R/W 位） */
#define NAU8822_ADDR_W      0x34    /* 主机写从机 */
#define NAU8822_ADDR_R      0x35    /* 主机读从机 */

/* 常用寄存器号（只是编号，真正含义见 datasheet） */
#define NAU8822_REG_RESET   0x00    /* R0：任意写入都会软复位全部寄存器 */
#define NAU8822_REG_POWER1  0x01    /* R1：电源管理相关 */

/* 函数返回约定 */
#define NAU8822_OK          0       /* 成功 */
#define NAU8822_ERR         1       /* 失败（无 ACK / 通信中断） */
#define NAU8822_READ_FAIL   0xFFFF  /* 读失败专用返回值（正常数据只有 9 位，不会到 0xFFFF） */

/* -------------------- 对外接口 -------------------- */

/**
  * @brief  初始化：打开软件 I2C 引脚
  */
void NAU8822_Init(void);

/**
  * @brief  探测芯片是否在线
  * @retval NAU8822_OK  = 有 ACK，设备在
  * @retval NAU8822_ERR = 无应答
  */
u8   NAU8822_Check(void);

/**
  * @brief  写一个 9-bit 控制寄存器
  * @param  reg  : 寄存器地址，0 ~ 0x7F
  * @param  data : 要写入的值，只用低 9 位（0 ~ 0x1FF）
  * @retval NAU8822_OK / NAU8822_ERR
  */
u8   NAU8822_WriteReg(u8 reg, u16 data);

/**
  * @brief  读一个 9-bit 控制寄存器
  * @param  reg : 寄存器地址，0 ~ 0x7F
  * @retval 成功：0 ~ 0x1FF
  * @retval 失败：NAU8822_READ_FAIL (0xFFFF)
  */
u16  NAU8822_ReadReg(u8 reg);

/**
  * @brief  软件复位：写 R0 任意值即可复位全部寄存器
  * @retval NAU8822_OK / NAU8822_ERR
  */
u8   NAU8822_SoftReset(void);

#endif
