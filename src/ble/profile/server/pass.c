/**
*********************************************************************************************************
*               Copyright(c) 2020, Realtek Semiconductor Corporation. All rights reserved.
**********************************************************************************************************
* @file     pass.c
* @brief    Phone Alert Status Service source file.
* @details  Exposing the phone alert status when in a connection..
* @author   zhangbin_zhang
* @date
* @version  v1.0
*********************************************************************************************************
*/

#include <trace.h>
#include <gap.h>
#include "string.h"
#include "pass.h"
#include "profile_server.h"

#define GATT_UUID_PASS                              0x180E
#define GATT_UUID_PASS_CHAR_ALERT_STATUS            0x2A3F
#define GATT_UUID_PASS_CHAR_RINGER_SETTING          0x2A41
#define GATT_UUID_PASS_CHAR_RINGER_CONTROL_POINT    0x2A40

static P_FUN_SERVER_GENERAL_CB pfn_pass_cb = NULL;

/**< Alert status value. */
uint8_t pass_alert_state = PASS_ALERT_STATUS_NONE_STATE;
/**< Ringer setting value. */
static uint8_t ringer_setting = PASS_RINGER_SILENT;

/**< @brief  profile/service definition.  */
static const T_ATTRIB_APPL pass_attr_tbl[] =
{
    /* <<Primary Service>>, .. 0 */
    {
        (ATTRIB_FLAG_VALUE_INCL | ATTRIB_FLAG_LE),  /* flags     */
        {                                           /* type_value */
            LO_WORD(GATT_UUID_PRIMARY_SERVICE),
            HI_WORD(GATT_UUID_PRIMARY_SERVICE),
            LO_WORD(GATT_UUID_PASS),                /* service UUID */
            HI_WORD(GATT_UUID_PASS)
        },
        UUID_16BIT_SIZE,                            /* bValueLen     */
        NULL,                                       /* p_value_context */
        GATT_PERM_READ                              /* permissions  */
    },

    /* <<Characteristic>> declare, Alert Status, READ and NOTIFY 1 */
    {
        ATTRIB_FLAG_VALUE_INCL,                     /* 1flags */
        {                                           /* type_value */
            LO_WORD(GATT_UUID_CHARACTERISTIC),
            HI_WORD(GATT_UUID_CHARACTERISTIC),
            /* characteristic properties */
            (GATT_CHAR_PROP_READ | GATT_CHAR_PROP_NOTIFY)
            /* characteristic UUID not needed here, is UUID of next attrib. */
        },
        1,                                          /* bValueLen */
        NULL,
        GATT_PERM_READ                              /* permissions */
    },
    /* Alert status value, 2 */
    {
        ATTRIB_FLAG_VALUE_APPL,                     /* flags */
        {                                           /* type_value */
            LO_WORD(GATT_UUID_PASS_CHAR_ALERT_STATUS),
            HI_WORD(GATT_UUID_PASS_CHAR_ALERT_STATUS)
        },
        0,                                          /* bValueLen */
        NULL,
        GATT_PERM_READ                              /* permissions */
    },
    /* client characteristic configuration 3 */
    {
        ATTRIB_FLAG_VALUE_INCL | ATTRIB_FLAG_CCCD_APPL,  /* flags */
        {                                           /* type_value */
            LO_WORD(GATT_UUID_CHAR_CLIENT_CONFIG),
            HI_WORD(GATT_UUID_CHAR_CLIENT_CONFIG),
            /* NOTE: this value has an instantiation for each client, a write to */
            /* this attribute does not modify this default value:                */
            LO_WORD(GATT_CLIENT_CHAR_CONFIG_DEFAULT), /* client char. config. bit field */
            HI_WORD(GATT_CLIENT_CHAR_CONFIG_DEFAULT)
        },
        2,                                          /* bValueLen */
        NULL,
        (GATT_PERM_READ | GATT_PERM_WRITE)          /* permissions */
    },

    /* <<Characteristic>> declare, Ringer Setting, READ and NOTIFY 4 */
    {
        ATTRIB_FLAG_VALUE_INCL,                     /* flags */
        {                                           /* type_value */
            LO_WORD(GATT_UUID_CHARACTERISTIC),
            HI_WORD(GATT_UUID_CHARACTERISTIC),
            /* characteristic properties */
            (GATT_CHAR_PROP_READ | GATT_CHAR_PROP_NOTIFY)
            /* characteristic UUID not needed here, is UUID of next attrib. */
        },
        1,                                          /* bValueLen */
        NULL,
        GATT_PERM_READ                              /* permissions */
    },
    /* Ringer setting value 5 */
    {
        ATTRIB_FLAG_VALUE_APPL,                     /* flags */
        {                                           /* type_value */
            LO_WORD(GATT_UUID_PASS_CHAR_RINGER_SETTING),
            HI_WORD(GATT_UUID_PASS_CHAR_RINGER_SETTING)
        },
        0,                                          /* bValueLen */
        NULL,
        GATT_PERM_READ                              /* permissions */
    },
    /* client characteristic configuration 6 */
    {
        ATTRIB_FLAG_VALUE_INCL | ATTRIB_FLAG_CCCD_APPL,  /* flags */
        {                                           /* type_value */
            LO_WORD(GATT_UUID_CHAR_CLIENT_CONFIG),
            HI_WORD(GATT_UUID_CHAR_CLIENT_CONFIG),
            /* NOTE: this value has an instantiation for each client, a write to */
            /* this attribute does not modify this default value:                */
            LO_WORD(GATT_CLIENT_CHAR_CONFIG_DEFAULT), /* client char. config. bit field */
            HI_WORD(GATT_CLIENT_CHAR_CONFIG_DEFAULT)
        },
        2,                                          /* bValueLen */
        NULL,
        (GATT_PERM_READ | GATT_PERM_WRITE)          /* permissions */
    },

    /* <<Characteristic>> declare, Ringer Control Point, WRITE WITHOUT RESPONSE 7 */
    {
        ATTRIB_FLAG_VALUE_INCL,                     /* flags */
        {                                           /* type_value */
            LO_WORD(GATT_UUID_CHARACTERISTIC),
            HI_WORD(GATT_UUID_CHARACTERISTIC),
            (GATT_CHAR_PROP_WRITE_NO_RSP)           /* characteristic properties */
            /* characteristic UUID not needed here, is UUID of next attrib. */
        },
        1,                                          /* bValueLen */
        NULL,
        GATT_PERM_READ                              /* permissions */
    },
    /* Ringer setting value 8*/
    {
        ATTRIB_FLAG_VALUE_APPL,                     /* flags */
        {                                           /* type_value */
            LO_WORD(GATT_UUID_PASS_CHAR_RINGER_CONTROL_POINT),
            HI_WORD(GATT_UUID_PASS_CHAR_RINGER_CONTROL_POINT)
        },
        0,                                          /* bValueLen */
        NULL,
        GATT_PERM_WRITE                              /* permissions */
    }
};

/**< Table size. */
const static uint16_t pass_attr_tbl_size = sizeof(pass_attr_tbl);

/**
  * @brief  Set service related data from application.
  *
  * @param[in] param_type            parameter type to set.
  * @param[in] len                   value length to be set.
  * @param[in] p_value             value to set.
  * @return parameter set result.
  * @retval 0 false
  * @retval 1 true
  */
bool pass_set_parameter(T_PASS_PARAM_TYPE param_type, uint16_t len, void *p_value)
{
    bool ret = true;

    switch (param_type)
    {
    case PASS_SERVICE_PARAM_ALERT_STATUS:
        {
            if (len != sizeof(uint8_t))
            {
                ret = false;
            }
            else
            {
                pass_alert_state = *((uint8_t *)p_value);
            }
        }
        break;

    case PASS_SERVICE_PARAM_RINGER_SETTING:
        {
            if (len != sizeof(uint8_t))
            {
                ret = false;
            }
            else
            {
                ringer_setting = *((uint8_t *)p_value);
            }
        }
        break;

    default:
        {
            ret = false;
        }
        break;
    }

    if (!ret)
    {
        PROFILE_PRINT_ERROR1("pass parameter set failed: %d\n", param_type);
    }

    return ret;
}

/**
 * @brief read characteristic data from service.
 *
 * @param service_id          ServiceID of characteristic data.
 * @param attrib_index        Attribute index of getting characteristic data.
 * @param offset              Used for Blob Read.
 * @param p_length            length of getting characteristic data.
 * @param pp_value            data got from service.
 * @return Profile procedure result
*/
T_APP_RESULT  pass_attr_read_cb(uint8_t conn_id, T_SERVER_ID service_id,
                                uint16_t attrib_index, uint16_t offset, uint16_t *p_length, uint8_t **pp_value)
{
    T_APP_RESULT  cause  = APP_RESULT_SUCCESS;
    T_PASS_CALLBACK_DATA callback_data;

    callback_data.msg_type = SERVICE_CALLBACK_TYPE_READ_CHAR_VALUE;
    callback_data.conn_id = conn_id;

    PROFILE_PRINT_INFO2("pass_attr_read_cb: conn_id %d, attrib_index %d", conn_id, attrib_index);

    switch (attrib_index)
    {
    case GATT_SVC_PASS_CHAR_ALERT_STATUS_INDEX:
        {
            callback_data.msg_data.read_value_index = GATT_SVC_PASS_CHAR_ALERT_STATUS_INDEX;

            cause = pfn_pass_cb(service_id, (void *)&callback_data);
            *pp_value = (uint8_t *)&pass_alert_state;
            *p_length = sizeof(pass_alert_state);
        }
        break;

    case GATT_SVC_PASS_CHAR_RINGER_SETTING_INDEX:
        {
            callback_data.msg_data.read_value_index = GATT_SVC_PASS_CHAR_RINGER_SETTING_INDEX;

            cause = pfn_pass_cb(service_id, (void *)&callback_data);
            *pp_value = (uint8_t *)&ringer_setting;
            *p_length = sizeof(ringer_setting);

        }
        break;

    default:
        {
            cause = APP_RESULT_ATTR_NOT_FOUND;
        }
        break;
    }

    return (cause);
}

/**
 * @brief write characteristic data from service.
 *
 * @param conn_id
 * @param service_id        ServiceID to be written.
 * @param attrib_index      Attribute index of characteristic.
 * @param length            length of value to be written.
 * @param p_value           value to be written.
 * @return Profile procedure result
*/
T_APP_RESULT pass_attr_write_cb(uint8_t conn_id, T_SERVER_ID service_id,
                                uint16_t attrib_index, T_WRITE_TYPE write_type, uint16_t length, uint8_t *p_value,
                                P_FUN_WRITE_IND_POST_PROC *p_write_ind_post_proc)
{
    T_APP_RESULT  cause = APP_RESULT_SUCCESS;
    T_PASS_CALLBACK_DATA callback_data;
    PROFILE_PRINT_INFO3("pass_attr_write_cb: conn_id %d, attrib_index %d, length %d",
                        conn_id, attrib_index, length);

    if (p_value == NULL)
    {
        cause  = APP_RESULT_INVALID_VALUE_SIZE;
        return cause;
    }

    switch (attrib_index)
    {
    case GATT_SVC_PASS_CHAR_RINGER_CONTROL_POINT_INDEX:
        {
            callback_data.msg_type = SERVICE_CALLBACK_TYPE_WRITE_CHAR_VALUE;
            callback_data.conn_id = conn_id;
            callback_data.msg_data.write.write_index = GATT_SVC_PASS_CHAR_RINGER_CONTROL_POINT_INDEX;
            callback_data.msg_data.write.opcode = p_value[0];
        }
        break;

    default:
        {
            cause = APP_RESULT_ATTR_NOT_FOUND;
        }
        break;
    }

    if (pfn_pass_cb && (cause == APP_RESULT_SUCCESS))
    {
        pfn_pass_cb(service_id, (void *)&callback_data);
    }

    return cause;
}

/**
 * @brief update CCCD bits from stack.
 *
 * @param conn_id           connection id.
 * @param service_id          Service ID.
 * @param index          Attribute index of characteristic data.
 * @param cccbits         CCCD bits from stack.
 * @return None
*/
void pass_cccd_update_cb(uint8_t conn_id, T_SERVER_ID service_id, uint16_t index, uint16_t cccbits)
{
    bool is_handled = false;

    T_PASS_CALLBACK_DATA callback_data;
    callback_data.conn_id = conn_id;
    callback_data.msg_type = SERVICE_CALLBACK_TYPE_INDIFICATION_NOTIFICATION;

    PROFILE_PRINT_INFO3("pass_cccd_update_cb: conn_id %d, index %d, cccbits 0x%x",
                        conn_id, index, cccbits);
    switch (index)
    {
    case GATT_SVC_PASS_CHAR_ALERT_STATUS_CCCD_INDEX:
        {
            if (cccbits & GATT_CLIENT_CHAR_CONFIG_NOTIFY)
            {
                // Enable Notification
                callback_data.msg_data.notification_indication_index = PASS_NOTIFY_INDICATE_ALERT_STATUS_ENABLE;
            }
            else
            {
                // Disable Notification
                callback_data.msg_data.notification_indication_index = PASS_NOTIFY_INDICATE_ALERT_STATUS_DISABLE;
            }
            is_handled =  true;
        }
        break;

    case GATT_SVC_PASS_CHAR_RINGER_SETTING_CCCD_INDEX:
        {
            if (cccbits & GATT_CLIENT_CHAR_CONFIG_NOTIFY)
            {
                // Enable Indication
                callback_data.msg_data.notification_indication_index = PASS_NOTIFY_RINGER_SETTING_STATUS_ENABLE;
            }
            else
            {
                // Disable Indication
                callback_data.msg_data.notification_indication_index = PASS_NOTIFY_RINGER_SETTING_STATUS_DISABLE;
            }
            is_handled =  true;
        }
        break;

    default:
        break;
    }
    /* Notify Application. */
    if (pfn_pass_cb && (is_handled == true))
    {
        pfn_pass_cb(service_id, (void *)&callback_data);
    }
}

/**
  * @brief send notification of phone alert notify characteristic value.
  *
  * @param[in] conn_id           connection id
  * @param[in] service_id        service ID of service.
  * @param[in] p_value           characteristic value to notify
  * @param[in] length            characteristic value length to notify
  * @return notification action result
  * @retval 1 true
  * @retval 0 false
  */
bool pass_send_phone_alert_notify(uint8_t conn_id, T_SERVER_ID service_id, void *p_value,
                                  uint16_t length)
{
    return server_send_data(conn_id, service_id, GATT_SVC_PASS_CHAR_ALERT_STATUS_INDEX, p_value,
                            length,
                            GATT_PDU_TYPE_NOTIFICATION);
}

/**
  * @brief send notification of ringer setting notify characteristic value.
  *
  * @param[in] conn_id           connection id
  * @param[in] service_id        service ID of service.
  * @param[in] p_value           characteristic value to notify
  * @param[in] length            characteristic value length to notify
  * @return notification action result
  * @retval 1 true
  * @retval 0 false
  */
bool pass_send_ringer_setting_notify(uint8_t conn_id, T_SERVER_ID service_id, void *p_value,
                                     uint16_t length)
{
    return server_send_data(conn_id, service_id, GATT_SVC_PASS_CHAR_RINGER_SETTING_INDEX, p_value,
                            length,
                            GATT_PDU_TYPE_NOTIFICATION);
}

/**
 * @brief PASS Service Callbacks.
*/
const T_FUN_GATT_SERVICE_CBS pass_service_cbs =
{
    pass_attr_read_cb,  // Read callback function pointer
    pass_attr_write_cb, // Write callback function pointer
    pass_cccd_update_cb // CCCD update callback function pointer
};

/**
  * @brief Add simple BLE service to the BLE stack database.
  *
  * @param[in]   p_func  Callback when service attribute was read, write or cccd update.
  * @return Service id generated by the BLE stack: @ref T_SERVER_ID.
  * @retval 0xFF Operation failure.
  * @retval others Service id assigned by stack.
  *
  */
T_SERVER_ID pass_add_service(void *p_func)
{
    T_SERVER_ID pass_service_id;
    if (false == server_add_service(&pass_service_id,
                                    (uint8_t *)pass_attr_tbl,
                                    pass_attr_tbl_size,
                                    pass_service_cbs))
    {
        PROFILE_PRINT_ERROR0("pass_add_service: fail");
        pass_service_id = 0xff;
        return pass_service_id;
    }

    pfn_pass_cb = (P_FUN_SERVER_GENERAL_CB)p_func;
    return pass_service_id;
}

