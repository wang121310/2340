/**
*****************************************************************************************
*     Copyright(c) 2020, Realtek Semiconductor Corporation. All rights reserved.
*****************************************************************************************
   * @file      gadget_ota.h
   * @brief     Respond to control stream manully, following Alexa procedure
   * @author    Astor
   * @date      2020-04-01
   * @version   v1.0
   **************************************************************************************
   * @attention
   * <h2><center>&copy; COPYRIGHT 2020 Realtek Semiconductor Corporation</center></h2>
   **************************************************************************************
  */


#include "stdint.h"
#include "flash_map.h"
#include "silent_dfu_flash.h"

typedef struct
{
    union
    {
        uint8_t value;
        struct
        {
            uint8_t trxn_id: 4;
            uint8_t stream_id: 4;
        } id_value;
    } id;
    union
    {
        uint8_t value;
        struct
        {
            uint8_t ext: 1;
            uint8_t ack: 1;
            uint8_t type: 2;
            uint8_t seq_no: 4;
        } pkt_info_flag;
    } pkt_info;
    uint8_t rsvd;
    uint16_t total_length;
    uint8_t payload_length;
} __attribute__((packed)) T_AMA_FIRST_PACKET;

typedef struct
{
    union
    {
        uint8_t value;
        struct
        {
            uint8_t trxn_id: 4;
            uint8_t stream_id: 4;
        } id_value;
    } id;
    union
    {
        uint8_t value;
        struct
        {
            uint8_t ext: 1;
            uint8_t ack: 1;
            uint8_t type: 2;
            uint8_t seq_no: 4;
        } pkt_info_flag;
    } pkt_info;
    uint8_t payload_length;
} __attribute__((packed)) T_AMA_SEQ_PACKET;

typedef struct
{
    bool during_ota;
    uint32_t size;
    uint16_t image_id;
} T_AMA_OTA_INFO;


extern T_AMA_OTA_INFO ama_ota_info;

void ota_receive_segment(uint8_t *data);
void apply_firmware_timeout_protect(void);
