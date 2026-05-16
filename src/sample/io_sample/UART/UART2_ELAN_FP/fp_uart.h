/**
*********************************************************************************************************
*               Copyright(c) 2018, Realtek Semiconductor Corporation. All rights reserved.
*********************************************************************************************************
* @file     io_i2c.h
* @brief
* @details
* @author   yuan
* @date     2018-12-07
* @version  v1.0
*********************************************************************************************************
*/

#ifndef __IO_I2C_H
#define __IO_I2C_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "rtl876x_i2c.h"
#include "rtl876x_nvic.h"
#include "rtl876x_pinmux.h"
#include "rtl876x_rcc.h"

#include "app_msg.h"



#define RECEIVE_BUF_MAX_LENGTH 1250//2500
#pragma pack(1)
typedef struct
{
    uint8_t    buf[RECEIVE_BUF_MAX_LENGTH];
    uint16_t   WriteOffset;
    uint16_t   ReadOffset;
    uint16_t   datalen;
    uint8_t    overflow;
} ReceiveBufStruct;
#define IO_MSG_UART0_RX    0
#define IO_MSG_UART1_RX    1

#define MSG_EXIT_DLPS   0
#define MSG_ENTER_DLPS  1
extern ReceiveBufStruct IO_Receive;

#ifdef __cplusplus
}
#endif

#endif

