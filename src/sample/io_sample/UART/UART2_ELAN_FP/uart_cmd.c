/**
*********************************************************************************************************
*               Copyright(c) 2015, Realtek Semiconductor Corporation. All rights reserved.
*********************************************************************************************************
* @file      dfu_application.c
* @brief     dfu application implementation
* @details   dfu application implementation
* @author    ken_mei
* @date      2017-07-03
* @version   v0.1
* *********************************************************************************************************
*/
#include <trace.h>
#include <string.h>
#include <gap_msg.h>
#include <board.h>
#include <app_msg.h>
#include "os_timer.h"
#include "rtl876x_wdg.h"
#include "rtl876x_uart.h"
#include "trace.h"
#include "uart_cmd.h"
#include "os_sync.h"
#include "fp_uart.h"


void getpacket(uint8_t *packet_buffer, uint16_t bufferlen)
{
    uint32_t flags;
    flags = os_lock();//enter critical section

    if (IO_Receive.ReadOffset + bufferlen <= RECEIVE_BUF_MAX_LENGTH)
    {
        memcpy(packet_buffer, IO_Receive.buf + IO_Receive.ReadOffset, bufferlen);
        IO_Receive.ReadOffset += bufferlen;
        if (IO_Receive.ReadOffset == RECEIVE_BUF_MAX_LENGTH)
        {
            IO_Receive.ReadOffset = 0;
        }
    }
    else
    {
        uint16_t len1 = RECEIVE_BUF_MAX_LENGTH - IO_Receive.ReadOffset;
        memcpy(packet_buffer, IO_Receive.buf + IO_Receive.ReadOffset, len1);
        IO_Receive.ReadOffset = 0;
        memcpy(packet_buffer + len1, IO_Receive.buf + IO_Receive.ReadOffset, bufferlen - len1);
        IO_Receive.ReadOffset += bufferlen - len1;
    }

    IO_Receive.datalen -= bufferlen;
    os_unlock(flags); //exit critical section
}

void uart_send_rsp(uint8_t *buf, uint32_t length)
{
    uint32_t i;
    uint32_t count = length / 16;
    uint32_t remainder = length % 16;
    for (i = 0; i < count; i++)
    {
        UART_SendData(UART, &buf[16 * i], 16);
        while (UART_GetFlagState(UART, UART_FLAG_THR_TSR_EMPTY) != SET);
    }
    /* send left bytes */
    if (remainder)
    {
        UART_SendData(UART, &buf[16 * i], remainder);
        while (UART_GetFlagState(UART, UART_FLAG_THR_TSR_EMPTY) != SET);
    }
}

uint16_t crc16_check(uint8_t *buf, uint16_t len, uint16_t value)
{

    uint16_t b = 0xA001;
    bool reminder = 0;
    for (uint16_t i = 0; i < len; i++)
    {
        value ^= buf[i];
        for (uint8_t j = 0; j < 8; j++)
        {
            reminder = value % 2;
            value >>= 1;
            if (reminder == 1)
            {
                value ^= b;
            }
        }
    }
    return value;
}
void send_rsp(uint8_t opcode, uint16_t len, uint8_t *payload)
{
    uint8_t rsp_event[200] = {};
    rsp_event[0] = FP_OPCODE_EVENT;
    rsp_event[1] = opcode;
    rsp_event[2] = FP_OPCODE_EVENT_HEADER;
    rsp_event[3] = len & 0xff;
    rsp_event[4] = len >> 8;
    memcpy(rsp_event + 5, (uint8_t *)payload, len);
//    uint16_t crc_value = crc16_check(rsp_event, len + 5, 0xFFFF);
//    rsp_event[len + 5] = crc_value & 0xff;
//    rsp_event[len + 6] = crc_value >> 8;
//    uart_send_rsp(rsp_event, len + 7);
    uart_send_rsp(rsp_event, len + 5);
}
uint8_t TempBufferHead[RECEIVE_BUF_MAX_LENGTH];
void fp_receive_handle()
{
    uint8_t opcode = 0;
    uint16_t length = 0;
//    uint16_t    crc_calc_value = 0;
    uint8_t header_err[3] = {0x01, 0x12, 0x01};
    uint8_t packet_header[5];
//    uint8_t crc_buffer[2];
    if (IO_Receive.datalen == 0)
    {
        return;
    }
    getpacket(packet_header, 5);//header len is 5
    opcode = packet_header[1];
    header_err[0] = opcode;
    length = packet_header[4] << 8 | packet_header[3];
    APP_PRINT_INFO2("opcode = 0x%x,Receive length = 0x%x", opcode, length);
    if (length > IO_Receive.datalen)
    {
        APP_PRINT_INFO1("Waiting data IO_Receive.datalen = %d", IO_Receive.datalen);
        return;
    }

    if (packet_header[0] != 0x03)
    {

        header_err[2] = 0x02;
        send_rsp(opcode, 3, header_err);
        DFU_PRINT_INFO1("start byte err =0x%x \r\n", packet_header[0]);
        IO_Receive.ReadOffset = IO_Receive.WriteOffset;
        IO_Receive.datalen = 0;
        return;
    }
    else if (length != IO_Receive.datalen)
    {
        header_err[2] = 0x03;
        send_rsp(opcode, 3, header_err);
        DFU_PRINT_INFO2("payload length err! length+2=%d ,IO_Receive.datalen=%d\r\n", length + 2,
                        IO_Receive.datalen);
        IO_Receive.ReadOffset = IO_Receive.WriteOffset;
        IO_Receive.datalen = 0;
        return;

    }
    else if ((opcode >= FP_OPCODE_MAX || opcode <= FP_OPCODE_MIN) && packet_header[2] != 0x12)
    {
        header_err[2] = 0x04;
        send_rsp(opcode, 3, header_err);
        DFU_PRINT_INFO2("opcode err opcode=0x%x%x \r\n", packet_header[2], opcode);
        IO_Receive.ReadOffset = IO_Receive.WriteOffset;
        IO_Receive.datalen = 0;
        return;
    }
    getpacket(TempBufferHead, length);

    fp_parse_receive_arr(opcode, length, TempBufferHead);
}

uint8_t calc_checksum(uint8_t *p_value, uint16_t length)
{
    uint8_t sum = 0;
    for (int i = 0; i < length; i++)
    {
        sum += p_value[i];
    }
    return sum;
}
void uart_send_fp_req(uint8_t *buf, uint32_t length)
{
    uint32_t i;
    uint32_t count = length / 16;
    uint32_t remainder = length % 16;
    for (i = 0; i < count; i++)
    {
        UART_SendData(UART1, &buf[16 * i], 16);
        while (UART_GetFlagState(UART1, UART_FLAG_THR_TSR_EMPTY) != SET);
    }
    /* send left bytes */
    if (remainder)
    {
        UART_SendData(UART1, &buf[16 * i], remainder);
        while (UART_GetFlagState(UART1, UART_FLAG_THR_TSR_EMPTY) != SET);
    }
}
uint8_t FP_CMD_BUF[64];
void fp_parse_receive_arr(uint8_t opcode, uint16_t length,
                          uint8_t *p_value)
{
    uint8_t checksum;
    FP_CMD_Struct *pCmdStruct;
    pCmdStruct = (FP_CMD_Struct *)FP_CMD_BUF;
    pCmdStruct->header = 0xAA55;
    uint8_t status = FP_SUCCESS;
    APP_PRINT_INFO2("fp_parse_receive_arr: opcode=0x%x, length=%d",
                    opcode, length);

    switch (opcode)
    {
    case FP_ENTER_ENROLL: //03 01 12 02 00 01 0a
        pCmdStruct->cmd = 0x90;
        pCmdStruct->request_len = 0x01;
        pCmdStruct->data_len = 0x02;
        memcpy(FP_CMD_BUF + FP_HEADER_LEN, p_value, 2); //cpy fg_ch&cnt
        checksum = calc_checksum(FP_CMD_BUF + 2, FP_HEADER_LEN - 2 + 2);
        memcpy(FP_CMD_BUF + FP_HEADER_LEN + 2, &checksum, 1);
        DFU_PRINT_TRACE1("send fp arr: %b", TRACE_BINARY(FP_HEADER_LEN + 3, FP_CMD_BUF));

        uart_send_fp_req(FP_CMD_BUF, FP_HEADER_LEN + 2 + 1);

        status = FP_SUCCESS;
        DFU_PRINT_TRACE1("send_rsp %x", opcode);
        send_rsp(opcode, 1, &status);
        break;
    case FP_GET_ENROLL_RLT: //03 02 12 00 00
        pCmdStruct->cmd = 0x91;
        pCmdStruct->request_len = 0x02;
        pCmdStruct->data_len = 0x00;
        checksum = calc_checksum(FP_CMD_BUF + 2, FP_HEADER_LEN - 2);
        memcpy(FP_CMD_BUF + FP_HEADER_LEN, &checksum, 1);
        DFU_PRINT_TRACE1("send fp arr: %b", TRACE_BINARY(FP_HEADER_LEN + 1, FP_CMD_BUF));

        uart_send_fp_req(FP_CMD_BUF, FP_HEADER_LEN + 1);

        status = FP_SUCCESS;
        DFU_PRINT_TRACE1("send_rsp %x", opcode);
        send_rsp(opcode, 1, &status);
        break;

    case FP_VERIFY_START: //03 03 12 00 00
        pCmdStruct->cmd = 0x92;
        pCmdStruct->request_len = 0x01;
        pCmdStruct->data_len = 0x00;
        checksum = calc_checksum(FP_CMD_BUF + 2, FP_HEADER_LEN - 2);
        memcpy(FP_CMD_BUF + FP_HEADER_LEN, &checksum, 1);
        DFU_PRINT_TRACE1("send fp arr: %b", TRACE_BINARY(FP_HEADER_LEN + 1, FP_CMD_BUF));

        uart_send_fp_req(FP_CMD_BUF, FP_HEADER_LEN + 1);

        status = FP_SUCCESS;
        DFU_PRINT_TRACE1("send_rsp %x", opcode);
        send_rsp(opcode, 1, &status);
        break;

    case FP_GET_VERIFY_RLT: //03 04 12 00 00
        pCmdStruct->cmd = 0x93;
        pCmdStruct->request_len = 0x02;
        pCmdStruct->data_len = 0x00;
        checksum = calc_checksum(FP_CMD_BUF + 2, FP_HEADER_LEN - 2);
        memcpy(FP_CMD_BUF + FP_HEADER_LEN, &checksum, 1);
        DFU_PRINT_TRACE1("send fp arr: %b", TRACE_BINARY(FP_HEADER_LEN + 1, FP_CMD_BUF));

        uart_send_fp_req(FP_CMD_BUF, FP_HEADER_LEN + 1);

        status = FP_SUCCESS;
        DFU_PRINT_TRACE1("send_rsp %x", opcode);
        send_rsp(opcode, 1, &status);
        break;
    case FP_REMOVE_FINGER: //03 05 12 01 00 01
        pCmdStruct->cmd = 0x94;
        pCmdStruct->request_len = 0x01;
        pCmdStruct->data_len = 0x01;
        memcpy(FP_CMD_BUF + FP_HEADER_LEN, p_value, 1); //cpy fg_ch
        checksum = calc_checksum(FP_CMD_BUF + 2, FP_HEADER_LEN - 2 + 1);
        memcpy(FP_CMD_BUF + FP_HEADER_LEN + 1, &checksum, 1);
        DFU_PRINT_TRACE1("send fp arr: %b", TRACE_BINARY(FP_HEADER_LEN + 2, FP_CMD_BUF));

        uart_send_fp_req(FP_CMD_BUF, FP_HEADER_LEN + 2);

        status = FP_SUCCESS;
        DFU_PRINT_TRACE1("send_rsp %x", opcode);
        send_rsp(opcode, 1, &status);
        break;

    case FP_ENROLL_VERIFY_CANCEL: //03 06 12 00 00
        pCmdStruct->cmd = 0x95;
        pCmdStruct->request_len = 0x01;
        pCmdStruct->data_len = 0x00;
        checksum = calc_checksum(FP_CMD_BUF + 2, FP_HEADER_LEN - 2);
        memcpy(FP_CMD_BUF + FP_HEADER_LEN, &checksum, 1);
        DFU_PRINT_TRACE1("send fp arr: %b", TRACE_BINARY(FP_HEADER_LEN + 1, FP_CMD_BUF));

        uart_send_fp_req(FP_CMD_BUF, FP_HEADER_LEN + 1);

        status = FP_SUCCESS;
        DFU_PRINT_TRACE1("send_rsp %x", opcode);
        send_rsp(opcode, 1, &status);
        break;

    case FP_GET_ENROLL_CNT: //03 07 12 00 00
        pCmdStruct->cmd = 0x96;
        pCmdStruct->request_len = 0x02;
        pCmdStruct->data_len = 0x00;
        checksum = calc_checksum(FP_CMD_BUF + 2, FP_HEADER_LEN - 2);
        memcpy(FP_CMD_BUF + FP_HEADER_LEN, &checksum, 1);
        DFU_PRINT_TRACE1("send fp arr: %b", TRACE_BINARY(FP_HEADER_LEN + 1, FP_CMD_BUF));

        uart_send_fp_req(FP_CMD_BUF, FP_HEADER_LEN + 1);

        status = FP_SUCCESS;
        DFU_PRINT_TRACE1("send_rsp %x", opcode);
        send_rsp(opcode, 1, &status);
        break;
    case FP_GET_VERIFY_CNT: //03 08 12 00 00
        pCmdStruct->cmd = 0x98;
        pCmdStruct->request_len = 0x03;
        pCmdStruct->data_len = 0x00;
        checksum = calc_checksum(FP_CMD_BUF + 2, FP_HEADER_LEN - 2);
        memcpy(FP_CMD_BUF + FP_HEADER_LEN, &checksum, 1);
        DFU_PRINT_TRACE1("send fp arr: %b", TRACE_BINARY(FP_HEADER_LEN + 1, FP_CMD_BUF));

        uart_send_fp_req(FP_CMD_BUF, FP_HEADER_LEN + 1);

        status = FP_SUCCESS;
        DFU_PRINT_TRACE1("send_rsp %x", opcode);
        send_rsp(opcode, 1, &status);
        break;

    case FP_GET_FIRMWARE_VERSION: //03 09 12 00 00
        pCmdStruct->cmd = 0x10;
        pCmdStruct->request_len = 0x02;
        pCmdStruct->data_len = 0x00;
        checksum = calc_checksum(FP_CMD_BUF + 2, FP_HEADER_LEN - 2);
        memcpy(FP_CMD_BUF + FP_HEADER_LEN, &checksum, 1);
        DFU_PRINT_TRACE1("send fp arr: %b", TRACE_BINARY(FP_HEADER_LEN + 1, FP_CMD_BUF));

        uart_send_fp_req(FP_CMD_BUF, FP_HEADER_LEN + 1);

        status = FP_SUCCESS;
        DFU_PRINT_TRACE1("send_rsp %x", opcode);
        send_rsp(opcode, 1, &status);
        break;
//    case DFU_EXIT_IAP: //rom_addr
//        {

//            status = DFU_SUCCESS;
//            uint32_t flags;
//            flags = os_lock();//enter critical section
//            send_rsp(opcode, 1, &status);
//            os_unlock(flags);
//        }
//        break;
    default:
        {

        }

        break;

    }
}
