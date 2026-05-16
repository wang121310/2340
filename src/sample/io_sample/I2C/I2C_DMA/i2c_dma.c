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
#include "rtl876x_gdma.h"
#include "rtl876x_rcc.h"
#include "trace.h"
//#include "core_cmFunc.h"
#include "rtl876x_nvic.h"
#include "rtl876x_pinmux.h"

#define I2C0_GDMA_TX_CHANNEL_NUM               2
#define I2C0_GDMA_TX_Channel                   GDMA_Channel2
#define I2C0_GDMA_TX_Channel_IRQn              GDMA0_Channel2_IRQn
#define I2C0_GDMA_TX_Channel_Handler           GDMA0_Channel2_Handler

#define I2C0_GDMA_RX_CHANNEL_NUM               1
#define I2C0_GDMA_RX_Channel                   GDMA_Channel1
#define I2C0_GDMA_RX_Channel_IRQn              GDMA0_Channel1_IRQn
#define I2C0_GDMA_RX_Channel_Handler           GDMA0_Channel1_Handler

#define GDMA_TRANSFER_SIZE                       12
#define TX_DATALEN                                                       12

/* Globals ------------------------------------------------------------------*/
uint16_t    GDMA_I2C_Send_Buf[GDMA_TRANSFER_SIZE];
uint8_t     GDMA_I2C_Recv_Buf[GDMA_TRANSFER_SIZE];
uint16_t    I2C_SendBuf[100];
uint8_t     rx_data[TX_DATALEN] = {0};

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

/**
  * @brief  Initialize i2c peripheral.
  * @param  No parameter.
  * @return void
  */
void gdma_i2c0_rx_init(void);
void gdma_i2c0_tx_init(void);
void i2c0_send_read_cmd(void);
void driver_i2c_init(void)
{
    /* Enable I2C clock */
    RCC_PeriphClockCmd(APBPeriph_I2C0, APBPeriph_I2C0_CLOCK, ENABLE);
    I2C_InitTypeDef  I2C_InitStruct;
    I2C_StructInit(&I2C_InitStruct);

    I2C_InitStruct.I2C_ClockSpeed   = 100000;
    I2C_InitStruct.I2C_AddressMode  = I2C_AddressMode_7BIT;
    I2C_InitStruct.I2C_SlaveAddress = 0x50;
    I2C_InitStruct.I2C_Ack          = I2C_Ack_Enable;

    I2C_InitStruct.I2C_DeviveMode   = I2C_DeviveMode_Master;
    I2C_InitStruct.I2C_RxDmaEn      = ENABLE;
    I2C_InitStruct.I2C_TxDmaEn      = ENABLE;
    I2C_InitStruct.I2C_RxWaterlevel = 3;
    I2C_InitStruct.I2C_TxWaterlevel = 23;

    I2C_Init(I2C0, &I2C_InitStruct);
    I2C_Cmd(I2C0, ENABLE);

    gdma_i2c0_rx_init();
    gdma_i2c0_tx_init();
    i2c0_send_read_cmd();
}

/**
  * @brief  Initialize gdma peripheral.
  * @param  No parameter.
  * @return void
*/
void gdma_i2c0_rx_init(void)
{
    /* Initialize data buffer */
    for (uint32_t i = 0; i < GDMA_TRANSFER_SIZE; i++)
    {
        GDMA_I2C_Recv_Buf[i] = 0;
    }

    RCC_PeriphClockCmd(APBPeriph_GDMA, APBPeriph_GDMA_CLOCK, ENABLE);
    GDMA_InitTypeDef GDMA_InitStruct;
    GDMA_StructInit(&GDMA_InitStruct);

    GDMA_InitStruct.GDMA_ChannelNum                 = I2C0_GDMA_RX_CHANNEL_NUM;
    GDMA_InitStruct.GDMA_DIR                        = GDMA_DIR_PeripheralToMemory;
    GDMA_InitStruct.GDMA_BufferSize                 = GDMA_TRANSFER_SIZE;
    GDMA_InitStruct.GDMA_SourceInc                  = DMA_SourceInc_Fix;
    GDMA_InitStruct.GDMA_DestinationInc             = DMA_DestinationInc_Inc;
    GDMA_InitStruct.GDMA_SourceDataSize             = GDMA_DataSize_Byte;
    GDMA_InitStruct.GDMA_DestinationDataSize    = GDMA_DataSize_Byte;
    GDMA_InitStruct.GDMA_SourceMsize            = GDMA_Msize_4;
    GDMA_InitStruct.GDMA_DestinationMsize       = GDMA_Msize_4;
    GDMA_InitStruct.GDMA_SourceAddr             = (uint32_t)(&(I2C0->IC_DATA_CMD));
    GDMA_InitStruct.GDMA_DestinationAddr        = (uint32_t)GDMA_I2C_Recv_Buf;
    GDMA_InitStruct.GDMA_SourceHandshake        = GDMA_Handshake_I2C0_RX;

    GDMA_Init(I2C0_GDMA_RX_Channel, &GDMA_InitStruct);
    GDMA_INTConfig(I2C0_GDMA_RX_CHANNEL_NUM, GDMA_INT_Transfer, ENABLE);

    /* GDMA irq config */
    NVIC_InitTypeDef NVIC_InitStruct;
    NVIC_InitStruct.NVIC_IRQChannel             = I2C0_GDMA_RX_Channel_IRQn;
    NVIC_InitStruct.NVIC_IRQChannelCmd          = (FunctionalState)ENABLE;
    NVIC_InitStruct.NVIC_IRQChannelPriority     = 3;
    NVIC_Init(&NVIC_InitStruct);
}

void gdma_i2c0_tx_init(void)
{
    /* Initialize data buffer */
    for (uint32_t i = 0; i < 12; i++)
    {
        GDMA_I2C_Send_Buf[i] = 0;
    }

    RCC_PeriphClockCmd(APBPeriph_GDMA, APBPeriph_GDMA_CLOCK, ENABLE);
    GDMA_InitTypeDef GDMA_InitStruct;
    GDMA_StructInit(&GDMA_InitStruct);

    GDMA_InitStruct.GDMA_ChannelNum                 = I2C0_GDMA_TX_CHANNEL_NUM;
    GDMA_InitStruct.GDMA_DIR                        =
        GDMA_DIR_MemoryToPeripheral;//GDMA_DIR_PeripheralToMemory
    GDMA_InitStruct.GDMA_BufferSize                 = GDMA_TRANSFER_SIZE + TX_DATALEN;
    GDMA_InitStruct.GDMA_SourceInc                  = DMA_SourceInc_Inc;
    GDMA_InitStruct.GDMA_DestinationInc             = DMA_DestinationInc_Fix;
    GDMA_InitStruct.GDMA_SourceDataSize             = GDMA_DataSize_HalfWord;
    GDMA_InitStruct.GDMA_DestinationDataSize    = GDMA_DataSize_HalfWord;
    GDMA_InitStruct.GDMA_SourceMsize            = GDMA_Msize_1;
    GDMA_InitStruct.GDMA_DestinationMsize       = GDMA_Msize_1;
    GDMA_InitStruct.GDMA_SourceAddr             = (uint32_t)I2C_SendBuf;
    GDMA_InitStruct.GDMA_DestinationAddr        = (uint32_t)(&(I2C0->IC_DATA_CMD));
    GDMA_InitStruct.GDMA_DestHandshake          = GDMA_Handshake_I2C0_TX;

    GDMA_Init(I2C0_GDMA_TX_Channel, &GDMA_InitStruct);
    GDMA_INTConfig(I2C0_GDMA_TX_CHANNEL_NUM, GDMA_INT_Transfer, ENABLE);

    /* GDMA irq config */
    NVIC_InitTypeDef NVIC_InitStruct;
    NVIC_InitStruct.NVIC_IRQChannel             = I2C0_GDMA_TX_Channel_IRQn;
    NVIC_InitStruct.NVIC_IRQChannelCmd          = (FunctionalState)ENABLE;
    NVIC_InitStruct.NVIC_IRQChannelPriority     = 3;
    NVIC_Init(&NVIC_InitStruct);
}

void i2c0_send_read_cmd(void)
{
    uint32_t cnt = 0;
    for (cnt = 0; cnt < TX_DATALEN; cnt++)
    {
        I2C_SendBuf[cnt] = cnt;
    }
    /* Send read command */
    for (cnt = TX_DATALEN; cnt < GDMA_TRANSFER_SIZE + TX_DATALEN; cnt++)
    {
        if (cnt >= GDMA_TRANSFER_SIZE + TX_DATALEN - 1)
        {
            /* generate stop singal */
            I2C_SendBuf[cnt] = (0x0003 << 8);
        }
        else
        {
            I2C_SendBuf[cnt] = (0x0001 << 8);
        }
    }

    /* Start write and read */
    GDMA_Cmd(I2C0_GDMA_TX_CHANNEL_NUM, ENABLE);
    GDMA_Cmd(I2C0_GDMA_RX_CHANNEL_NUM, ENABLE);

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
  * @brief  GDMA TX channel interrupt handler function.
  * @param  No parameter.
  * @return void
*/
void I2C0_GDMA_TX_Channel_Handler(void)
{
    APP_PRINT_ERROR0("I2C0_GDMA_TX_Channel_Handler!");
    GDMA_ClearINTPendingBit(I2C0_GDMA_TX_CHANNEL_NUM, GDMA_INT_Transfer);
    GDMA_Cmd(I2C0_GDMA_TX_CHANNEL_NUM, DISABLE);

    //Add user code here

    /* reset TX GDMA param */
    gdma_i2c0_tx_init();
}

/**
  * @brief  GDMA RX channel interrupt handler function.
  * @param  No parameter.
  * @return void
*/
void I2C0_GDMA_RX_Channel_Handler(void)
{
    APP_PRINT_ERROR0("I2C0_GDMA_RX_Channel_Handler!");
    GDMA_ClearINTPendingBit(I2C0_GDMA_RX_CHANNEL_NUM, GDMA_INT_Transfer);
    GDMA_Cmd(I2C0_GDMA_RX_CHANNEL_NUM, DISABLE);

    APP_PRINT_ERROR1("[IIC]%b", TRACE_BINARY(12, GDMA_I2C_Recv_Buf));

    //Add user code here


    /* reset RX GDMA param */
    gdma_i2c0_rx_init();
    //i2c0_send_read_cmd();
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
