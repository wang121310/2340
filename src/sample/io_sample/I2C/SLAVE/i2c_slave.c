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
#include "trace.h"

#define SLAVE_DMA           1       //set 0 if use I2C interrupt mode.

#define I2C_GDMA_RX_Channel_NUM                             2
#define I2C_GDMA_RX_Channel                   GDMA_Channel2
#define I2C_GDMA_RX_Channel_IRQn              GDMA0_Channel2_IRQn
#define I2C_GDMA_RX_Channel_Handler           GDMA0_Channel2_Handler

#define I2C_GDMA_TX_Channel_NUM               0
#define I2C_GDMA_TX_Channel                   GDMA_Channel0
#define I2C_GDMA_TX_Channel_IRQn              GDMA0_Channel0_IRQn
#define I2C_GDMA_TX_Channel_Handler           GDMA0_Channel0_Handler

#define I2C0_SCL_PIN        P4_0
#define I2C0_SDA_PIN        P4_1

#define GDMA_TRANSFER_SIZE  128

/* Globals ------------------------------------------------------------------*/
uint8_t     rx_data[100] = {0};

#if SLAVE_DMA
uint8_t     allow_tx_flag = false;
uint8_t     GDMA_I2C_Recv_Buf[GDMA_TRANSFER_SIZE];
uint16_t    GDMA_I2C_Send_Buf[GDMA_TRANSFER_SIZE];
void driver_gdma_tx_init(void);
void driver_gdma_rx_init(void);
#endif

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
void driver_i2c_init(void)
{
    /* Enable I2C clock */
    RCC_PeriphClockCmd(APBPeriph_I2C0, APBPeriph_I2C0_CLOCK, ENABLE);
    I2C_InitTypeDef  I2C_InitStruct;
    I2C_StructInit(&I2C_InitStruct);

    I2C_InitStruct.I2C_ClockSpeed           = 100000;
    I2C_InitStruct.I2C_DeviveMode           = I2C_DeviveMode_Slave;
    I2C_InitStruct.I2C_AddressMode          = I2C_AddressMode_7BIT;
    I2C_InitStruct.I2C_SlaveAddress         = 0x50;
    I2C_InitStruct.I2C_Ack                          = I2C_Ack_Enable;

#if SLAVE_DMA
    I2C_InitStruct.I2C_RxDmaEn                  = ENABLE;
    I2C_InitStruct.I2C_TxDmaEn                  =   ENABLE;
    I2C_InitStruct.I2C_RxWaterlevel         = 3;
    I2C_InitStruct.I2C_TxWaterlevel         =   20;
    I2C_Init(I2C0, &I2C_InitStruct);

    I2C_Cmd(I2C0, ENABLE);
    driver_gdma_tx_init();
    driver_gdma_rx_init();

#else   //SLAVE_INTERRUPT
    I2C_InitStruct.I2C_TxThresholdLevel = 12;
    I2C_Init(I2C0, &I2C_InitStruct);
    I2C_INTConfig(I2C0, I2C_INT_RD_REQ | I2C_INT_STOP_DET | I2C_INT_RX_FULL, ENABLE);

    NVIC_InitTypeDef NVIC_InitStruct;
    NVIC_InitStruct.NVIC_IRQChannel = I2C0_IRQn;
    NVIC_InitStruct.NVIC_IRQChannelPriority = 3;
    NVIC_InitStruct.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&NVIC_InitStruct);

    I2C_Cmd(I2C0, ENABLE);

#endif
}

#if SLAVE_DMA
/**
  * @brief  Initialize gdma tx peripheral.
  * @param  No parameter.
  * @return void
  */
void driver_gdma_tx_init(void)
{
    /* Initialize data buffer */
    for (uint32_t i = 0; i < 12; i++)
    {
        GDMA_I2C_Send_Buf[i] = i + 3 ;
    }

    RCC_PeriphClockCmd(APBPeriph_GDMA, APBPeriph_GDMA_CLOCK, ENABLE);
    GDMA_InitTypeDef GDMA_InitStruct;
    GDMA_StructInit(&GDMA_InitStruct);

    GDMA_InitStruct.GDMA_ChannelNum                 = I2C_GDMA_TX_Channel_NUM;
    GDMA_InitStruct.GDMA_DIR                        = GDMA_DIR_MemoryToPeripheral;
    GDMA_InitStruct.GDMA_BufferSize                 = 12;
    GDMA_InitStruct.GDMA_SourceInc                  = DMA_SourceInc_Inc;
    GDMA_InitStruct.GDMA_DestinationInc             = DMA_DestinationInc_Fix;
    GDMA_InitStruct.GDMA_SourceDataSize             = GDMA_DataSize_HalfWord;
    GDMA_InitStruct.GDMA_DestinationDataSize    = GDMA_DataSize_HalfWord;
    GDMA_InitStruct.GDMA_SourceMsize            = GDMA_Msize_1;
    GDMA_InitStruct.GDMA_DestinationMsize       = GDMA_Msize_1;
    GDMA_InitStruct.GDMA_SourceAddr             = (uint32_t)GDMA_I2C_Send_Buf;
    GDMA_InitStruct.GDMA_DestinationAddr        = (uint32_t)(&(I2C0->IC_DATA_CMD));
    GDMA_InitStruct.GDMA_DestHandshake              = GDMA_Handshake_I2C0_TX;

    GDMA_Init(I2C_GDMA_TX_Channel, &GDMA_InitStruct);
    GDMA_INTConfig(I2C_GDMA_TX_Channel_NUM, GDMA_INT_Transfer, ENABLE);

    /* GDMA irq config */
    NVIC_InitTypeDef NVIC_InitStruct;
    NVIC_InitStruct.NVIC_IRQChannel             = I2C_GDMA_TX_Channel_IRQn;
    NVIC_InitStruct.NVIC_IRQChannelCmd          = (FunctionalState)ENABLE;
    NVIC_InitStruct.NVIC_IRQChannelPriority     = 3;
    NVIC_Init(&NVIC_InitStruct);

}

/**
  * @brief  Initialize gdma rx peripheral.
  * @param  No parameter.
  * @return void
  */
void driver_gdma_rx_init(void)
{
    /* Initialize data buffer */
    for (uint32_t i = 0; i < 10; i++)
    {
        GDMA_I2C_Recv_Buf[i] = 0;
    }

    RCC_PeriphClockCmd(APBPeriph_GDMA, APBPeriph_GDMA_CLOCK, ENABLE);
    GDMA_InitTypeDef GDMA_InitStruct;
    GDMA_StructInit(&GDMA_InitStruct);

    GDMA_InitStruct.GDMA_ChannelNum                 = I2C_GDMA_RX_Channel_NUM;
    GDMA_InitStruct.GDMA_DIR                        = GDMA_DIR_PeripheralToMemory;
    GDMA_InitStruct.GDMA_BufferSize                 = 12;
    GDMA_InitStruct.GDMA_SourceInc                  = DMA_SourceInc_Fix;
    GDMA_InitStruct.GDMA_DestinationInc             = DMA_DestinationInc_Inc;
    GDMA_InitStruct.GDMA_SourceDataSize             = GDMA_DataSize_Byte;
    GDMA_InitStruct.GDMA_DestinationDataSize    = GDMA_DataSize_Byte;
    GDMA_InitStruct.GDMA_SourceMsize            = GDMA_Msize_1;
    GDMA_InitStruct.GDMA_DestinationMsize       = GDMA_Msize_1;
    GDMA_InitStruct.GDMA_SourceAddr             = (uint32_t)(&(I2C0->IC_DATA_CMD));
    GDMA_InitStruct.GDMA_DestinationAddr        = (uint32_t)GDMA_I2C_Recv_Buf;
    GDMA_InitStruct.GDMA_SourceHandshake        = GDMA_Handshake_I2C0_RX;

    GDMA_Init(I2C_GDMA_RX_Channel, &GDMA_InitStruct);
    GDMA_INTConfig(I2C_GDMA_RX_Channel_NUM, GDMA_INT_Transfer, ENABLE);

    /* GDMA irq config */
    NVIC_InitTypeDef NVIC_InitStruct;
    NVIC_InitStruct.NVIC_IRQChannel             = I2C_GDMA_RX_Channel_IRQn;
    NVIC_InitStruct.NVIC_IRQChannelCmd          = (FunctionalState)ENABLE;
    NVIC_InitStruct.NVIC_IRQChannelPriority     = 3;
    NVIC_Init(&NVIC_InitStruct);

    GDMA_Cmd(I2C_GDMA_RX_Channel_NUM, ENABLE);

    if (allow_tx_flag == true)
    {
        GDMA_Cmd(I2C_GDMA_TX_Channel_NUM, ENABLE);
    }
    else
    {
        GDMA_Cmd(I2C_GDMA_TX_Channel_NUM, DISABLE);
    }
}

/**
  * @brief  GDMA0_Channel2_Handler
  * @param  No parameter.
  * @return void
  */
void I2C_GDMA_RX_Channel_Handler(void)
{
    APP_PRINT_ERROR0("I2C0_GDMA_RX_Channel_Handler!");
    GDMA_ClearINTPendingBit(I2C_GDMA_RX_Channel_NUM, GDMA_INT_Transfer);

    /* Init GDMA without DenInit() */
    uint32_t time_out = 0x1f;
    while ((RESET == GDMA_GetSuspendChannelStatus(I2C_GDMA_RX_Channel)) && time_out)
    {
        time_out--;
    }
    time_out = 0x0f;
    while ((RESET == GDMA_GetSuspendCmdStatus(I2C_GDMA_RX_Channel)) && time_out)
    {
        time_out--;
    }
    GDMA_Cmd(I2C_GDMA_RX_Channel_NUM, DISABLE);

    APP_PRINT_ERROR1("[IIC]%b", TRACE_BINARY(12, GDMA_I2C_Recv_Buf));
    //Add code here.

    allow_tx_flag = true;
    driver_gdma_rx_init();
}

/**
  * @brief  GDMA0_Channel0_Handler
  * @param  No parameter.
  * @return void
  */
void I2C_GDMA_TX_Channel_Handler(void)
{
    APP_PRINT_ERROR0("I2C0_GDMA_TX_Channel_Handler!");
    uint8_t status;
    status = GDMA_GetTransferINTStatus(I2C_GDMA_TX_Channel_NUM);
    switch (status)
    {
    case GDMA_INT_Transfer:
        {
            APP_PRINT_ERROR0("GDMA_INT_Transfer");
            /* Init GDMA without DenInit() */
            GDMA_ClearINTPendingBit(I2C_GDMA_TX_Channel_NUM, GDMA_INT_Transfer);
            uint32_t time_out = 0x1f;
            while ((RESET == GDMA_GetSuspendChannelStatus(I2C_GDMA_RX_Channel)) && time_out)
            {
                time_out--;
            }
            time_out = 0x0f;
            while ((RESET == GDMA_GetSuspendCmdStatus(I2C_GDMA_RX_Channel)) && time_out)
            {
                time_out--;
            }
            GDMA_Cmd(I2C_GDMA_TX_Channel_NUM, DISABLE);

            //add code here.

            allow_tx_flag = false;
            driver_gdma_tx_init();
            break;
        }
    default:
        {
            break;
        }
    }
}
#else
/**
  * @brief  receive data from I2Cx peripheral.
  * @param  I2Cx: where x can be 1 or 2 to select the I2C peripheral.
  * @param  pBuf: Buffer address which store data.
  * @param  len: receive data length.
  * @retval None.
  */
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
* @brief I2C interrupt handler function.
* @param   No parameter.
* @return  void
*/
void I2C0_Handler(void)
{
    APP_PRINT_INFO0("[IIC]I2C intr");

    if (I2C_GetINTStatus(I2C0, I2C_INT_RD_REQ) == SET)
    {
        APP_PRINT_ERROR0("Enter I2C0 interrupt I2C_INT_RD_REQ!");
        I2C_ClearINTPendingBit(I2C0, I2C_INT_RD_REQ);

        /* Slave mode request for send i2c data*/
        for (uint8_t i = 0; i < 12 ; i++)
        {

            I2C_SendCmd(I2C0, 0, i, I2C_STOP_DISABLE);
        }
    }
    if (I2C_GetINTStatus(I2C0, I2C_INT_RX_FULL) == SET)
    {
        APP_PRINT_INFO0("[IIC]I2C stop I2C_INT_RX_FULL");
        I2C_ClearINTPendingBit(I2C0, I2C_INT_STOP_DET);

        uint32_t len = I2C_GetRxFIFOLen(I2C0);
        if (len)
        {
            APP_PRINT_ERROR1("[IIC] receive data %d", len);
            DataTrans_I2C_ReceiveBuf(I2C0, rx_data, len);
            APP_PRINT_ERROR1("[IIC]%b", TRACE_BINARY(len, rx_data));
        }
    }

    if (I2C_GetINTStatus(I2C0, I2C_INT_STOP_DET) == SET)
    {
        APP_PRINT_INFO0("[IIC]I2C stop I2C_INT_STOP_DET");
        I2C_ClearINTPendingBit(I2C0, I2C_INT_STOP_DET);

        uint32_t len = I2C_GetRxFIFOLen(I2C0);
        if (len)
        {
            APP_PRINT_ERROR1("[IIC] receive data %d", len);
            DataTrans_I2C_ReceiveBuf(I2C0, rx_data, len);
            APP_PRINT_ERROR1("[IIC]%b", TRACE_BINARY(len, rx_data));
        }
    }
}
#endif

/**
  * @brief  Handle i2c data function.
  * @param  No parameter.
  * @return void
  */
void io_handle_i2c_msg(T_IO_MSG *io_i2c_msg)
{
//    io_i2c_handle_msg(io_i2c_msg);
}

