# -*- coding: utf-8 -*-
from pathlib import Path

root = Path(r"D:\studenttools\Kile5\kaifa\Template\Template")

files = {}

files[r"HARDWARE\IIC\myiic.h"] = r'''#ifndef __MYIIC_H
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
'''

files[r"HARDWARE\IIC\myiic.c"] = r'''#include "myiic.h"
#include "delay.h"

/*
 * ============================================================
 *  软件 I2C 时序实现
 * ============================================================
 *  I2C 一笔通信的基本节奏：
 *    START -> 若干字节（每字节后跟 1 位 ACK）-> STOP
 *
 *  空闲时：SCL=1，SDA=1
 *  START ：SCL 为高时，SDA 从 1 掉到 0
 *  STOP  ：SCL 为高时，SDA 从 0 升到 1
 *  数据位：SCL 为低时改 SDA，SCL 为高时对方采样
 * ============================================================
 */

/**
  * @brief  初始化软件 I2C 引脚
  * @note   PB6=SCL，PB7=SDA，推挽输出，默认拉高（总线空闲）
  */
void IIC_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    /* 打开 GPIOB 时钟，否则后面写寄存器无效 */
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);

    /* PB6、PB7：推挽输出，50MHz */
    GPIO_InitStructure.GPIO_Pin   = GPIO_Pin_6 | GPIO_Pin_7;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOB, &GPIO_InitStructure);

    /* 空闲态：两根线都拉高 */
    GPIO_SetBits(GPIOB, GPIO_Pin_6 | GPIO_Pin_7);
}

/**
  * @brief  产生 I2C 起始信号 START
  * @note   条件：SCL 高期间，SDA 由高变低
  *         结束后把 SCL 拉低，表示“占用总线，准备发数据”
  */
void IIC_Start(void)
{
    SDA_OUT();      /* 主机要驱动 SDA，先切输出 */
    IIC_SDA = 1;    /* 先保证双高 */
    IIC_SCL = 1;
    delay_us(4);

    IIC_SDA = 0;    /* SCL 仍为高时，SDA 下降沿 = START */
    delay_us(4);

    IIC_SCL = 0;    /* 钳住时钟线，后续可以安全改 SDA */
}

/**
  * @brief  产生 I2C 停止信号 STOP
  * @note   条件：SCL 高期间，SDA 由低变高
  *         结束后总线回到空闲（双高）
  */
void IIC_Stop(void)
{
    SDA_OUT();
    IIC_SCL = 0;
    IIC_SDA = 0;    /* 先准备好“低” */
    delay_us(4);

    IIC_SCL = 1;    /* 时钟先升高 */
    IIC_SDA = 1;    /* SCL 为高时，SDA 上升沿 = STOP */
    delay_us(4);
}

/**
  * @brief  等待从机应答 ACK
  * @retval 0 = 收到 ACK（从机把 SDA 拉低）
  * @retval 1 = 超时/无应答（SDA 一直为高）
  * @note   主机发完 8 位数据后调用本函数。
  *         第 9 个时钟里，从机若在线会把 SDA 拉低。
  */
u8 IIC_Wait_Ack(void)
{
    u8 err = 0;

    SDA_IN();       /* 交给从机驱动 SDA，主机改为读 */
    IIC_SDA = 1;    /* 释放数据线（配合上拉） */
    delay_us(1);
    IIC_SCL = 1;    /* 第 9 个时钟：拉高，采样 ACK */
    delay_us(1);

    /* 若 SDA 一直为 1，说明没人应答 */
    while (READ_SDA)
    {
        err++;
        if (err > 250)          /* 简单超时保护，避免死等 */
        {
            IIC_Stop();
            return 1;           /* 失败 */
        }
    }

    IIC_SCL = 0;                /* 时钟拉低，结束这一拍 */
    return 0;                   /* 成功：读到 SDA=0 */
}

/**
  * @brief  主机发送 ACK
  * @note   主机读完一个字节后，若还要继续读，就发 ACK（SDA=0）
  */
void IIC_Ack(void)
{
    IIC_SCL = 0;
    SDA_OUT();
    IIC_SDA = 0;    /* 应答 = 拉低 */
    delay_us(2);
    IIC_SCL = 1;    /* 让从机看到 ACK */
    delay_us(2);
    IIC_SCL = 0;
}

/**
  * @brief  主机发送 NACK（非应答）
  * @note   主机读完最后一个字节后发 NACK（SDA=1），表示“读结束”
  */
void IIC_NAck(void)
{
    IIC_SCL = 0;
    SDA_OUT();
    IIC_SDA = 1;    /* 非应答 = 保持高 */
    delay_us(2);
    IIC_SCL = 1;
    delay_us(2);
    IIC_SCL = 0;
}

/**
  * @brief  主机发送 1 个字节
  * @param  txd : 要发送的数据，高位（bit7）先发
  * @note   本函数只负责发 8 位数据，不负责等 ACK。
  *         调用后通常要紧跟 IIC_Wait_Ack()。
  *
  *  每一位的动作：
  *    1) SCL 为低时，把数据位放到 SDA
  *    2) SCL 拉高，从机采样
  *    3) SCL 再拉低，准备下一位
  */
void IIC_Send_Byte(u8 txd)
{
    u8 t;

    SDA_OUT();
    IIC_SCL = 0;                /* 改数据前先把时钟拉低 */

    for (t = 0; t < 8; t++)
    {
        /* 取当前最高位：1 则 SDA 高，0 则 SDA 低 */
        if ((txd & 0x80) >> 7)
            IIC_SDA = 1;
        else
            IIC_SDA = 0;

        txd <<= 1;              /* 左移，准备下一位 */
        delay_us(2);

        IIC_SCL = 1;            /* 时钟升高：从机在这里采样 SDA */
        delay_us(2);
        IIC_SCL = 0;            /* 时钟拉低：准备下一位 */
        delay_us(2);
    }
}

/**
  * @brief  主机读取 1 个字节
  * @param  ack : 读完后主机的应答
  *               1 = 发 ACK（后面还要继续读）
  *               0 = 发 NACK（这是最后一个字节）
  * @retval 读到的 8 位数据
  * @note   主机只负责打时钟，数据由从机在 SCL 高电平时放到 SDA 上。
  */
u8 IIC_Read_Byte(u8 ack)
{
    u8 i;
    u8 receive = 0;

    SDA_IN();                   /* 读数据，SDA 改输入 */

    for (i = 0; i < 8; i++)
    {
        IIC_SCL = 0;
        delay_us(2);
        IIC_SCL = 1;            /* 时钟升高，采样一位 */

        receive <<= 1;          /* 腾出最低位 */
        if (READ_SDA)
            receive++;          /* SDA 为 1，则当前位记 1 */

        delay_us(1);
    }

    /* 根据调用方要求，回 ACK 或 NACK */
    if (ack)
        IIC_Ack();
    else
        IIC_NAck();

    return receive;
}
'''

files[r"HARDWARE\NAU8822\nau8822.h"] = r'''#ifndef __NAU8822_H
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
'''

files[r"HARDWARE\NAU8822\nau8822.c"] = r'''#include "nau8822.h"
#include "myiic.h"
#include "delay.h"

/*
 * ============================================================
 *  NAU8822 寄存器读写实现
 * ============================================================
 *  本文件不直接翻 GPIO，只调用 myiic 的：
 *    IIC_Start / IIC_Stop / IIC_Send_Byte
 *    IIC_Wait_Ack / IIC_Read_Byte
 *
 *  你可以把 myiic 想成“邮差”，nau8822 想成“写信格式”。
 * ============================================================
 */

/**
  * @brief  初始化 Codec 控制口
  * @note   目前只初始化软件 I2C。
  *         真正“能出声”的寄存器配置表还没写在这里。
  */
void NAU8822_Init(void)
{
    IIC_Init();     /* 配置 PB6/PB7 */
}

/**
  * @brief  探测：芯片在不在 I2C 总线上
  * @retval 0=在线，1=不在线
  *
  *  最简单的检测办法：
  *    发 START + 写地址 0x34，看有没有 ACK。
  *  不写寄存器，也不读数据，只问“有没有这颗从机”。
  */
u8 NAU8822_Check(void)
{
    IIC_Start();                        /* 开始一笔通信 */
    IIC_Send_Byte(NAU8822_ADDR_W);      /* 呼叫地址 0x34（写） */

    if (IIC_Wait_Ack())                 /* 没人拉低 SDA = 无应答 */
    {
        IIC_Stop();
        return NAU8822_ERR;
    }

    IIC_Stop();                         /* 有应答就正常结束 */
    return NAU8822_OK;
}

/**
  * @brief  写一个 9-bit 寄存器
  * @param  reg  : 寄存器号，例如 0x01 表示 R1
  * @param  data : 9 位数据，例如 0x15D
  * @retval 0=成功，1=失败
  *
  *  总线上的帧：
  *    START
  *    + 0x34                器件写地址
  *    + b1                  [寄存器地址 7 位][数据 D8]
  *    + b2                  [数据 D7..D0]
  *    + STOP
  *
  *  例子：WriteReg(0x01, 0x15D)
  *    reg  = 0000001
  *    data = 1_0101_1101
  *    b1   = 0000001_1 = 0x03
  *    b2   = 0101_1101 = 0x5D
  *    实际发送：START, 0x34, 0x03, 0x5D, STOP
  */
u8 NAU8822_WriteReg(u8 reg, u16 data)
{
    u8 b1;
    u8 b2;

    /* 1) 只保留 9 位有效数据 */
    data &= 0x01FF;

    /* 2) 按手册打包成两个字节 */
    b1 = (u8)(((reg & 0x7F) << 1) | ((data >> 8) & 0x01));
    b2 = (u8)(data & 0xFF);

    /* 3) 开始写事务 */
    IIC_Start();
    IIC_Send_Byte(NAU8822_ADDR_W);      /* 0x34：我对 0x1A 这颗芯片发起写 */
    if (IIC_Wait_Ack())
    {
        IIC_Stop();
        return NAU8822_ERR;
    }

    IIC_Send_Byte(b1);                  /* 寄存器地址 + D8 */
    if (IIC_Wait_Ack())
    {
        IIC_Stop();
        return NAU8822_ERR;
    }

    IIC_Send_Byte(b2);                  /* 数据低 8 位 */
    if (IIC_Wait_Ack())
    {
        IIC_Stop();
        return NAU8822_ERR;
    }

    IIC_Stop();
    return NAU8822_OK;
}

/**
  * @brief  读一个 9-bit 寄存器
  * @param  reg : 寄存器号
  * @retval 成功返回 0~0x1FF；失败返回 0xFFFF
  *
  *  为什么比“写”复杂？
  *    因为主机必须先告诉从机“我要看哪个寄存器”（先写），
  *    再改成读方向把数据拿回来（再读）。
  *
  *  总线上的帧：
  *    START
  *    + 0x34                先写
  *    + 地址字节            [A6..A0][0]
  *    + 再 START            重复起始，不释放总线
  *    + 0x35                改成读
  *    + 读高字节            有效位主要是 D8；主机回 ACK
  *    + 读低字节            D7..D0；主机回 NACK（表示读完）
  *    + STOP
  *
  *  拼回 9 位：
  *    value = ((hi & 0x01) << 8) | lo;
  */
u16 NAU8822_ReadReg(u8 reg)
{
    u8 addr_byte;
    u8 hi;
    u8 lo;

    /* 读操作里：寄存器地址字节 = 地址左移 1 位，最低位补 0 */
    addr_byte = (u8)((reg & 0x7F) << 1);

    /* -------- 第一段：写“寄存器号” -------- */
    IIC_Start();
    IIC_Send_Byte(NAU8822_ADDR_W);      /* 0x34 写 */
    if (IIC_Wait_Ack())
    {
        IIC_Stop();
        return NAU8822_READ_FAIL;
    }

    IIC_Send_Byte(addr_byte);           /* 告诉芯片：目标寄存器是谁 */
    if (IIC_Wait_Ack())
    {
        IIC_Stop();
        return NAU8822_READ_FAIL;
    }

    /* -------- 第二段：重复起始后改为读 -------- */
    IIC_Start();                        /* Repeated START，不断开总线 */
    IIC_Send_Byte(NAU8822_ADDR_R);      /* 0x35 读 */
    if (IIC_Wait_Ack())
    {
        IIC_Stop();
        return NAU8822_READ_FAIL;
    }

    hi = IIC_Read_Byte(1);              /* 先读高字节，主机 ACK：还要再读一字节 */
    lo = IIC_Read_Byte(0);              /* 再读低字节，主机 NACK：读结束 */
    IIC_Stop();

    /* 只取高字节最低位作为 D8，和低 8 位拼成 9-bit */
    return (u16)(((hi & 0x01) << 8) | lo);
}

/**
  * @brief  软件复位全部控制寄存器
  * @note   手册规定：对 R0 的任意写入都会触发复位。
  *         上电后建议先复位，再按顺序配置电源/时钟等。
  */
u8 NAU8822_SoftReset(void)
{
    return NAU8822_WriteReg(NAU8822_REG_RESET, 0x000);
}
'''

files[r"USER\main.c"] = r'''/**
  ******************************************************************************
  * @file    main.c
  * @brief   GTR 板：NAU8822 软件 I2C 联调演示
  *
  *  这个 main 不负责“放歌”，只验证一件事：
  *    STM32 能不能通过 I2C 找到 Codec，并完成寄存器写/读。
  *
  *  硬件：
  *    SCL = PB6 (IO15)
  *    SDA = PB7 (IO14)
  *    从机写地址 0x34，读地址 0x35
  *
  *  LED 含义（看灯就能判断卡在哪一步）：
  *    黄灯      : 初始化后，正在探测
  *    红灯快闪  : Check 失败 —— 连 ACK 都没有（接线/MODE/供电）
  *    红灯慢闪  : 有 ACK，但写/读寄存器失败
  *    绿灯+蓝闪 : I2C 通路正常，程序在运行
  ******************************************************************************
  */

#include "stm32f10x.h"
#include "delay.h"
#include "led.h"
#include "nau8822.h"

int main(void)
{
    u8  check;      /* Check() 返回值：0=在线，1=失败 */
    u8  wr_ok;      /* WriteReg() 返回值：0=写成功，1=写失败 */
    u16 reg_val;    /* ReadReg() 读回的 9-bit 值；失败时为 0xFFFF */
    u32 blink = 0;  /* 主循环计数，用来周期性闪蓝灯 */

    /* =========================================================
     * 1. 系统与外设初始化
     * ========================================================= */
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2); /* 中断优先级分组（工程统一设置） */
    delay_init();                                   /* 软件 I2C 需要 delay_us/delay_ms */
    LED_Init();                                     /* RGB LED，用于状态显示 */
    NAU8822_Init();                                 /* 内部调用 IIC_Init()，配置 PB6/PB7 */

    /* 黄灯：告诉你“程序已启动，开始探测芯片” */
    LED_SetRGB(500, 500, 0);
    delay_ms(200);

    /* =========================================================
     * 2. 探测 NAU8822 是否在总线上
     *    只发：START + 0x34 + 等 ACK
     * ========================================================= */
    check = NAU8822_Check();
    if (check != NAU8822_OK)
    {
        /*
         * 红灯快闪 = 最外层就失败了。
         * 优先查：
         *   1) Codec MODE 是否为低（I2C 模式）
         *   2) PB6/PB7 是否接到 SCLK/SDIO
         *   3) 3.3V、I2C 上拉是否正常
         */
        while (1)
        {
            LED_SetRGB(999, 0, 0);
            delay_ms(300);
            LED_SetRGB(0, 0, 0);
            delay_ms(300);
        }
    }

    /* =========================================================
     * 3. 软复位 + 写/读测试（R1）
     * ========================================================= */

    /* 写 R0 任意值：芯片内部全部寄存器恢复默认 */
    NAU8822_SoftReset();
    delay_ms(10);

    /*
     * 写 R1 = 0x15D（示例值，用于验证通信帧是否正确）
     * 注意：这还不是完整音频初始化，只是“能写进去”的通路测试。
     */
    wr_ok = NAU8822_WriteReg(NAU8822_REG_POWER1, 0x15D);
    delay_ms(2);

    /* 再把 R1 读回来，确认读帧也能走通 */
    reg_val = NAU8822_ReadReg(NAU8822_REG_POWER1);

    if ((wr_ok != NAU8822_OK) || (reg_val == NAU8822_READ_FAIL))
    {
        /*
         * 红灯慢闪 = 地址能应答，但寄存器读写失败。
         * 更可能是时序/打包/读流程问题，而不是完全没接到线。
         */
        while (1)
        {
            LED_SetRGB(999, 0, 0);
            delay_ms(800);
            LED_SetRGB(200, 0, 0);
            delay_ms(800);
        }
    }

    /* 能走到这里：写成功，且读没有返回失败码 */
    LED_SetRGB(0, 999, 0);     /* 绿灯：I2C 通路 OK */

    /* =========================================================
     * 4. 正常运行：保持绿灯，偶尔闪蓝；并定期复查在线状态
     * ========================================================= */
    while (1)
    {
        blink++;

        /* 大约每 50 次循环闪一下蓝灯，证明程序没死机 */
        if ((blink % 50U) == 0U)
        {
            LED_SetRGB(0, 0, 999);     /* 蓝 */
            delay_ms(40);
            LED_SetRGB(0, 999, 0);     /* 回到绿 */
        }

        /* 中途如果芯片掉线（插拔/供电异常），改红灯提示 */
        if (NAU8822_Check() != NAU8822_OK)
        {
            LED_SetRGB(999, 0, 0);
        }

        delay_ms(10);

        /* 避免某些编译器对“只写不读变量”告警；调试时可在这里看 reg_val */
        (void)reg_val;
    }
}
'''

# Write as GBK for Keil/Chinese Windows friendliness
for rel, content in files.items():
    path = root / rel
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(content, encoding="gbk", newline="\r\n")
    print("wrote", rel, path.stat().st_size)
print("done")