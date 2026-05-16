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

#include "board.h"

#include "app_msg.h"

#pragma pack(1)
typedef struct __TOUCH_INFO
{
    uint8_t  status;
    uint16_t x1;
    uint16_t y1;
    uint16_t x2;
    uint16_t y2;
    uint8_t  gesture;
} _Touch_Info;

#define RECEIVE_BUF_MAX_LENGTH 2500
typedef struct
{
    uint8_t    buf[RECEIVE_BUF_MAX_LENGTH];
    uint16_t   WriteOffset;
    uint16_t   ReadOffset;
    uint16_t   datalen;
    uint8_t    overflow;
} ReceiveBufStruct;
extern ReceiveBufStruct IO_Receive;
void driver_i2c_init(void);
void i2c_demo(void);
void io_handle_i2c_msg(T_IO_MSG *io_i2c_msg);


#ifdef __cplusplus
}
#endif

#endif

