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
#include "app_task.h"
#include "rtl876x_gpio.h"
#include "rtl876x_uart.h"
#define MASTER_INTERRUPT    0   //set 0 if use I2C polling mose.

#define WRITE_LEN       12
#define READ_LEN        12

/* Globals ------------------------------------------------------------------*/
uint8_t rx_data[READ_LEN] = {0};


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

_Touch_Info touchInfo[20];
uint8_t tInfoIndex = 0;
void TOUCH_INT_Handle(void)//P2_4
{
    uint8_t i2c_cmd = 0xC0;
    T_IO_MSG bee_io_msg;
//      GPIO_ResetBits(GPIO_GetPin(TEST_PIN));
    bee_io_msg.type = IO_MSG_TYPE_GPIO;
    APP_PRINT_ERROR0("Enter TOUCH_INT_Handle!");
    GPIO_MaskINTConfig(GPIO_GetPin(TOUCH_INT), ENABLE);
    touchstatus = GPIO_ReadInputDataBit(GPIO_GetPin(TOUCH_INT));

    if (touchstatus == 0)
    {
        // GPIO->INTPOLARITY |= GPIO_GetPin(TOUCH_INT);
        I2C_RepeatRead(I2C0, &i2c_cmd, 1, (uint8_t *)&touchInfo[tInfoIndex], 10);
        if (tInfoIndex == 0)
        {
            if ((touchInfo[19].x1 != touchInfo[0].x1) || (touchInfo[19].x2 != touchInfo[0].x2) || \
                (touchInfo[19].y1 != touchInfo[0].y1) || (touchInfo[19].y2 != touchInfo[0].y2) || \
                (touchInfo[19].gesture != touchInfo[0].gesture))
            {
                bee_io_msg.u.buf = &touchInfo[tInfoIndex];
                app_send_msg_to_apptask(&bee_io_msg);
                tInfoIndex++;
            }
        }
        else
        {
            if ((touchInfo[tInfoIndex].x1 != touchInfo[tInfoIndex - 1].x1) ||
                (touchInfo[tInfoIndex].x2 != touchInfo[tInfoIndex - 1].x2) || \
                (touchInfo[tInfoIndex].y1 != touchInfo[tInfoIndex - 1].y1) ||
                (touchInfo[tInfoIndex].y2 != touchInfo[tInfoIndex - 1].y2) || \
                (touchInfo[tInfoIndex].gesture != touchInfo[tInfoIndex - 1].gesture))
            {
                bee_io_msg.u.buf = &touchInfo[tInfoIndex];
                app_send_msg_to_apptask(&bee_io_msg);
                tInfoIndex++;
                if (tInfoIndex == 20)
                {
                    tInfoIndex = 0;
                }
            }
        }

        //APP_PRINT_INFO6("Status:%x-X1:%x-Y1:%x-X2:%x-Y2:%x-Gesture:%x",pTouchInfo->status,pTouchInfo->x1,pTouchInfo->y1,pTouchInfo->x2,pTouchInfo->y2,pTouchInfo->gesture);

    }
//    else
//    {
//        GPIO->INTPOLARITY &= ~GPIO_GetPin(TOUCH_INT);
//    }
    GPIO_ClearINTPendingBit(GPIO_GetPin(TOUCH_INT));
    GPIO_MaskINTConfig(GPIO_GetPin(TOUCH_INT), DISABLE);
//      GPIO_SetBits(GPIO_GetPin(TEST_PIN));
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

    I2C_InitTypeDef I2C_InitStruct;
    I2C_StructInit(&I2C_InitStruct);

    I2C_InitStruct.I2C_ClockSpeed           = 100000;
    I2C_InitStruct.I2C_DeviveMode           = I2C_DeviveMode_Master;
    I2C_InitStruct.I2C_AddressMode          = I2C_AddressMode_7BIT;
    I2C_InitStruct.I2C_SlaveAddress         = 0x10;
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
    I2C_RepeatRead(I2C0, i2c_writeBuf, 1, i2c_readBuf, 4);
    //I2C_MasterWrite(I2C0, i2c_writeBuf, WRITE_LEN);
    //I2C_MasterRead(I2C0, i2c_readBuf, READ_LEN);

    APP_PRINT_ERROR1("[IIC]%b", TRACE_BINARY(4, i2c_readBuf));
    i2c_writeBuf[0] = 0x15;
    I2C_RepeatRead(I2C0, i2c_writeBuf, 1, i2c_readBuf, 1);
    APP_PRINT_INFO1("SYS REG %x", i2c_readBuf[0]);

#endif
}
void driver_uart_init(void)
{
    RCC_PeriphClockCmd(APBPeriph_UART0, APBPeriph_UART0_CLOCK, ENABLE);
    /*  UART Init   */
    UART_InitTypeDef UART_InitStruct;
    UART_StructInit(&UART_InitStruct);
    UART_InitStruct.autoFlowCtrl = UART_AUTO_FLOW_CTRL_DIS;
    UART_InitStruct.rxTriggerLevel = UART_RX_FIFO_TRIGGER_LEVEL_8BYTE;

    UART_InitStruct.div = 20;
    UART_InitStruct.ovsr = 12;
    UART_InitStruct.ovsr_adj = 0x252;

    UART_Init(UART, &UART_InitStruct);
    /*  enable line status interrupt and rx data avaliable interrupt    */
    UART_INTConfig(UART, UART_INT_RD_AVA | UART_INT_LINE_STS | UART_INT_IDLE,  ENABLE);
    /*  Enable UART IRQ  */
    NVIC_InitTypeDef NVIC_InitStruct;
    NVIC_InitStruct.NVIC_IRQChannel = UART0_IRQn;
    NVIC_InitStruct.NVIC_IRQChannelPriority = 3;
    NVIC_InitStruct.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&NVIC_InitStruct);

    return;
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
        uart_msg.subtype = IO_MSG_UART_RX;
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

