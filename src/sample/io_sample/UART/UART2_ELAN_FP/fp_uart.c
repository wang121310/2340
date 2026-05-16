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
#include "trace.h"
#include "app_task.h"
#include "os_mem.h"
#include "rtl876x_gpio.h"
#include "rtl876x_uart.h"

#include "fp_uart.h"
#include "board.h"

uint8_t touchstatus;
void driver_gpio_init(void)
{
    GPIO_InitTypeDef Gpio_Struct;
    GPIO_StructInit(&Gpio_Struct);

    Gpio_Struct.GPIO_Pin = GPIO_GetPin(TEST_PIN);
    Gpio_Struct.GPIO_Mode = GPIO_Mode_OUT;
    GPIO_Init(&Gpio_Struct);
    GPIO_SetBits(GPIO_GetPin(TEST_PIN));

    Gpio_Struct.GPIO_Pin = GPIO_GetPin(TOUCH_INT);
    Gpio_Struct.GPIO_Mode = GPIO_Mode_IN;
    Gpio_Struct.GPIO_ITCmd = ENABLE;
    Gpio_Struct.GPIO_ITTrigger = GPIO_INT_Trigger_EDGE;
    Gpio_Struct.GPIO_ITPolarity = GPIO_INT_POLARITY_ACTIVE_LOW;
    Gpio_Struct.GPIO_ITDebounce = GPIO_INT_DEBOUNCE_DISABLE;
    Gpio_Struct.GPIO_DebounceTime = 0;
    GPIO_Init(&Gpio_Struct);

    touchstatus = GPIO_ReadInputDataBit(GPIO_GetPin(TOUCH_INT));

    GPIO_MaskINTConfig(GPIO_GetPin(TOUCH_INT), DISABLE);
    GPIO_INTConfig(GPIO_GetPin(TOUCH_INT), ENABLE);

    NVIC_InitTypeDef NVIC_InitStruct;
    NVIC_InitStruct.NVIC_IRQChannel = TOUCH_IRQ;//P2_4
    NVIC_InitStruct.NVIC_IRQChannelPriority = 3;
    NVIC_InitStruct.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&NVIC_InitStruct);
}
#include "uart_cmd.h"
void driver_uart_init(void)
{
    RCC_PeriphClockCmd(APBPeriph_UART0, APBPeriph_UART0_CLOCK, ENABLE);
    RCC_PeriphClockCmd(APBPeriph_UART1, APBPeriph_UART1_CLOCK, ENABLE);
    /*  UART Init   */
    UART_InitTypeDef UART_InitStruct;
    UART_StructInit(&UART_InitStruct);
    UART_InitStruct.autoFlowCtrl = UART_AUTO_FLOW_CTRL_DIS;
    UART_InitStruct.rxTriggerLevel = UART_RX_FIFO_TRIGGER_LEVEL_8BYTE;

    UART_InitStruct.div = 20;
    UART_InitStruct.ovsr = 12;
    UART_InitStruct.ovsr_adj = 0x252;

    UART_Init(UART, &UART_InitStruct);

    UART_InitStruct.div = 55;
    UART_InitStruct.ovsr = 7;
    UART_InitStruct.ovsr_adj = 0x5AD;
    UART_Init(UART1, &UART_InitStruct);
    /*  enable line status interrupt and rx data avaliable interrupt    */
    UART_INTConfig(UART, UART_INT_RD_AVA | UART_INT_LINE_STS | UART_INT_IDLE,  ENABLE);
    UART_INTConfig(UART1, UART_INT_RD_AVA | UART_INT_LINE_STS | UART_INT_IDLE,  ENABLE);
    /*  Enable UART IRQ  */
    NVIC_InitTypeDef NVIC_InitStruct;
    NVIC_InitStruct.NVIC_IRQChannel = UART0_IRQn;
    NVIC_InitStruct.NVIC_IRQChannelPriority = 3;
    NVIC_InitStruct.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&NVIC_InitStruct);

    NVIC_InitStruct.NVIC_IRQChannel = UART1_IRQn;
    NVIC_Init(&NVIC_InitStruct);
    os_delay(30);
    uint8_t checksum;
    FP_CMD_Struct *pCmdStruct;
    pCmdStruct = (FP_CMD_Struct *)FP_CMD_BUF;
    pCmdStruct->header = 0xAA55;
    pCmdStruct->cmd = 0x92;
    pCmdStruct->request_len = 0x01;
    pCmdStruct->data_len = 0x00;
    checksum = calc_checksum(FP_CMD_BUF + 2, FP_HEADER_LEN - 2);
    memcpy(FP_CMD_BUF + FP_HEADER_LEN, &checksum, 1);
    DFU_PRINT_TRACE1("send fp arr: %b", TRACE_BINARY(FP_HEADER_LEN + 1, FP_CMD_BUF));

    uart_send_fp_req(FP_CMD_BUF, FP_HEADER_LEN + 1);
//      // get verify rlt
//      pCmdStruct->cmd = 0x93;
//      pCmdStruct->request_len = 0x02;
//      pCmdStruct->data_len = 0x00;
//      checksum = calc_checksum(FP_CMD_BUF + 2, FP_HEADER_LEN - 2);
//      memcpy(FP_CMD_BUF + FP_HEADER_LEN, &checksum, 1);
//      DFU_PRINT_TRACE1("send fp arr: %b", TRACE_BINARY(FP_HEADER_LEN + 1, FP_CMD_BUF));

//      uart_send_fp_req(FP_CMD_BUF, FP_HEADER_LEN + 1);
    return;
}
extern bool allowedAppEnterDlps;
void TOUCH_INT_Handle(void)//P2_4
{
    T_IO_MSG bee_io_msg;
    bee_io_msg.type = IO_MSG_TYPE_GPIO;
    //APP_PRINT_ERROR0("Enter TOUCH_INT_Handle!");
    GPIO_MaskINTConfig(GPIO_GetPin(TOUCH_INT), ENABLE);
    touchstatus = GPIO_ReadInputDataBit(GPIO_GetPin(TOUCH_INT));

    if (touchstatus == 0)
    {
        GPIO->INTPOLARITY |= GPIO_GetPin(TOUCH_INT);
        //DBG_DIRECT("Exit DLPS");
        bee_io_msg.subtype = MSG_EXIT_DLPS;
        allowedAppEnterDlps = false;
    }
    else
    {
        GPIO->INTPOLARITY &= ~GPIO_GetPin(TOUCH_INT);
        //DBG_DIRECT("ENTER DLPS");
        bee_io_msg.subtype = MSG_ENTER_DLPS;
        allowedAppEnterDlps = true;
    }
    app_send_msg_to_apptask(&bee_io_msg);
    GPIO_ClearINTPendingBit(GPIO_GetPin(TOUCH_INT));
    GPIO_MaskINTConfig(GPIO_GetPin(TOUCH_INT), DISABLE);
}
ReceiveBufStruct IO_Receive;
void UART0_Handler(void)
{
    uint32_t int_status;
    uint8_t intr_en = 1;
    T_IO_MSG uart_msg;
//    APP_PRINT_ERROR0("uart interrupt");
    /* read interrupt id */
    int_status = UART_GetIID(UART);

    if (UART_GetFlagState(UART, UART_FLAG_RX_IDLE) == SET)
    {
        //clear Flag
        UART_INTConfig(UART, UART_INT_IDLE, DISABLE);

        uart_msg.type = IO_MSG_TYPE_UART;
        uart_msg.subtype = IO_MSG_UART0_RX;
        app_send_msg_to_apptask(&uart_msg);

        //enable idle interrupt again
        UART_INTConfig(UART, UART_INT_IDLE, ENABLE);
    }

    /* disable interrupt */
    UART_INTConfig(UART, UART_INT_RD_AVA | UART_INT_LINE_STS, DISABLE);

    switch (int_status)
    {
    /* rx data valiable */
    case UART_INT_ID_RX_LEVEL_REACH:
        {
            if ((IO_Receive.WriteOffset + 8) <= RECEIVE_BUF_MAX_LENGTH)
            {
                UART_ReceiveData(UART, (IO_Receive.buf + IO_Receive.WriteOffset), 8);
                IO_Receive.WriteOffset += 8;
                if (IO_Receive.WriteOffset == RECEIVE_BUF_MAX_LENGTH)
                {
                    IO_Receive.WriteOffset = 0;
                }

            }
            else
            {
                uint16_t len = 0;
                len = RECEIVE_BUF_MAX_LENGTH - IO_Receive.WriteOffset;
                UART_ReceiveData(UART, (IO_Receive.buf + IO_Receive.WriteOffset), len);
                IO_Receive.WriteOffset = 0;

                UART_ReceiveData(UART, IO_Receive.buf, 8 - len);
                IO_Receive.WriteOffset += (8 - len);
            }

            if ((8 + IO_Receive.datalen) > RECEIVE_BUF_MAX_LENGTH)   /* Rx overrun */
            {
                APP_PRINT_INFO1("RxDataStatusUpdate: Rx overrun (%d)", 8 + IO_Receive.datalen);
                IO_Receive.datalen = RECEIVE_BUF_MAX_LENGTH;
                IO_Receive.ReadOffset = IO_Receive.WriteOffset;
            }
            else
            {
                IO_Receive.datalen += 8;         /* update length */
            }

        }
        break;

    /* rx time out */
    case UART_INT_ID_RX_TMEOUT:
        {
            uint16_t rx_timeout_len = 0;
            while (UART_GetFlagState(UART, UART_FLAG_RX_DATA_RDY) == SET)
            {
                if (IO_Receive.WriteOffset >= RECEIVE_BUF_MAX_LENGTH)
                {
                    APP_PRINT_INFO0("Receive length lager than MAX LENGTH");
                    IO_Receive.WriteOffset = 0;
                }
                UART_ReceiveData(UART, IO_Receive.buf + IO_Receive.WriteOffset, 1);
                IO_Receive.WriteOffset++;
                rx_timeout_len++;
            }
            if ((rx_timeout_len + IO_Receive.datalen) > RECEIVE_BUF_MAX_LENGTH)   /* Rx overrun */
            {
                APP_PRINT_INFO1("RxDataStatusUpdate2: Rx overrun (%d)", 8 + IO_Receive.datalen);
                IO_Receive.datalen = RECEIVE_BUF_MAX_LENGTH;
                IO_Receive.ReadOffset = IO_Receive.WriteOffset;
            }
            else
            {
                IO_Receive.datalen += rx_timeout_len;         /* update length */
            }
        }
        break;
    /* receive line status interrupt */
    case UART_INT_ID_LINE_STATUS:
        APP_PRINT_INFO1("Line status error!=%x", UART->LSR);
        break;

    default:
        break;
    }

    if (intr_en)
    {
        UART_INTConfig(UART, UART_INT_RD_AVA | UART_INT_LINE_STS, ENABLE);
    }

}

ReceiveBufStruct FP_Receive;
void UART1_Handler(void)
{
    uint32_t int_status;
    uint8_t intr_en = 1;
    APP_PRINT_ERROR0("uart1 interrupt");
    T_IO_MSG uart_msg;
    /* read interrupt id */
    int_status = UART_GetIID(UART1);

    if (UART_GetFlagState(UART1, UART_FLAG_RX_IDLE) == SET)
    {
        //clear Flag
        UART_INTConfig(UART1, UART_INT_IDLE, DISABLE);

        uart_msg.type = IO_MSG_TYPE_UART;
        uart_msg.subtype = IO_MSG_UART1_RX;
        app_send_msg_to_apptask(&uart_msg);

        //enable idle interrupt again
        UART_INTConfig(UART1, UART_INT_IDLE, ENABLE);
    }

    /* disable interrupt */
    UART_INTConfig(UART1, UART_INT_RD_AVA | UART_INT_LINE_STS, DISABLE);

    switch (int_status)
    {
    /* rx data valiable */
    case UART_INT_ID_RX_LEVEL_REACH:
        {
            if ((IO_Receive.WriteOffset + 8) <= RECEIVE_BUF_MAX_LENGTH)
            {
                UART_ReceiveData(UART1, (FP_Receive.buf + FP_Receive.WriteOffset), 8);
                FP_Receive.WriteOffset += 8;
                if (FP_Receive.WriteOffset == RECEIVE_BUF_MAX_LENGTH)
                {
                    FP_Receive.WriteOffset = 0;
                }

            }
            else
            {
                uint16_t len = 0;
                len = RECEIVE_BUF_MAX_LENGTH - FP_Receive.WriteOffset;
                UART_ReceiveData(UART1, (FP_Receive.buf + FP_Receive.WriteOffset), len);
                FP_Receive.WriteOffset = 0;

                UART_ReceiveData(UART1, FP_Receive.buf, 8 - len);
                FP_Receive.WriteOffset += (8 - len);
            }

            if ((8 + FP_Receive.datalen) > RECEIVE_BUF_MAX_LENGTH)   /* Rx overrun */
            {
                APP_PRINT_INFO1("RxDataStatusUpdate: Rx overrun (%d)", 8 + FP_Receive.datalen);
                FP_Receive.datalen = RECEIVE_BUF_MAX_LENGTH;
                FP_Receive.ReadOffset = FP_Receive.WriteOffset;
            }
            else
            {
                FP_Receive.datalen += 8;         /* update length */
            }

        }
        break;

    /* rx time out */
    case UART_INT_ID_RX_TMEOUT:
        {
            uint16_t rx_timeout_len = 0;
            while (UART_GetFlagState(UART1, UART_FLAG_RX_DATA_RDY) == SET)
            {
                if (FP_Receive.WriteOffset >= RECEIVE_BUF_MAX_LENGTH)
                {
                    APP_PRINT_INFO0("Receive length lager than MAX LENGTH");
                    FP_Receive.WriteOffset = 0;
                }
                UART_ReceiveData(UART1, FP_Receive.buf + FP_Receive.WriteOffset, 1);
                FP_Receive.WriteOffset++;
                rx_timeout_len++;
            }
            if ((rx_timeout_len + FP_Receive.datalen) > RECEIVE_BUF_MAX_LENGTH)   /* Rx overrun */
            {
                APP_PRINT_INFO1("RxDataStatusUpdate2: Rx overrun (%d)", 8 + FP_Receive.datalen);
                FP_Receive.datalen = RECEIVE_BUF_MAX_LENGTH;
                FP_Receive.ReadOffset = FP_Receive.WriteOffset;
            }
            else
            {
                FP_Receive.datalen += rx_timeout_len;         /* update length */
            }
        }
        break;
    /* receive line status interrupt */
    case UART_INT_ID_LINE_STATUS:
        APP_PRINT_INFO1("Line status error!=%x", UART1->LSR);
        break;

    default:
        break;
    }

    if (intr_en)
    {
        UART_INTConfig(UART1, UART_INT_RD_AVA | UART_INT_LINE_STS, ENABLE);
    }

}
