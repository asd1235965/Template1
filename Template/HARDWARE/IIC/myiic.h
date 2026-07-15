#ifndef __MYIIC_H
#define __MYIIC_H

#include "sys.h"

/*
 * ============================================================
 *  软件 I2C（模拟 IIC）——给 NAU8822/NAU88C22 用
 * ============================================================
 *
 *  硬件接线（GTR 板）：
 *    SCL（时钟） -> PB6  = 板级 IO15 / CodeC_i2C_sCl
 *    SDA（数据） -> PB7  = 板级 IO14 / CodeC_i2C_sda
 *
 *  重要前提：
 *    Codec 的 MODE 脚必须为低电平，才是 2 线 I2C 模式。
 *    MODE 为高时芯片走 SPI，本文件所有函数都会失败（无 ACK）。
 *
 *  本文件做什么：
 *    只用 GPIO 翻转电平，手动“打”出 I2C 时序。
 *    不使用 STM32 硬件 I2C 外设。
 * ============================================================
 */

/* ------------------------------------------------------------
 * SDA 方向切换
 * I2C 的 SDA 是双向线：
 *   主机发数据时 -> 必须输出
 *   等从机 ACK / 读数据时 -> 必须输入
 * 下面两个宏直接改 GPIOB 的 CRL 配置寄存器（PB7 对应 CRL 的最高 4 位）
 *   8 = 浮空输入，3 = 推挽输出 50MHz
 * ------------------------------------------------------------ */
#define SDA_IN()  do { GPIOB->CRL &= 0x0FFFFFFF; GPIOB->CRL |= (u32)8 << 28; } while (0)
#define SDA_OUT() do { GPIOB->CRL &= 0x0FFFFFFF; GPIOB->CRL |= (u32)3 << 28; } while (0)

/* 位带方式操作单根 IO：写 SCL / 写 SDA / 读 SDA */
#define IIC_SCL    PBout(6)   /* PB6：时钟线，主机始终输出 */
#define IIC_SDA    PBout(7)   /* PB7：数据线，主机输出时用 */
#define READ_SDA   PBin(7)    /* PB7：数据线，主机输入时读电平 */

/* -------------------- 对外接口 -------------------- */
void IIC_Init(void);          /* 初始化 PB6/PB7，总线置空闲（双高） */
void IIC_Start(void);         /* 产生起始信号 START */
void IIC_Stop(void);          /* 产生停止信号 STOP */
void IIC_Send_Byte(u8 txd);   /* 主机发送 1 字节（高位先发） */
u8   IIC_Read_Byte(u8 ack);   /* 主机读取 1 字节；ack=1 回 ACK，ack=0 回 NACK */
u8   IIC_Wait_Ack(void);      /* 等从机应答：0=有 ACK，1=无应答/超时 */
void IIC_Ack(void);           /* 主机发出 ACK（拉低 SDA） */
void IIC_NAck(void);          /* 主机发出 NACK（释放 SDA 为高） */

#endif
