/*
 * Copyright (C) 2019 Amazon.com, Inc. or its affiliates.  All rights reserved.
 *
 * PROPRIETARY/CONFIDENTIAL.  USE IS SUBJECT TO LICENSE TERMS.
 */

#include "AMAManager.h"
#include "AMAFirmwareClient.h"
#include "gadget_directive_handle.h"
#include "gadget_app.h"
#include <mcu_vendor\ble_ama.h>
#include <gadget_ota.h>
#include "trace.h"
#include "control_send_rsp.h"
#include "rtl876x_wdg.h"
#include "GadgetCommon.h"

/*
    Section: AMAManager
*/

static void AMAManager_DeviceStateChanged(AMAClient client, AMAStatus status, AMADeviceInfo *info,
                                          AMADeviceState state)
{
    if (state == AMA_DEVICE_STATE_AVAILABLE)
    {
        AMAManager_GetInterfaces()->ConnectDevice(client, info->device);
    }
}

static void AMAManager_DataReceived(AMAClient client, AMAData *data)
{
    gadget_received_data(data);
}

void gadget_send_data(AMAData *data)
{
    AMAManager_GetInterfaces()->SendData(0, data, NULL);
}

static AMAManagerCallbacks ama_cbs =
{
    NULL,
    AMAManager_DeviceStateChanged,
    NULL,
    NULL,
    AMAManager_DataReceived,
    NULL,
    NULL,
};

/*
    Section: AMAFirmwareClient
*/

static void AMAFirmwareClient_UpdateStateChanged(AMAFirmwareUpdate *update, bool state)
{
    ama_ota_info.during_ota = state;
    ama_ota_info.size = update -> size;
    if (update -> size > OTA_TMP_SIZE)
    {
        AMAFirmwareClient_GetInterfaces()->ConfirmComponentUpdate(false);
    }
}

static void AMAFirmwareClient_UpdateComponent(AMAFirmwareUpdate *update)
{
    if (update->offset + update->length == update->size)
    {
        if (silent_dfu_check_checksum(ama_ota_info.image_id))
        {
            AMAFirmwareClient_GetInterfaces()->ConfirmComponentUpdate(true);
            send_control_rsp(Command_UPDATE_COMPONENT_SEGMENT, true);
            apply_firmware_timeout_protect();
        }
    }
}

static void AMAFirmwareClient_CommitFirmware(AMAFirmwareInformation *info,
                                             AMAFirmwareComponent *components, uint8_t count, bool restart)
{

    AMAFirmwareClient_GetInterfaces()->ConfirmFirmwareCommit(true);
    send_control_rsp(Command_APPLY_FIRMWARE, true);
    unlock_flash_all();
    WDG_SystemReset(RESET_ALL, DFU_ACTIVE_RESET);
}

static AMAFirmwareClientCallbacks fw_cbs =
{
    AMAFirmwareClient_UpdateStateChanged,
    AMAFirmwareClient_UpdateComponent,
    AMAFirmwareClient_CommitFirmware,
};


extern void vStartGadgetDemo(void)
{
// AMA Manager
    AMAManager_GetInterfaces()->Init(&ama_cbs);
    AMASystemInformation info;
    strncpy(info.name, AMA_LOCAL_DEVICE_NAME, AMA_NAME_LENGTH);
    strncpy(info.serial_number, AMA_LOCAL_DEVICE_SERIAL, AMA_SERIAL_NUMBER_LENGTH);
    strncpy(info.device_type, AMA_LOCAL_DEVICE_TYPE, AMA_DEVICE_TYPE_LENGTH);
    AMAManager_GetInterfaces()->UpdateSystemInformation(&info);

// Supports: AVS + OTA
// attention: refer to Amazon docs to confirm data bits.
//https://developer.amazon.com/en-US/docs/alexa/alexa-gadgets-toolkit/packet-ble.html#device-features-response
    AMAManager_GetInterfaces()->UpdateFeaturesAndAttributes(0x13, 0);
    AMAManager_GetInterfaces()->RegisterClient(NULL);

// AMA Firmware Client
    AMAFirmwareClient_GetInterfaces()->Register(&fw_cbs);

    AMAFirmwareInformation fw_info;
    fw_info.version = 0;
    strncpy(fw_info.version_name, "default_g_name", AMA_FIRMWARE_NAME_LENGTH);
    strncpy(fw_info.locale, "locale", AMA_FIRMWARE_LOCALE_LENGTH);
    AMAFirmwareClient_GetInterfaces()->UpdateFirmwareInformation(&fw_info);

    AMAFirmwareComponent component;
    strncpy(component.name, "component", AMA_FIRMWARE_NAME_LENGTH);
    component.version = 0;
    AMAFirmwareClient_GetInterfaces()->PublishComponent(&component);

// Transport
    bleAMATransport();
}

