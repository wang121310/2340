/**
*********************************************************************************************************
*               Copyright(c) 2018, Realtek Semiconductor Corporation. All rights reserved.
*********************************************************************************************************
* @file     io_i2c.c
* @brief    This file provides demo code of i2c master.
            STK8321 is slave.
            Read the chip id of STK8321 and Gsensor outdata.
* @details
* @author   yuan
* @date     2018-12-07
* @version  v1.0
*********************************************************************************************************
*/

/* Includes ------------------------------------------------------------------*/
#include "io_i2c.h"
#include "trace.h"

#define MASTER_INTERRUPT    0   //set 0 if use I2C polling mose.

#define WRITE_LEN       12
#define READ_LEN        12

/* Globals ------------------------------------------------------------------*/
uint8_t rx_data[READ_LEN] = {0};

/**
  * @brief  Initialization of pinmux settings and pad settings.
  * @param  No parameter.
  * @return void
*/
void board_i2c_init(void)
{
    Pad_Config(I2C0_SCL_PIN, PAD_PINMUX_MODE, PAD_IS_PWRON, PAD_PULL_UP, PAD_OUT_ENABLE, PAD_OUT_HIGH);
    Pad_Config(I2C0_SDA_PIN, PAD_PINMUX_MODE, PAD_IS_PWRON, PAD_PULL_UP, PAD_OUT_ENABLE, PAD_OUT_HIGH);

    Pinmux_Config(I2C0_SCL_PIN, I2C0_CLK);
    Pinmux_Config(I2C0_SDA_PIN, I2C0_DAT);
}

void I2C_MasterINT_Write(I2C_TypeDef *I2Cx, uint8_t *pBuf, uint16_t len)
{
    uint16_t cnt = 0;
    /* Check the parameters */
    assert_param(IS_I2C_ALL_PERIPH(I2Cx));

    /* Write in the DR register the data to be sent */
    for (cnt = 0; cnt < len; cnt++)
    {
        if (cnt >= len - 1)
        {
            /*generate stop signal*/
            I2Cx->IC_DATA_CMD = (*pBuf++) | (1 << 9);
        }
        else
        {
            I2Cx->IC_DATA_CMD = *pBuf++;
        }
    }
}

void I2C_MasterINT_Read(I2C_TypeDef *I2Cx, uint8_t *pBuf, uint16_t len)
{
    uint16_t cnt = 0;
    uint32_t reg_value = 0;

    /* Check the parameters */
    assert_param(IS_I2C_ALL_PERIPH(I2Cx));

    /* read in the DR register the data to be sent */
    for (cnt = 0; cnt < len; cnt++)
    {
        if (cnt >= len - 1)
        {
            /* generate stop singal */
            I2Cx->IC_DATA_CMD = (reg_value) | (0x0003 << 8);
        }
        else
        {
            I2Cx->IC_DATA_CMD = (reg_value) | (0x0001 << 8);
        }
    }
}

/**
  * @brief  Initialize i2c peripheral.
  * @param  No parameter.
  * @return void
  */
void driver_i2c_init(void)
{
    uint8_t i2c_writeBuf[16]    = {0x00, 0x00, 0x66, 0x68, 0x77, 0x88, 0x99, 0x12, 022, 0x56};
    uint8_t i2c_readBuf[16]     = {0};
    RCC_PeriphClockCmd(APBPeriph_I2C0, APBPeriph_I2C0_CLOCK, ENABLE);

    I2C_InitTypeDef  I2C_InitStruct;
    I2C_StructInit(&I2C_InitStruct);

    I2C_InitStruct.I2C_ClockSpeed           = 100000;
    I2C_InitStruct.I2C_DeviveMode           = I2C_DeviveMode_Master;
    I2C_InitStruct.I2C_AddressMode          = I2C_AddressMode_7BIT;
    I2C_InitStruct.I2C_SlaveAddress         = 0x50;
    I2C_InitStruct.I2C_Ack                  = I2C_Ack_Enable;
    I2C_InitStruct.I2C_RxThresholdLevel = 12;

    I2C_Init(I2C0, &I2C_InitStruct);
    I2C_Cmd(I2C0, ENABLE);

#if MASTER_INTERRUPT
    I2C_ClearINTPendingBit(I2C0, I2C_INT_STOP_DET);
    I2C_INTConfig(I2C0, I2C_INT_STOP_DET | I2C_INT_RX_FULL, ENABLE);

    /* Config I2C interrupt */
    NVIC_InitTypeDef NVIC_InitStruct;
    NVIC_InitStruct.NVIC_IRQChannel = I2C0_IRQn;
    NVIC_InitStruct.NVIC_IRQChannelPriority = 3;
    NVIC_InitStruct.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&NVIC_InitStruct);

    I2C_MasterINT_Write(I2C0, i2c_writeBuf, WRITE_LEN);
    I2C_MasterINT_Read(I2C0, i2c_readBuf, READ_LEN);

#else
    //I2C_RepeatRead(I2C0, i2c_writeBuf, 4, i2c_readBuf, 10);
    I2C_MasterWrite(I2C0, i2c_writeBuf, WRITE_LEN);
    I2C_MasterRead(I2C0, i2c_readBuf, READ_LEN);
    APP_PRINT_ERROR1("[IIC]%b", TRACE_BINARY(READ_LEN, i2c_readBuf));

#endif
}

/**
  * @brief  Handle i2c data function.
  * @param  No parameter.
  * @return void
  */
void io_handle_i2c_msg(T_IO_MSG *io_i2c_msg)
{
//    io_i2c_handle_msg(io_i2c_msg);
}

void DataTrans_I2C_ReceiveBuf(I2C_TypeDef *I2Cx, uint8_t *pBuf, uint16_t len)
{
    /* Check the parameters */
    assert_param(IS_I2C_ALL_PERIPH(I2Cx));

    while (len--)
    {
        *pBuf++ = (uint8_t)I2Cx->IC_DATA_CMD;
    }
}

/**
  * @brief  I2C0 interrupt handle function.
  * @param  None.
  * @return None.
*/
void I2C0_Handler(void)
{
    APP_PRINT_ERROR0("[IIC]I2C intr");
    if (I2C_GetINTStatus(I2C0, I2C_INT_STOP_DET) == SET)
    {
        APP_PRINT_ERROR0("Enter I2C0 interrupt I2C_INT_STOP_DET!");
        I2C_ClearINTPendingBit(I2C0, I2C_INT_STOP_DET);
        uint32_t len = I2C_GetRxFIFOLen(I2C0);
        if (len)
        {
            DataTrans_I2C_ReceiveBuf(I2C0, rx_data, len);
            APP_PRINT_ERROR1("[IIC]%b", TRACE_BINARY(len, rx_data));
        }
    }
    if (I2C_GetINTStatus(I2C0, I2C_INT_RX_FULL) == SET)
    {
        APP_PRINT_ERROR0("Enter I2C0 interrupt I2C_INT_RX_FULL!");
        I2C_ClearINTPendingBit(I2C0, I2C_INT_STOP_DET);
        uint32_t len = I2C_GetRxFIFOLen(I2C0);
        if (len)
        {
            DataTrans_I2C_ReceiveBuf(I2C0, rx_data, len);
            APP_PRINT_ERROR1("[IIC]%b", TRACE_BINARY(len, rx_data));
        }
    }
}

