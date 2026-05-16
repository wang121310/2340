/**
*********************************************************************************************************
*               Copyright(c) 2018, Realtek Semiconductor Corporation. All rights reserved.
*********************************************************************************************************
* @file     io_adc.h
* @brief
* @details
* @author   yuan
* @date     2018-12-07
* @version  v1.0
*********************************************************************************************************
*/

#ifndef __STK8321_H
#define __STK8321_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "rtl876x_i2c.h"



/* Defines ------------------------------------------------------------------*/
#define ICM20618_ADDRESS               0x68
#define ICM20618_REG_WHO_AM_I          0x00
#define ICM20618_REG_LP_CONFIG         0x05
#define ICM20618_REG_PWR_MGMT_1        0x06
#define ICM20618_REG_PWR_MGMT_2        0x07

#define ICM20618_REG_ACCEL_XOUT_H      0x2D
#define ICM20618_REG_ACCEL_XOUT_L      0x2E
#define ICM20618_REG_ACCEL_YOUT_H      0x2F
#define ICM20618_REG_ACCEL_YOUT_L      0x30
#define ICM20618_REG_ACCEL_ZOUT_H      0x31
#define ICM20618_REG_ACCEL_ZOUT_L      0x32
#define ICM20618_REG_GYRO_XOUT_H       0x33
#define ICM20618_REG_GYRO_XOUT_L       0x34
#define ICM20618_REG_GYRO_YOUT_H       0x35
#define ICM20618_REG_GYRO_YOUT_L       0x36
#define ICM20618_REG_GYRO_ZOUT_H       0x37
#define ICM20618_REG_GYRO_ZOUT_L       0x38
#define ICM20618_REG_BANK_SEL          0x7F

typedef struct
{
//    uint8_t XOut[2];
//    uint8_t YOut[2];
//    uint8_t ZOut[2];
    uint8_t RegAddr;
    uint8_t OutData[12];
    uint16_t X_Accel_Data;
    uint16_t Y_Accel_Data;
    uint16_t Z_Accel_Data;
    uint16_t X_Gyro_Data;
    uint16_t Y_Gyro_Data;
    uint16_t Z_Gyro_Data;
} Icm20618_Data_TypeDef;

extern Icm20618_Data_TypeDef Icm20618_GSensor_Data;

uint8_t icm20618_id_get(void);
void icm20618_wakeup(void);
void icm20618_outdata_get(void);
static void icm20618_bank_sel_set(uint8_t);
static void icm20618_lp_config_set(uint8_t);
static void icm20618_pwr_mgmt_1_set(uint8_t);

#ifdef __cplusplus
}
#endif

#endif

