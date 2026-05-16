/**
*****************************************************************************************
*     Copyright(c) 2017, Realtek Semiconductor Corporation. All rights reserved.
*****************************************************************************************
  * @file     cts_client.c
  * @brief    Source file for client of internet protocol support service.
  * @details  Global data and function implement.
  * @author   Carrie_zhang
  * @date     2022-10-09
  * @version  v1.0
  * *************************************************************************************
  */
#include "string.h"
#include "trace.h"
#include "os_mem.h"
#include "cts_client.h"

/********************************************************************************************************
* local static variables defined here, only used in this source file.
********************************************************************************************************/

typedef struct
{
    T_CTS_DISC_STATE disc_state;
    bool             write_notify_value;
    uint16_t         properties;
    uint16_t         hdl_cache[HDL_CTS_CACHE_LEN];
} T_CTS_LINK, *P_CTS_LINK;

static P_CTS_LINK cts_table;
static uint8_t cts_link_num;

static T_CLIENT_ID cts_cl_id = CLIENT_PROFILE_GENERAL_ID;
static P_FUN_GENERAL_APP_CB cts_cl_cb = NULL;

bool cts_start_discovery(uint8_t conn_id)
{
    PROFILE_PRINT_INFO0("cts_start_discovery");

    /* First clear handle cache. */
    memset(&cts_table[conn_id], 0, sizeof(T_CTS_LINK));
    cts_table[conn_id].disc_state = DISC_CTS_START;
    if (client_by_uuid_srv_discovery(conn_id, cts_cl_id,
                                     GATT_UUID_CURRENT_TIME) == GAP_CAUSE_SUCCESS)
    {
        return true;
    }
    return false;
}

static bool cts_start_char_discovery(uint8_t conn_id)
{
    uint16_t start_handle;
    uint16_t end_handle;

    PROFILE_PRINT_INFO0("cts_start_char_discovery");
    start_handle = cts_table[conn_id].hdl_cache[HDL_CTS_SRV_START];
    end_handle = cts_table[conn_id].hdl_cache[HDL_CTS_SRV_END];
    if (client_all_char_discovery(conn_id, cts_cl_id, start_handle,
                                  end_handle) == GAP_CAUSE_SUCCESS)
    {
        return true;
    }
    return false;
}

static bool cts_start_char_descriptor_discovery(uint8_t conn_id)
{
    uint16_t start_handle;
    uint16_t end_handle;

    PROFILE_PRINT_INFO0("cts_start_char_descriptor_discovery");
    start_handle = cts_table[conn_id].hdl_cache[HDL_CTS_CURRENT_TIME];
    end_handle = cts_table[conn_id].hdl_cache[HDL_CTS_SRV_END];
    if (client_all_char_descriptor_discovery(conn_id, cts_cl_id, start_handle,
                                             end_handle) == GAP_CAUSE_SUCCESS)
    {
        return true;
    }
    return false;
}

static void cts_client_discover_state_cb(uint8_t conn_id,  T_DISCOVERY_STATE discovery_state)
{
    bool cb_flag = false;
    T_CTS_CLIENT_CB_DATA cb_data;
    cb_data.cb_type = CTS_CLIENT_CB_TYPE_DISC_STATE;

    PROFILE_PRINT_INFO1("cts_client_discover_state_cb: discovery_state = %d", discovery_state);
    if (cts_table[conn_id].disc_state == DISC_CTS_START)
    {
        switch (discovery_state)
        {
        case DISC_STATE_SRV_DONE:
            /* Indicate that service handle found. Start discover characteristic. */
            if ((cts_table[conn_id].hdl_cache[HDL_CTS_SRV_START] != 0)
                || (cts_table[conn_id].hdl_cache[HDL_CTS_SRV_END] != 0))
            {
                if (cts_start_char_discovery(conn_id) == false)
                {
                    cts_table[conn_id].disc_state = DISC_CTS_FAILED;
                    cb_flag = true;
                }
            }
            /* No BLS handle found. Discover procedure complete. */
            else
            {
                cts_table[conn_id].disc_state = DISC_CTS_FAILED;
                cb_flag = true;
            }
            break;
        case DISC_STATE_CHAR_DONE:
            if (cts_table[conn_id].properties & GATT_CHAR_PROP_READ)
            {
                //discovery cccd
                if (cts_start_char_descriptor_discovery(conn_id) == false)
                {
                    cts_table[conn_id].disc_state = DISC_CTS_FAILED;
                    cb_flag = true;
                }
            }
            else
            {
                cts_table[conn_id].disc_state = DISC_CTS_DONE;
                cb_flag = true;
            }
            break;

        case DISC_STATE_CHAR_DESCRIPTOR_DONE:
            cts_table[conn_id].disc_state = DISC_CTS_DONE;
            cb_flag = true;
            break;

        case DISC_STATE_FAILED:
            cts_table[conn_id].disc_state = DISC_CTS_FAILED;
            cb_flag = true;
            break;

        default:
            PROFILE_PRINT_ERROR0("Invalid Discovery State!");
            break;
        }
    }

    /* Send discover state to application if needed. */
    if (cb_flag && cts_cl_cb)
    {
        cb_data.cb_content.disc_state = cts_table[conn_id].disc_state;
        (*cts_cl_cb)(cts_cl_id, conn_id, &cb_data);
    }
    return;
}


static void cts_client_discover_result_cb(uint8_t conn_id,  T_DISCOVERY_RESULT_TYPE result_type,
                                          T_DISCOVERY_RESULT_DATA result_data)
{
    PROFILE_PRINT_INFO1("cts_client_discover_result_cb: result_type = %d", result_type);
    if (cts_table[conn_id].disc_state == DISC_CTS_START)
    {
        switch (result_type)
        {
        case DISC_RESULT_SRV_DATA:
            cts_table[conn_id].hdl_cache[HDL_CTS_SRV_START] =
                result_data.p_srv_disc_data->att_handle;
            cts_table[conn_id].hdl_cache[HDL_CTS_SRV_END] =
                result_data.p_srv_disc_data->end_group_handle;
            break;

        case DISC_RESULT_CHAR_UUID16:
            {
                uint16_t handle;
                handle = result_data.p_char_uuid16_disc_data->value_handle;
                if (result_data.p_char_uuid16_disc_data->uuid16 == GATT_UUID_CHAR_CURRENT_TIME)
                {
                    cts_table[conn_id].hdl_cache[HDL_CTS_CURRENT_TIME] = handle;
                    cts_table[conn_id].properties = result_data.p_char_uuid16_disc_data->properties;
                }
#if CTS_LOCAL_TIME_INFORMATION_SUPPORT
                else if (result_data.p_char_uuid16_disc_data->uuid16 == GATT_UUID_CHAR_LOCAL_TIME_INFORMATION)
                {
                    cts_table[conn_id].hdl_cache[HDL_CTS_LOCAL_TIME_INFORMATION] = handle;
                    cts_table[conn_id].properties = result_data.p_char_uuid16_disc_data->properties;
                }
#endif
            }
            break;

        case DISC_RESULT_CHAR_DESC_UUID16:
            if (result_data.p_char_desc_uuid16_disc_data->uuid16 == GATT_UUID_CHAR_CLIENT_CONFIG)
            {
                uint16_t handle;
                handle = result_data.p_char_desc_uuid16_disc_data->handle;
                if ((handle > cts_table[conn_id].hdl_cache[HDL_CTS_CURRENT_TIME])
                    && (handle < cts_table[conn_id].hdl_cache[HDL_CTS_LOCAL_TIME_INFORMATION]))
                {
                    cts_table[conn_id].hdl_cache[HDL_CTS_CURRENT_TIME_CCCD] = handle;
                }
            }
            break;

        default:
            PROFILE_PRINT_ERROR0("Invalid Discovery Result Type!");
            break;
        }
    }

    return;
}

static void cts_client_write_result_cb(uint8_t conn_id, T_GATT_WRITE_TYPE type,
                                       uint16_t handle,
                                       uint16_t cause,
                                       uint8_t credits)
{
    T_CTS_CLIENT_CB_DATA cb_data;
    uint16_t *hdl_cache;
    hdl_cache = cts_table[conn_id].hdl_cache;
    cb_data.cb_type = CTS_CLIENT_CB_TYPE_WRITE_RESULT;

    PROFILE_PRINT_INFO2("cts_client_write_result_cb: handle 0x%x, cause 0x%x", handle, cause);
    cb_data.cb_content.write_result.cause = cause;

    if (handle == hdl_cache[HDL_CTS_CURRENT_TIME_CCCD])
    {
        if (cts_table[conn_id].write_notify_value)
        {
            cb_data.cb_content.write_result.type = CTS_WRITE_NOTIFY_CURRENT_TIME_ENABLE;
        }
        else
        {
            cb_data.cb_content.write_result.type = CTS_WRITE_NOTIFY_CURRENT_TIME_DISABLE;
        }
    }
    else
    {
        return;
    }

    if (cts_cl_cb)
    {
        (*cts_cl_cb)(cts_cl_id, conn_id, &cb_data);
    }
    return;
}

static void cts_client_read_result_cb(uint8_t conn_id,  uint16_t cause,
                                      uint16_t handle, uint16_t value_size, uint8_t *p_value)
{
    T_CTS_CLIENT_CB_DATA cb_data;
    uint16_t *hdl_cache;
    hdl_cache = cts_table[conn_id].hdl_cache;
    cb_data.cb_type = CTS_CLIENT_CB_TYPE_READ_RESULT;

    PROFILE_PRINT_INFO2("cts_client_read_result_cb: handle 0x%x, cause 0x%x", handle, cause);

    if (handle == hdl_cache[HDL_CTS_CURRENT_TIME])
    {
        cb_data.cb_content.read_result.type = CTS_READ_CURRENT_TIME;
        if (cause == GAP_SUCCESS)
        {
            if (value_size != sizeof(T_CTS_CURRENT_TIME))
            {
                PROFILE_PRINT_ERROR1("cts_client_read_result_cb: invalid current time len %d", value_size);
                return;
            }
            LE_STREAM_TO_UINT16(cb_data.cb_content.read_result.data.current_time.year, p_value);
            LE_STREAM_TO_UINT8(cb_data.cb_content.read_result.data.current_time.month, p_value);
            LE_STREAM_TO_UINT8(cb_data.cb_content.read_result.data.current_time.day, p_value);
            LE_STREAM_TO_UINT8(cb_data.cb_content.read_result.data.current_time.hours, p_value);
            LE_STREAM_TO_UINT8(cb_data.cb_content.read_result.data.current_time.minutes, p_value);
            LE_STREAM_TO_UINT8(cb_data.cb_content.read_result.data.current_time.seconds, p_value);
            LE_STREAM_TO_UINT8(cb_data.cb_content.read_result.data.current_time.day_of_week, p_value);
            LE_STREAM_TO_UINT8(cb_data.cb_content.read_result.data.current_time.fractions_256, p_value);
            memcpy(&cb_data.cb_content.read_result.data.current_time.adjust_reason, p_value,
                   sizeof(uint8_t));
        }
    }
    else if (handle == hdl_cache[HDL_CTS_LOCAL_TIME_INFORMATION])
    {
        cb_data.cb_content.read_result.type = CTS_READ_LOCAL_TIME_INFORMATION;

        if (cause == GAP_SUCCESS)
        {
            if (value_size != sizeof(T_CTS_LOCAL_TIME_INFO))
            {
                PROFILE_PRINT_ERROR1("cts_client_read_result_cb: invalid local time information len %d",
                                     value_size);
                return;
            }

            LE_STREAM_TO_UINT8(cb_data.cb_content.read_result.data.local_time_information.time_zone, p_value);
            LE_STREAM_TO_UINT8(cb_data.cb_content.read_result.data.local_time_information.dst_offset, p_value);
        }
    }
    else
    {
        return;
    }

    if (cts_cl_cb)
    {
        (*cts_cl_cb)(cts_cl_id, conn_id, &cb_data);
    }
    return;
}

static T_APP_RESULT cts_client_notify_indicate_cb(uint8_t conn_id, bool notify, uint16_t handle,
                                                  uint16_t value_size, uint8_t *p_value)
{
    T_APP_RESULT app_result = APP_RESULT_SUCCESS;
    T_CTS_CLIENT_CB_DATA cb_data;
    uint16_t *hdl_cache;

    hdl_cache = cts_table[conn_id].hdl_cache;

    if (handle == hdl_cache[HDL_CTS_CURRENT_TIME])
    {
        cb_data.cb_type = CTS_CLIENT_CB_TYPE_NIFY_CURRENT_TIME;
        LE_STREAM_TO_UINT16(cb_data.cb_content.read_result.data.current_time.year, p_value);
        LE_STREAM_TO_UINT8(cb_data.cb_content.read_result.data.current_time.month, p_value);
        LE_STREAM_TO_UINT8(cb_data.cb_content.read_result.data.current_time.day, p_value);
        LE_STREAM_TO_UINT8(cb_data.cb_content.read_result.data.current_time.hours, p_value);
        LE_STREAM_TO_UINT8(cb_data.cb_content.read_result.data.current_time.minutes, p_value);
        LE_STREAM_TO_UINT8(cb_data.cb_content.read_result.data.current_time.seconds, p_value);
        LE_STREAM_TO_UINT8(cb_data.cb_content.read_result.data.current_time.day_of_week, p_value);
        LE_STREAM_TO_UINT8(cb_data.cb_content.read_result.data.current_time.fractions_256, p_value);
        memcpy(&cb_data.cb_content.read_result.data.current_time.adjust_reason, p_value,
               sizeof(uint8_t));
    }
    else
    {
        return APP_RESULT_SUCCESS;
    }
    if (cts_cl_cb)
    {
        app_result = (*cts_cl_cb)(cts_cl_id, conn_id, &cb_data);
    }

    return app_result;
}

static void cts_client_disc_cb(uint8_t conn_id)
{
    PROFILE_PRINT_INFO0("cts_client_disc_cb.");
    memset(&cts_table[conn_id], 0, sizeof(T_CTS_LINK));
    return;
}

bool cts_read_current_time(uint8_t conn_id)
{
    if (conn_id >= cts_link_num)
    {
        PROFILE_PRINT_ERROR1("cts_read_current_time: failed invalid conn_id %d", conn_id);
        return false;
    }
    if (cts_table[conn_id].hdl_cache[HDL_CTS_CURRENT_TIME])
    {
        uint16_t handle = cts_table[conn_id].hdl_cache[HDL_CTS_CURRENT_TIME];
        if (client_attr_read(conn_id, cts_cl_id, handle) == GAP_CAUSE_SUCCESS)
        {
            return true;
        }
    }
    PROFILE_PRINT_ERROR0("cts_read_current_time: false handle = 0");
    return false;
}

bool cts_read_local_time_information(uint8_t conn_id)
{
    if (conn_id >= cts_link_num)
    {
        PROFILE_PRINT_ERROR1("cts_read_local_time_information: failed invalid conn_id %d", conn_id);
        return false;
    }
    if (cts_table[conn_id].hdl_cache[HDL_CTS_LOCAL_TIME_INFORMATION])
    {
        uint16_t handle = cts_table[conn_id].hdl_cache[HDL_CTS_LOCAL_TIME_INFORMATION];
        if (client_attr_read(conn_id, cts_cl_id, handle) == GAP_CAUSE_SUCCESS)
        {
            return true;
        }
    }
    PROFILE_PRINT_ERROR0("cts_read_local_time_information: false handle = 0");
    return false;
}

bool cts_write_notify_indicate(uint8_t conn_id, T_CTS_WRTIE_TYPE write_type)
{
    if (conn_id >= cts_link_num)
    {
        PROFILE_PRINT_ERROR1("cts_write_notify_indicate: failed invalid conn_id %d", conn_id);
        return false;
    }
    switch (write_type)
    {
    case CTS_WRITE_NOTIFY_CURRENT_TIME_ENABLE:
        {
            if (cts_table[conn_id].hdl_cache[HDL_CTS_CURRENT_TIME_CCCD])
            {
                uint16_t handle = cts_table[conn_id].hdl_cache[HDL_CTS_CURRENT_TIME_CCCD];

                uint16_t length = sizeof(uint16_t);
                uint16_t cccd_bits = 1;
                if (client_attr_write(conn_id, cts_cl_id, GATT_WRITE_TYPE_REQ, handle,
                                      length, (uint8_t *)&cccd_bits) == GAP_CAUSE_SUCCESS)
                {
                    cts_table[conn_id].write_notify_value = 1;
                    return true;
                }
            }
            PROFILE_PRINT_ERROR0("cts_write_notify_indicate: false handle = 0");
            return false;
        }

    case CTS_WRITE_NOTIFY_CURRENT_TIME_DISABLE:
        {
            if (cts_table[conn_id].hdl_cache[HDL_CTS_CURRENT_TIME_CCCD])
            {
                uint16_t handle = cts_table[conn_id].hdl_cache[HDL_CTS_CURRENT_TIME_CCCD];
                uint16_t length = sizeof(uint16_t);
                uint16_t cccd_bits = 0;
                if (client_attr_write(conn_id, cts_cl_id, GATT_WRITE_TYPE_REQ, handle,
                                      length, (uint8_t *)&cccd_bits) == GAP_CAUSE_SUCCESS)
                {
                    cts_table[conn_id].write_notify_value = 0;
                    return true;
                }
            }
            PROFILE_PRINT_ERROR0("cts_write_notify_indicate: false handle = 0");
            return false;
        }
    default:
        return false;

    }
}

/**
  * @brief IPS service client callback function pointer.
  */
const T_FUN_CLIENT_CBS cts_cl_cbs =
{
    cts_client_discover_state_cb,   //!< Discovery State callback function pointer
    cts_client_discover_result_cb,  //!< Discovery result callback function pointer
    cts_client_read_result_cb,      //!< Read response callback function pointer
    cts_client_write_result_cb,     //!< Write result callback function pointer
    cts_client_notify_indicate_cb,  //!< Notify Indicate callback function pointer
    cts_client_disc_cb              //!< Link disconnection callback function pointer
};

T_CLIENT_ID cts_add_client(P_FUN_GENERAL_APP_CB app_cb, uint8_t link_num)
{
    uint16_t size;
    if (link_num > CTS_MAX_LINKS)
    {
        PROFILE_PRINT_ERROR1("cts_add_client: invalid link_num %d", link_num);
        return 0xff;
    }
    if (false == client_register_spec_client_cb(&cts_cl_id, &cts_cl_cbs))
    {
        cts_cl_id = CLIENT_PROFILE_GENERAL_ID;
        PROFILE_PRINT_ERROR0("cts_add_client: register fail");
        return cts_cl_id;
    }

    PROFILE_PRINT_INFO1("cts_add_client: client id %d", cts_cl_id);
    cts_cl_cb = app_cb;
    cts_link_num = link_num;
    size = cts_link_num * sizeof(T_CTS_LINK);
    cts_table = os_mem_zalloc(RAM_TYPE_DATA_ON, size);

    return cts_cl_id;
}
