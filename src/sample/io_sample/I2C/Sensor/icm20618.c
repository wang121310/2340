/**
*********************************************************************************************************
*               Copyright(c) 2018, Realtek Semiconductor Corporation. All rights reserved.
*********************************************************************************************************
* @file     io_adc.c
* @brief    This file provides demo code of adc continuous mode.
* @details
* @author   yuan
* @date     2018-12-07
* @version  v1.0
*********************************************************************************************************
*/

/* Includes ------------------------------------------------------------------*/
#include "icm20618.h"


/* Globals ------------------------------------------------------------------*/
Icm20618_Data_TypeDef Icm20618_GSensor_Data;

void icm20618_outdata_get(void)
{
    uint8_t reg_addr = ICM20618_REG_ACCEL_XOUT_H;
    I2C_RepeatRead(I2C0, &reg_addr, 1, Icm20618_GSensor_Data.OutData, 12);
}

uint8_t icm20618_id_get(void)
{
    uint8_t data;
    uint8_t reg_addr = ICM20618_REG_WHO_AM_I;
    I2C_RepeatRead(I2C0, &reg_addr, 1, &data, 1);
    return data;
}

static void icm20618_bank_sel_set(uint8_t cmd)
{
    uint8_t write_buf[] = {ICM20618_REG_BANK_SEL, cmd};
    I2C_MasterWrite(I2C0, write_buf, 2);
}

static void icm20618_lp_config_set(uint8_t cmd)
{
    uint8_t write_buf[] = {ICM20618_REG_LP_CONFIG, cmd};
    I2C_MasterWrite(I2C0, write_buf, 2);
}

static void icm20618_pwr_mgmt_1_set(uint8_t cmd)
{
    uint8_t write_buf[] = {ICM20618_REG_PWR_MGMT_1, cmd};
    I2C_MasterWrite(I2C0, write_buf, 2);
}

void icm20618_wakeup(void)
{
    icm20618_bank_sel_set(0x00);
    icm20618_lp_config_set(0xFF);
    icm20618_pwr_mgmt_1_set(0x01);
}

