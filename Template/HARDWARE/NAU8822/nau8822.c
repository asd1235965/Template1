#include "nau8822.h"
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
