#include "myiic.h"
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
