/**
*********************************************************************************************************
*               Copyright(c) 2018, Realtek Semiconductor Corporation. All rights reserved.
**********************************************************************************************************
* @file     main.c
* @brief    This file provides demo code of gpio output mode.
            Control LED flashing.
* @details
* @author   yuan
* @date     2018-12-07
* @version  v1.0
*********************************************************************************************************
*/

/* Includes ------------------------------------------------------------------*/
#include "rtl876x_spi.h"
#include "rtl876x_pinmux.h"
#include "rtl876x_rcc.h"
#include "rtl876x_nvic.h"
#include "trace.h"
/* Defines ------------------------------------------------------------------*/
/* SPI1 MASTER pin define*/
#define SPI_MASTER_SCK_PIN               P2_4
#define SPI_MASTER_MOSI_PIN              P2_5
#define SPI_MASTER_MISO_PIN              P2_6
#define SPI_MASTER_CS_PIN                P2_7

/* SPI0 SLAVE pin define*/
#define SPI_SLAVE_SCK_PIN                P3_0
#define SPI_SLAVE_MOSI_PIN               P3_1
#define SPI_SLAVE_MISO_PIN               P3_2
#define SPI_SLAVE_CS_PIN                 P3_3

/* SPI1 MASTER define*/
#define SPI_MASTER                      SPI1
#define SPI_CLK_MASTER                  SPI1_CLK_MASTER
#define SPI_MO_MASTER                   SPI1_MO_MASTER
#define SPI_MI_MASTER                   SPI1_MI_MASTER
#define SPI_SS_N_0_MASTER               SPI1_SS_N_0_MASTER
#define SPI_IRQn_MASTER                 SPI1_IRQn
#define SPI_Handler_MASTER              SPI1_Handler
#define APBPeriph_SPI_MASTER            APBPeriph_SPI1
#define APBPeriph_SPI_CLOCK_MASTER      APBPeriph_SPI1_CLOCK

/* SPI0 SALVE define*/
#define SPI_SLAVE                       SPI0
#define SPI_CLK_SLAVE                   SPI0_CLK_SLAVE
#define SPI_MO_SLAVE                    SPI0_SI_SLAVE
#define SPI_MI_SLAVE                    SPI0_SO_SLAVE
#define SPI_SS_N_0_SLAVE                SPI0_SS_N_0_SLAVE
#define SPI_IRQn_SLAVE                  SPI0_IRQn
#define SPI_Handler_SLAVE               SPI0_Handler
#define APBPeriph_SPI_SLAVE             APBPeriph_SPI0
#define APBPeriph_SPI_CLOCK_SLAVE       APBPeriph_SPI0_CLOCK

#define SEND_LENGTH     20
uint8_t master_tx_buf[SEND_LENGTH];
uint8_t master_rx_buf[SEND_LENGTH];
uint8_t slave_tx_buf[SEND_LENGTH];
uint8_t slave_rx_buf[SEND_LENGTH];

/**
  * @brief  Initialization of spi master pinmux settings and pad settings.
  * @param  No parameter.
  * @return void
*/
void board_spi_master_init(void)
{
    Pad_Config(SPI_MASTER_SCK_PIN, PAD_PINMUX_MODE, PAD_IS_PWRON, PAD_PULL_UP, PAD_OUT_ENABLE,
               PAD_OUT_HIGH);
    Pad_Config(SPI_MASTER_MOSI_PIN, PAD_PINMUX_MODE, PAD_IS_PWRON, PAD_PULL_UP, PAD_OUT_ENABLE,
               PAD_OUT_HIGH);
    Pad_Config(SPI_MASTER_MISO_PIN, PAD_PINMUX_MODE, PAD_IS_PWRON, PAD_PULL_UP, PAD_OUT_ENABLE,
               PAD_OUT_HIGH);
    Pad_Config(SPI_MASTER_CS_PIN, PAD_PINMUX_MODE, PAD_IS_PWRON, PAD_PULL_UP, PAD_OUT_ENABLE,
               PAD_OUT_HIGH);

    Pinmux_Deinit(SPI_MASTER_SCK_PIN);
    Pinmux_Deinit(SPI_MASTER_MOSI_PIN);
    Pinmux_Deinit(SPI_MASTER_MISO_PIN);
    Pinmux_Deinit(SPI_MASTER_CS_PIN);

    Pinmux_Config(SPI_MASTER_SCK_PIN, SPI1_CLK_MASTER);
    Pinmux_Config(SPI_MASTER_MOSI_PIN, SPI1_MO_MASTER);
    Pinmux_Config(SPI_MASTER_MISO_PIN, SPI1_MI_MASTER);
    Pinmux_Config(SPI_MASTER_CS_PIN, SPI1_SS_N_0_MASTER);
}

/**
  * @brief  Initialization of spi slave pinmux settings and pad settings.
  * @param  No parameter.
  * @return void
*/
void board_spi_slave_init(void)
{
    Pad_Config(SPI_SLAVE_SCK_PIN, PAD_PINMUX_MODE, PAD_IS_PWRON, PAD_PULL_UP, PAD_OUT_ENABLE,
               PAD_OUT_HIGH);
    Pad_Config(SPI_SLAVE_MOSI_PIN, PAD_PINMUX_MODE, PAD_IS_PWRON, PAD_PULL_UP, PAD_OUT_ENABLE,
               PAD_OUT_HIGH);
    Pad_Config(SPI_SLAVE_MISO_PIN, PAD_PINMUX_MODE, PAD_IS_PWRON, PAD_PULL_UP, PAD_OUT_ENABLE,
               PAD_OUT_HIGH);
    Pad_Config(SPI_SLAVE_CS_PIN, PAD_PINMUX_MODE, PAD_IS_PWRON, PAD_PULL_UP, PAD_OUT_ENABLE,
               PAD_OUT_HIGH);

    /* Must deinit P4_0~P4_3 before use SPI SLAVE!!! */
    Pinmux_Deinit(P4_0);
    Pinmux_Deinit(P4_1);
    Pinmux_Deinit(P4_2);
    Pinmux_Deinit(P4_3);

    Pinmux_Deinit(SPI_SLAVE_SCK_PIN);
    Pinmux_Deinit(SPI_SLAVE_MOSI_PIN);
    Pinmux_Deinit(SPI_SLAVE_MISO_PIN);
    Pinmux_Deinit(SPI_SLAVE_CS_PIN);

    Pinmux_Config(SPI_SLAVE_SCK_PIN, SPI0_CLK_SLAVE);
    Pinmux_Config(SPI_SLAVE_MOSI_PIN, SPI0_SI_SLAVE);
    Pinmux_Config(SPI_SLAVE_MISO_PIN, SPI0_SO_SLAVE);
    Pinmux_Config(SPI_SLAVE_CS_PIN, SPI0_SS_N_0_SLAVE);
}

/**
  * @brief  Initialize spi master peripheral.
  * @param  No parameter.
  * @return void
  */
void driver_spi_master_init(void)
{
    RCC_PeriphClockCmd(APBPeriph_SPI_MASTER, APBPeriph_SPI_CLOCK_MASTER, ENABLE);

    SPI_InitTypeDef  SPI_InitStruct;
    SPI_StructInit(&SPI_InitStruct);

    SPI_InitStruct.SPI_Direction   = SPI_Direction_FullDuplex;
    SPI_InitStruct.SPI_Mode        = SPI_Mode_Master;
    SPI_InitStruct.SPI_DataSize    = SPI_DataSize_8b;
    SPI_InitStruct.SPI_CPOL        = SPI_CPOL_High;
    SPI_InitStruct.SPI_CPHA        = SPI_CPHA_2Edge;
    SPI_InitStruct.SPI_BaudRatePrescaler  = 100;
    /* SPI_Direction_EEPROM mode read data lenth. */
    SPI_InitStruct.SPI_RxThresholdLevel  = 1 - 1;/* Flash id lenth = 3*/
    SPI_InitStruct.SPI_NDF               = 1 - 1;/* Flash id lenth = 3*/
    /* cause SPI_INT_RXF interrupt if data length in receive FIFO  >= SPI_RxThresholdLevel + 1*/
    SPI_InitStruct.SPI_FrameFormat = SPI_Frame_Motorola;

    SPI_Init(SPI_MASTER, &SPI_InitStruct);
    SPI_Cmd(SPI_MASTER, ENABLE);

    SPI_INTConfig(SPI_MASTER, SPI_INT_RXF, ENABLE);

    NVIC_InitTypeDef NVIC_InitStruct;
    NVIC_InitStruct.NVIC_IRQChannel = SPI_IRQn_MASTER;
    NVIC_InitStruct.NVIC_IRQChannelPriority = 3;
    NVIC_InitStruct.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&NVIC_InitStruct);

    for (uint32_t i = 0; i < SEND_LENGTH; i++)
    {
        master_tx_buf[i] = 0x1 + i;
    }
    SPI_SendBuffer(SPI_MASTER, master_tx_buf, SEND_LENGTH);
}

/**
  * @brief  Initialize spi slave peripheral.
  * @param  No parameter.
  * @return void
  */
void driver_spi_slave_init(void)
{
    RCC_PeriphClockCmd(APBPeriph_SPI_SLAVE, APBPeriph_SPI_CLOCK_SLAVE, ENABLE);

    SPI_InitTypeDef  SPI_InitStruct;
    SPI_StructInit(&SPI_InitStruct);

    SPI_InitStruct.SPI_Direction   = SPI_Direction_FullDuplex;
    SPI_InitStruct.SPI_Mode        = SPI_Mode_Slave;
    SPI_InitStruct.SPI_DataSize    = SPI_DataSize_8b;
    SPI_InitStruct.SPI_CPOL        = SPI_CPOL_High;
    SPI_InitStruct.SPI_CPHA        = SPI_CPHA_2Edge;
    /* SPI_Direction_EEPROM mode read data lenth. */
    SPI_InitStruct.SPI_RxThresholdLevel  = SEND_LENGTH - 1;/* Flash id lenth = 3*/
    /* cause SPI_INT_RXF interrupt if data length in receive FIFO  >= SPI_RxThresholdLevel + 1*/
    SPI_InitStruct.SPI_FrameFormat = SPI_Frame_Motorola;

    SPI_Init(SPI_SLAVE, &SPI_InitStruct);
    SPI_Cmd(SPI_SLAVE, ENABLE);

    SPI_INTConfig(SPI_SLAVE, SPI_INT_RXF, ENABLE);

    /* Config SPI interrupt */
    NVIC_InitTypeDef NVIC_InitStruct;
    NVIC_InitStruct.NVIC_IRQChannel = SPI_IRQn_SLAVE;
    NVIC_InitStruct.NVIC_IRQChannelPriority = 3;
    NVIC_InitStruct.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&NVIC_InitStruct);

    for (uint32_t i = 0; i < SEND_LENGTH; i++)
    {
        slave_tx_buf[i] = 0x10 + i;
    }
    SPI_SendBuffer(SPI_SLAVE, slave_tx_buf, SEND_LENGTH);
}


/**
  * @brief  Demo code of operation about spi.
  * @param  No parameter.
  * @return void
  */
void spi_demo(void)
{
    DBG_DIRECT("spi slave demo");
    /* Configure pad and pinmux firstly! */
    board_spi_slave_init();
    board_spi_master_init();

    /* Initialize spi peripheral */
    driver_spi_slave_init();
    driver_spi_master_init();
}

/**
  * @brief    Entry of app code
  * @return   int(To avoid compile warning)
  */
int main(void)
{
    __enable_irq();
    spi_demo();

    while (1) {;}
}

void SPI_Handler_MASTER(void)
{
    DBG_DIRECT("Enter SPI MASTER Handler");
    if (SPI_GetINTStatus(SPI_MASTER, SPI_INT_RXF))
    {
        SPI_INTConfig(SPI_MASTER, SPI_INT_RXF, DISABLE);
        SPI_ClearINTPendingBit(SPI_MASTER, SPI_INT_RXF);
        uint32_t master_rx_len = SPI_GetRxFIFOLen(SPI_MASTER);
        DBG_DIRECT("SPI MASTER receieves %d data:", master_rx_len);
        for (uint32_t i = 0; i < master_rx_len; i++)
        {
            master_rx_buf[i] = SPI_ReceiveData(SPI_MASTER);
            DBG_DIRECT("master_rx_buf[%d] = 0x%x, slave_tx_buf[%d] = 0x%x", i, master_rx_buf[i], i,
                       slave_tx_buf[i]);
        }
        SPI_INTConfig(SPI_MASTER, SPI_INT_RXF, ENABLE);
    }
}

void SPI_Handler_SLAVE(void)
{
    DBG_DIRECT("Enter SPI SLAVE Handler");
    if (SPI_GetINTStatus(SPI_SLAVE, SPI_INT_RXF))
    {
        SPI_INTConfig(SPI_SLAVE, SPI_INT_RXF, DISABLE);
        SPI_ClearINTPendingBit(SPI_SLAVE, SPI_INT_RXF);
        uint32_t slave_rx_len = SPI_GetRxFIFOLen(SPI_SLAVE);
        DBG_DIRECT("SPI SLAVE receieves %d data:", slave_rx_len);
        for (uint32_t i = 0; i < slave_rx_len; i++)
        {
            slave_rx_buf[i] = SPI_ReceiveData(SPI_SLAVE);
            DBG_DIRECT("slave_rx_buf[%d] = 0x%x, master_tx_buf[%d] = 0x%x", i, slave_rx_buf[i], i,
                       master_tx_buf[i]);
        }
        SPI_INTConfig(SPI_SLAVE, SPI_INT_RXF, ENABLE);
    }

}
/******************* (C) COPYRIGHT 2018 Realtek Semiconductor Corporation *****END OF FILE****/
