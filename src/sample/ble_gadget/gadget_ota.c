/**
*****************************************************************************************
*     Copyright(c) 2020, Realtek Semiconductor Corporation. All rights reserved.
*****************************************************************************************
   * @file      gadget_ota.c
   * @brief     receive and save ota segments
   * @author    Astor
   * @date      2020-04-01
   * @version   v1.0
   **************************************************************************************
   * @attention
   * <h2><center>&copy; COPYRIGHT 2020 Realtek Semiconductor Corporation</center></h2>
   **************************************************************************************
  */


#include "gadget_ota.h"
#include "sys_config.h"
#include "string.h"
#include "flash_device.h"
#include "patch_header_check.h"
#include "os_timer.h"
#include "flash_map.h"

uint8_t ota_segment[SYS_CONFIG_MAX_TRANSACTION];
uint16_t buf_offset = 0;
uint16_t total_trxn_len = 0;
uint32_t image_offset = 0;
uint32_t image_control_flag;
bool head_packet = true;
T_AMA_OTA_INFO ama_ota_info =
{
    false,
    0,
    IMAGE_MAX
};

//If hasn't received apply firmware cmd in a short period, delete part of Image.
void *ota_timer;

void ota_timeout_cb(void *timer)
{
    flash_erase_locked(FLASH_ERASE_SECTOR, OTA_TMP_ADDR);
}

void ota_apply_timeout_init(void)
{
    os_timer_create(&ota_timer, "ota_timer", 1, 10000, false, ota_timeout_cb);
}

//receive ota image segments
void ota_receive_segment(uint8_t *data)
{

    T_AMA_FIRST_PACKET *packet = (T_AMA_FIRST_PACKET *) data;
    if (packet->pkt_info.pkt_info_flag.seq_no == 0)
    {
        uint8_t *pack_ptr = data + sizeof(T_AMA_FIRST_PACKET);
        if (head_packet)
        {
            head_packet = false;
            T_IMG_CTRL_HEADER_FORMAT *p_header = (T_IMG_CTRL_HEADER_FORMAT *)pack_ptr;
            p_header->ctrl_flag.flag_value.not_ready = 1 ;
            ama_ota_info.image_id = p_header->image_id;
            ota_apply_timeout_init();
        }
        total_trxn_len = (packet->total_length << 8) | (packet->total_length >> 8);
        memcpy(ota_segment, pack_ptr, packet->payload_length);
        buf_offset += packet->payload_length;
    }
    else
    {
        T_AMA_SEQ_PACKET *seq_packet = (T_AMA_SEQ_PACKET *) data;
        uint8_t *pack_ptr = data + sizeof(T_AMA_FIRST_PACKET);
        memcpy(ota_segment + buf_offset, pack_ptr, seq_packet->payload_length);
        buf_offset += seq_packet->payload_length;
        if (buf_offset == total_trxn_len)
        {
            if (sil_dfu_update(ama_ota_info.image_id, image_offset, total_trxn_len,
                               (uint32_t *)ota_segment) == 0)
            {

            }
            image_offset += total_trxn_len;
            buf_offset = 0;
            total_trxn_len = 0;
        }
    }
}

void apply_firmware_timeout_protect(void)
{
    os_timer_start(&ota_timer);
}
