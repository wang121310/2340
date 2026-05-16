/**
*****************************************************************************************
*     Copyright(c) 2020, Realtek Semiconductor Corporation. All rights reserved.
*****************************************************************************************
   * @file      control_send_rsp.c
   * @brief     Respond to control stream manully, following Alexa procedure
   * @author    Astor
   * @date      2020-04-01
   * @version   v1.0
   **************************************************************************************
   * @attention
   * <h2><center>&copy; COPYRIGHT 2020 Realtek Semiconductor Corporation</center></h2>
   **************************************************************************************
  */

#include "os_heap.h"
#include "ServiceManager.h"
#include "pb_encode.h"
#include "trace.h"
#include "gadget_directive_handle.h"
#include "control_send_rsp.h"

ControlEnvelope *envelope;

static bool ControlManager_SetupControlEnvelope(void)
{
    if (!envelope)
    {
        envelope = OSHeap_Malloc(sizeof(ControlEnvelope));
    }

    if (envelope)
    {
        memset(envelope, 0, sizeof(ControlEnvelope));
        return true;
    }
    else
    {
        LogError("Critical Error - Out Of Memory For Control Envelope");
        return false;
    }
}

static void ControlManager_TeardownControlEnvelope(void)
{
    if (envelope)
    {
        OSHeap_Free(envelope);
        envelope = NULL;
    }
}

//Response of control message, transplanted from Amazon stack
static void ControlManager_SendControlEnvelope(AMADevice device, ControlPacketCallback *cb)
{
    size_t encoded_size = -1;
    if (!pb_get_encoded_size(&encoded_size, ControlEnvelope_fields, envelope))
    {
        APP_PRINT_ERROR0("Failed To Calculate Control Envelope Encoded Size");
        return;
    }

    uint8_t *buffer = OSHeap_Malloc(encoded_size);
    if (!buffer)
    {
        APP_PRINT_ERROR0("Unable To Malloc Control Envelope Encoding Buffer");
        return;
    }

    memset(buffer, 0, encoded_size);
    pb_ostream_t stream = pb_ostream_from_buffer(buffer, encoded_size);
    if (pb_encode(&stream, ControlEnvelope_fields, envelope))
    {
        ServiceManager_SendData(device, AMA_STREAM_CONTROL, buffer, stream.bytes_written, 0, cb);
    }
    else
    {
        LogError("Control Encode Failed :: %s", PB_GET_ERROR(&stream));
    }

    OSHeap_Free(buffer);
}

void send_control_rsp(Command cmd, bool status)
{
    ControlManager_SetupControlEnvelope();
    envelope->command = cmd;
    switch (cmd)
    {
    case Command_UPDATE_COMPONENT_SEGMENT:
        envelope->which_payload = ControlEnvelope_response_tag;
        break;
    case Command_APPLY_FIRMWARE:
        envelope->which_payload = Command_APPLY_FIRMWARE;
        break;
    default:
        envelope->which_payload = Command_NONE;
        break;
    }
    if (status)
    {
        envelope->payload.response.error_code = ErrorCode_SUCCESS;
    }
    else
    {
        envelope->payload.response.error_code = ErrorCode_UNKNOWN;
    }
    ControlManager_SendControlEnvelope(get_local_device(), NULL);
    ControlManager_TeardownControlEnvelope();
}
