/**
*********************************************************************************************************
*               Copyright(c) 2015, Realtek Semiconductor Corporation. All rights reserved.
*********************************************************************************************************
* @file
* @brief
* @details
* @author
* @date
* @version
* *********************************************************************************************************
*/

#ifndef _UART_DFU_H_
#define _UART_DFU_H_

#ifdef __cplusplus
extern "C" {
#endif
#include <app_msg.h>
#include <profile_server.h>

#define FP_OPCODE_MIN                          0x00

#define FP_ENTER_ENROLL                        0x01
#define FP_GET_ENROLL_RLT                      0x02
#define FP_VERIFY_START                        0x03
#define FP_GET_VERIFY_RLT                      0x04
#define FP_REMOVE_FINGER                       0x05
#define FP_ENROLL_VERIFY_CANCEL                0x06
#define FP_GET_ENROLL_CNT                      0x07
#define FP_GET_VERIFY_CNT                      0x08
#define FP_GET_FIRMWARE_VERSION                0x09
#define FP_OPCODE_MAX                           0x0A

#define FP_OPCODE_EVENT                        0x04
#define FP_OPCODE_EVENT_HEADER                 0x12

#define FP_SUCCESS                             0x00
#define FP_ERR                                 0x01


#pragma pack(1)
#define FP_HEADER_LEN 5

typedef struct
{
    uint16_t   header;
    uint8_t    cmd;
    uint8_t    request_len;
    uint8_t    data_len;
} FP_CMD_Struct;

typedef struct
{
    uint16_t   header;
    uint8_t    cmd;
    uint8_t    status;
    uint8_t    data_len;
} FP_RESPONSE_Struct;

extern uint8_t FP_CMD_BUF[];

void  fp_parse_receive_arr(uint8_t opcode, uint16_t length, uint8_t *p_value);
void fp_receive_handle(void);
void uart_send_fp_req(uint8_t *buf, uint32_t length);
uint8_t calc_checksum(uint8_t *p_value, uint16_t length);


#ifdef __cplusplus
}
#endif

#endif

