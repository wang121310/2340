/**
*********************************************************************************************************
*               Copyright(c) 2018, Realtek Semiconductor Corporation. All rights reserved.
**********************************************************************************************************
* @file     main.c
* @brief    uart demo polling tx and rx.
* @details
* @author   yuan
* @date     2018-06-28
* @version  v0.1
*********************************************************************************************************
*/

/* Includes ------------------------------------------------------------------*/
#include <string.h>
#include "rtl876x_nvic.h"
#include "rtl876x_pinmux.h"
#include "rtl876x_rcc.h"
#include "rtl876x_uart.h"
#include "trace.h"

/* Defines ------------------------------------------------------------------*/
#define UART_TX_PIN                P4_0
#define UART_RX_PIN                P4_1


/** @brief  These three parameters set the baud rate calibration parameters of UART.
*           Note that these parameters are for data length 8 bits (clock source 40MHz only).
    baudrate    |   div     |   ovsr    |   ovsr_adj
--------------------------------------------------------
    1200Hz      |   0xC35   |   0x5     |   0x16D
    4800Hz      |   0x682   |   0x0     |   0x0
    7200Hz      |   0x457   |   0x0     |   0x0
    9600Hz      |   0x341   |   0x0     |   0x0
    14400Hz     |   0xFA    |   0x6     |   0x10
    19200Hz     |   0x120   |   0x2     |   0x3
    28800Hz     |   0xC0    |   0x2     |   0x3
    38400Hz     |   0x90    |   0x2     |   0x3
    57600Hz     |   0x60    |   0x2     |   0x3
    76800Hz     |   0x48    |   0x2     |   0x3
    115200Hz    |   0x30    |   0x2     |   0x3
    230400Hz    |   0x18    |   0x2     |   0x3
    460800Hz    |   0xC     |   0x2     |   0x3
    500000Hz    |   0x8     |   0x5     |   0x0
    921600Hz    |   0x6     |   0x2     |   0x3
    1000000Hz   |   0x8     |   0x0     |   0x0
    1382400Hz   |   0x2     |   0x9     |   0xAA
    1444400Hz   |   0x2     |   0x8     |   0x1F7
    1500000Hz   |   0x2     |   0x8     |   0x292
    1843200Hz   |   0x2     |   0x5     |   0x1F7
    2000000Hz   |   0x4     |   0x0     |   0x0
    3000000Hz   |   0x1     |   0x8     |   0x292
    4000000Hz   |   0x1     |   0x5     |   0x0
-----------------------------------------------------
*/ /* End of UART_BaudRate_Table */

/* Globals ------------------------------------------------------------------*/
typedef struct
{
    uint16_t div;
    uint16_t ovsr;
    uint16_t ovsr_adj;
} UART_BaudRate_TypeDef;


const UART_BaudRate_TypeDef BaudRate_Table[10] =
{
    {0x341, 0x0, 0x0},   // BAUD_RATE_9600
    {0x120, 0x2, 0x3},   // BAUD_RATE_19200
    {0x90,  0x2, 0x3},   // BAUD_RATE_38400
    {0x30,  0x2, 0x3},   // BAUD_RATE_115200
    {0x18,  0x2, 0x3},   // BAUD_RATE_230400
    {0xC,   0x2, 0x3},   // BAUD_RATE_460800
    {0x6,   0x2, 0x3},   // BAUD_RATE_921600
    {0x4,   0x0, 0x0},   // BAUD_RATE_2000000
    {0x1,   0x8, 0x292}, // BAUD_RATE_3000000
    {0x1,   0x5, 0x0},   // BAUD_RATE_4000000
};


uint8_t String_Buf[100];

/**
  * @brief  Initialization of pinmux settings and pad settings.
  * @param  No parameter.
  * @return void
*/
void board_uart_init(void)
{
    Pad_Config(UART_TX_PIN, PAD_PINMUX_MODE, PAD_IS_PWRON, PAD_PULL_UP, PAD_OUT_DISABLE, PAD_OUT_HIGH);
    Pad_Config(UART_RX_PIN, PAD_PINMUX_MODE, PAD_IS_PWRON, PAD_PULL_UP, PAD_OUT_DISABLE, PAD_OUT_HIGH);

    Pinmux_Config(UART_TX_PIN, UART0_TX);
    Pinmux_Config(UART_RX_PIN, UART0_RX);

}

/**
  * @brief  Initialize uart peripheral.
  * @param  No parameter.
  * @return void
*/
void driver_uart_init(void)
{
    UART_DeInit(UART);

    RCC_PeriphClockCmd(APBPeriph_UART0, APBPeriph_UART0_CLOCK, ENABLE);

    /* uart init */
    UART_InitTypeDef UART_InitStruct;
    UART_StructInit(&UART_InitStruct);

    /* Config uart baudrate */
    UART_InitStruct.div            = BaudRate_Table[BAUD_RATE_115200].div;
    UART_InitStruct.ovsr           = BaudRate_Table[BAUD_RATE_115200].ovsr;
    UART_InitStruct.ovsr_adj       = BaudRate_Table[BAUD_RATE_115200].ovsr_adj;

    UART_InitStruct.parity         = UART_PARITY_NO_PARTY;
    UART_InitStruct.stopBits       = UART_STOP_BITS_1;
    UART_InitStruct.wordLen        = UART_WROD_LENGTH_8BIT;
    UART_InitStruct.rxTriggerLevel = 16;                      //1~29
    UART_InitStruct.idle_time      = UART_RX_IDLE_2BYTE;      //idle interrupt wait time

    UART_Init(UART, &UART_InitStruct);
}

/**
  * @brief  UARt send data continuous.
  * @param  No parameter.
  * @return void
*/
void uart_senddata_continuous(UART_TypeDef *UARTx, const uint8_t *pSend_Buf, uint16_t vCount)
{
    uint8_t count;

    while (vCount / UART_TX_FIFO_SIZE > 0)
    {
        while (UART_GetFlagState(UARTx, UART_FLAG_THR_EMPTY) == 0);
        for (count = UART_TX_FIFO_SIZE; count > 0; count--)
        {
            UARTx->RB_THR = *pSend_Buf++;
        }
        vCount -= UART_TX_FIFO_SIZE;
    }

    while (UART_GetFlagState(UARTx, UART_FLAG_THR_EMPTY) == 0);
    while (vCount--)
    {
        UARTx->RB_THR = *pSend_Buf++;
    }
}

/**
  * @brief  Demo code of uart.
  * @param  No parameter.
  * @return void
*/
void uart_demo(void)
{
    uint16_t demo_str_len = 0;
    uint8_t rx_byte = 0;

    board_uart_init();
    driver_uart_init();

    char *demo_str = "### Uart demo polling read uart data ###\r\n";
    demo_str_len = strlen(demo_str);
    memcpy(String_Buf, demo_str, demo_str_len);

    /* Send demo tips */
    uart_senddata_continuous(UART, String_Buf, demo_str_len);

    /* Loop rx and tx */
    while (1)
    {
        if (UART_GetFlagState(UART, UART_FLAG_RX_DATA_RDY) == SET)
        {
            rx_byte = UART_ReceiveByte(UART);
            UART_SendByte(UART, rx_byte);
        }
    }
}

/**
  * @brief    Entry of app code
  * @return   int (To avoid compile warning)
  */
int main(void)
{
    uart_demo();

    while (1)
    {
        __NOP();
        __NOP();
        __NOP();
        __NOP();
        __NOP();
        __NOP();

    }
}

/******************* (C) COPYRIGHT 2018 Realtek Semiconductor Corporation *****END OF FILE****/
