/**
*********************************************************************************************************
*               Copyright(c) 2017, Realtek Semiconductor Corporation. All rights reserved.
**********************************************************************************************************
* @file     ans.c
* @brief    Alert Notification Service source file.
* @details  Interfaces to access Alert Notification Service.
* @author
* @date
* @version  v1.0
*********************************************************************************************************
*/
#include "string.h"
#include "trace.h"
#include "profile_server.h"
#include "ans.h"

/********************************************************************************************************
* local static variables defined here, only used in this source file.
********************************************************************************************************/

#define GATT_SVC_ANS_SUPPORTED_NEW_ALERT_CATEGORY_INDEX                     2
#define GATT_SVC_ANS_NEW_ALERT_INDEX                                        4
#define GATT_SVC_ANS_NEW_ALERT_CCCD_INDEX                                   5
#define GATT_SVC_ANS_SUPPORTED_UNREAD_ALERT_CATEGORY_INDEX                  7
#define GATT_SVC_ANS_UNREAD_ALERT_STATUS_INDEX                              9
#define GATT_SVC_ANS_UNREAD_ALERT_STATUS_CCCD_INDEX                         10
#define GATT_SVC_ANS_ALERT_NOTIFICATION_CONTROL_POINT_INDEX                 12


static T_ANS_NEW_ALERT new_alert = {ANS_CATEGORY_ID_RFU};
static T_ANS_UNREAD_ALERT_STATUS unread_alert_status = {ANS_CATEGORY_ID_RFU};
static T_ANS_CATEGORY_ID_BIT_MASK new_alert_category = {0};
static T_ANS_CATEGORY_ID_BIT_MASK unread_alert_category = {0};
static T_ANS_NOTIFY_INDICATE_FLAG ans_notify_indicate_flag = {0};

/**<  Function pointer used to send event to application from pxp profile. */
/**<  Initiated in PXP_AddService. */
static P_FUN_SERVER_GENERAL_CB pfn_ans_cb = NULL;

/**< @brief  profile/service definition.  */
static const T_ATTRIB_APPL ans_attr_tbl[] =
{
    /*----------------- Alert Notification Service -------------------*/
    /* <<Primary Service>>, .. */
    {
        (ATTRIB_FLAG_VALUE_INCL | ATTRIB_FLAG_LE),   /* flags     */
        {                                           /* type_value */
            LO_WORD(GATT_UUID_PRIMARY_SERVICE),
            HI_WORD(GATT_UUID_PRIMARY_SERVICE),
            LO_WORD(GATT_UUID_ALERT_NOTIFICATION),              /* service UUID */
            HI_WORD(GATT_UUID_ALERT_NOTIFICATION)
        },
        UUID_16BIT_SIZE,                            /* bValueLen     */
        NULL,                                       /* p_value_context */
        GATT_PERM_READ                              /* permissions  */
    },

    /* <<Characteristic>>, .. */
    {
        ATTRIB_FLAG_VALUE_INCL,                     /* flags */
        {                                           /* type_value */
            LO_WORD(GATT_UUID_CHARACTERISTIC),
            HI_WORD(GATT_UUID_CHARACTERISTIC),
            GATT_CHAR_PROP_READ
            /* characteristic UUID not needed here, is UUID of next attrib. */
        },
        1,                                          /* bValueLen */
        NULL,
        GATT_PERM_READ                              /* permissions */
    },
    /* Supported New Alert Category */
    {
        ATTRIB_FLAG_VALUE_APPL,                     /* flags */
        {                                           /* type_value */
            LO_WORD(GATT_UUID_CHAR_SUPPORTED_NEW_ALERT_CATEGORY),
            HI_WORD(GATT_UUID_CHAR_SUPPORTED_NEW_ALERT_CATEGORY)
        },
        0,                                          /* bValueLen */
        NULL,
        GATT_PERM_READ                              /* permissions */
    },

    /* <<Characteristic>>, .. */
    {
        ATTRIB_FLAG_VALUE_INCL,                     /* flags */
        {                                           /* type_value */
            LO_WORD(GATT_UUID_CHARACTERISTIC),
            HI_WORD(GATT_UUID_CHARACTERISTIC),
            GATT_CHAR_PROP_NOTIFY
            /* characteristic UUID not needed here, is UUID of next attrib. */
        },
        1,                                          /* bValueLen */
        NULL,
        GATT_PERM_READ                              /* permissions */
    },
    /* New Alert */
    {
        ATTRIB_FLAG_VALUE_APPL,                     /* flags */
        {                                           /* type_value */
            LO_WORD(GATT_UUID_CHAR_NEW_ALERT),
            HI_WORD(GATT_UUID_CHAR_NEW_ALERT)
        },
        0,                                          /* bValueLen */
        NULL,
        GATT_PERM_NOTIF_IND                              /* permissions */
    },
    /* client characteristic configuration */
    {
        ATTRIB_FLAG_VALUE_INCL | ATTRIB_FLAG_CCCD_APPL,                   /* flags */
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

    /* <<Characteristic>>, .. */
    {
        ATTRIB_FLAG_VALUE_INCL,                     /* flags */
        {                                           /* type_value */
            LO_WORD(GATT_UUID_CHARACTERISTIC),
            HI_WORD(GATT_UUID_CHARACTERISTIC),
            GATT_CHAR_PROP_READ
            /* characteristic UUID not needed here, is UUID of next attrib. */
        },
        1,                                          /* bValueLen */
        NULL,
        GATT_PERM_READ                              /* permissions */
    },
    /* Supported Unread Alert Category */
    {
        ATTRIB_FLAG_VALUE_APPL,                     /* flags */
        {                                           /* type_value */
            LO_WORD(GATT_UUID_CHAR_SUPPORTED_UNREAD_ALERT_CATEGORY),
            HI_WORD(GATT_UUID_CHAR_SUPPORTED_UNREAD_ALERT_CATEGORY)
        },
        0,                                          /* bValueLen */
        NULL,
        GATT_PERM_READ                              /* permissions */
    },

    /* <<Characteristic>>, .. */
    {
        ATTRIB_FLAG_VALUE_INCL,                     /* flags */
        {                                           /* type_value */
            LO_WORD(GATT_UUID_CHARACTERISTIC),
            HI_WORD(GATT_UUID_CHARACTERISTIC),
            GATT_CHAR_PROP_NOTIFY
            /* characteristic UUID not needed here, is UUID of next attrib. */
        },
        1,                                          /* bValueLen */
        NULL,
        GATT_PERM_READ                              /* permissions */
    },
    /* Unread Alert Status */
    {
        ATTRIB_FLAG_VALUE_APPL,                     /* flags */
        {                                           /* type_value */
            LO_WORD(GATT_UUID_CHAR_UNREAD_ALERT_STATUS),
            HI_WORD(GATT_UUID_CHAR_UNREAD_ALERT_STATUS)
        },
        0,                                          /* bValueLen */
        NULL,
        GATT_PERM_NOTIF_IND                              /* permissions */
    },
    /* client characteristic configuration */
    {
        ATTRIB_FLAG_VALUE_INCL | ATTRIB_FLAG_CCCD_APPL,                   /* flags */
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

    /* <<Characteristic>>, .. */
    {
        ATTRIB_FLAG_VALUE_INCL,                     /* flags */
        {                                           /* type_value */
            LO_WORD(GATT_UUID_CHARACTERISTIC),
            HI_WORD(GATT_UUID_CHARACTERISTIC),
            GATT_CHAR_PROP_WRITE
            /* characteristic UUID not needed here, is UUID of next attrib. */
        },
        1,                                          /* bValueLen */
        NULL,
        GATT_PERM_READ                              /* permissions */
    },
    /* Alert Notification Control Point */
    {
        ATTRIB_FLAG_VALUE_APPL,                     /* flags */
        {                                           /* type_value */
            LO_WORD(GATT_UUID_CHAR_ALERT_NOTIFICATION_CONTROL_POINT),
            HI_WORD(GATT_UUID_CHAR_ALERT_NOTIFICATION_CONTROL_POINT)
        },
        0,                                          /* bValueLen */
        NULL,
        GATT_PERM_WRITE                              /* permissions */
    }
};
/**< @brief  Alert Notification Service size definition.  */
const static uint16_t ans_attr_tbl_size = sizeof(ans_attr_tbl);

bool ans_cp_check_cmd_cat(T_ANS_CONTROL_POINT ans_cp)
{
    bool ret = false;

    switch (ans_cp.command_id)
    {
    case ANS_CP_CMD_ENABLE_NEW_INCOMING_ALERT_NOTIF:
    case ANS_CP_CMD_DISABLE_NEW_INCOMING_ALERT_NOTIF:
    case ANS_CP_CMD_NOTIFY_NEW_INCOMING_ALERT_IMT:
        {
            if (ans_notify_indicate_flag.ans_new_alert_notify_enable)
            {
                if ((ans_cp.category_id == ANS_CATEGORY_ID_ALL_SUPPORT) ||
                    (new_alert.category_id == ans_cp.category_id))
                {
                    if (ans_cp.command_id == ANS_CP_CMD_NOTIFY_NEW_INCOMING_ALERT_IMT)
                    {
                        ret = true;
                    }
                }
            }
        }
        break;

    case ANS_CP_CMD_ENABLE_UNREAD_CATEGORY_STATUS_NOTIF:
    case ANS_CP_CMD_DISABLE_UNREAD_CATEGORY_STATUS_NOTIF:
    case ANS_CP_CMD_NOTIFY_UNREAD_CATEGORY_STATUS_IMT:
        {
            if (ans_notify_indicate_flag.ans_unread_alert_status_notify_enable)
            {
                if ((ans_cp.category_id == ANS_CATEGORY_ID_ALL_SUPPORT) ||
                    (unread_alert_status.category_id == ans_cp.category_id))
                {
                    if (ans_cp.command_id == ANS_CP_CMD_NOTIFY_UNREAD_CATEGORY_STATUS_IMT)
                    {
                        ret = true;
                    }
                }
            }
        }
        break;

    default:
        PROFILE_PRINT_INFO2("ans_cp_check_cmd_cat: command_id %d, category_id %d", ans_cp.command_id,
                            ans_cp.category_id);
        break;
    }

    return ret;
}

/**
 * @brief       Set a Alert Notification Service parameter.
 *
 *              NOTE: You can call this function with a Alert Notification Service parameter type and it will set the
 *                      Alert Notification Service parameter.  Alert Notification Service parameters are defined in @ref T_ANS_PARAM_TYPE.
 *                      If the "len" field sets to the size of a "uint16_t" ,the
 *                      "p_value" field must point to a data with type of "uint16_t".
 *
 * @param[in]   param_type   Alert Notification Service parameter type: @ref T_ANS_PARAM_TYPE
 * @param[in]   length       Length of data to write
 * @param[in]   p_value Pointer to data to write.  This is dependent on
 *                      the parameter type and WILL be cast to the appropriate
 *                      data type (For example: if data type of param is uint16_t, p_value will be cast to
 *                      pointer of uint16_t).
 *
 * @return Operation result.
 * @retval true Operation success.
 * @retval false Operation failure.
 */
bool ans_set_parameter(T_ANS_PARAM_TYPE param_type, uint8_t length, void *p_value)
{
    bool ret = true;

    switch (param_type)
    {
    default:
        {
            ret = false;
            PROFILE_PRINT_ERROR1("ans_set_parameter: unknown param_type 0x%02x", param_type);
        }
        break;

    case ANS_PARAM_DISC_CLEAR:
        {
            ans_notify_indicate_flag.ans_new_alert_notify_enable = 0;
            ans_notify_indicate_flag.ans_unread_alert_status_notify_enable = 0;
        }
        break;

    case ANS_PARAM_NEW_ALERT_CATEGORY:
        {
            if (length != sizeof(T_ANS_CATEGORY_ID_BIT_MASK))
            {
                goto error;
            }
            else
            {
                memcpy(&new_alert_category, p_value, length);
            }
        }
        break;

    case ANS_PARAM_UNREAD_ALERT_CATEGORY:
        {
            if (length != sizeof(T_ANS_CATEGORY_ID_BIT_MASK))
            {
                goto error;
            }
            else
            {
                memcpy(&unread_alert_category, p_value, length);
            }
        }
        break;

    case ANS_PARAM_NEW_ALERT:
        {
            if (length != sizeof(T_ANS_NEW_ALERT))
            {
                goto error;
            }
            else
            {
                T_ANS_NEW_ALERT *p_alert_value = (T_ANS_NEW_ALERT *)p_value;
                new_alert.category_id = p_alert_value->category_id;
                new_alert.number_of_new_alert = p_alert_value->number_of_new_alert;
                memcpy(new_alert.text_str_info, p_alert_value->text_str_info, 18);
            }
        }
        break;

    case ANS_PARAM_UNREAD_ALERT_STATUS:
        {
            if (length != sizeof(T_ANS_UNREAD_ALERT_STATUS))
            {
                goto error;
            }
            else
            {
                T_ANS_UNREAD_ALERT_STATUS *p_alert_value = (T_ANS_UNREAD_ALERT_STATUS *)p_value;
                unread_alert_status.category_id = p_alert_value->category_id;
                unread_alert_status.unread_count = p_alert_value->unread_count;
            }
        }
        break;
    }

    return ret;

error:
    ret = false;
    PROFILE_PRINT_ERROR1("ans_set_parameter: invalid value length 0x%02x", length);
    return ret;
}

/**
 * @brief       Send ANS new alert notification data .
 *
 * @param[in]   conn_id  Connection id.
 * @param[in]   service_id  Service id.
 * @return Operation result.
 * @retval true Operation success.
 * @retval false Operation failure.
 */
bool ans_new_alert_notify(uint8_t conn_id, uint8_t service_id)
{
    return server_send_data(conn_id, service_id, GATT_SVC_ANS_NEW_ALERT_INDEX, (uint8_t *)&new_alert,
                            sizeof(new_alert), GATT_PDU_TYPE_NOTIFICATION);
}

/**
 * @brief       Send ANS unread category status notification data .
 *
 * @param[in]   conn_id  Connection id.
 * @param[in]   service_id  Service id.
 * @return Operation result.
 * @retval true Operation success.
 * @retval false Operation failure.
 */
bool ans_unread_category_status_notify(uint8_t conn_id, uint8_t service_id)
{
    return server_send_data(conn_id, service_id, GATT_SVC_ANS_UNREAD_ALERT_STATUS_INDEX,
                            (uint8_t *)&unread_alert_status,
                            sizeof(unread_alert_status), GATT_PDU_TYPE_NOTIFICATION);
}

/**
 * @brief read characteristic data from service.
 *
 * @param conn_id           Connection ID.
 * @param service_id        ServiceID to be read.
 * @param attrib_index      Attribute index of getting characteristic data.
 * @param offset            Offset of characteristic to be read.
 * @param p_length          Length of getting characteristic data.
 * @param pp_value          Pointer to pointer of characteristic value to be read.
 * @return T_APP_RESULT
*/
T_APP_RESULT ans_attr_read_cb(uint8_t conn_id, T_SERVER_ID service_id, uint16_t attrib_index,
                              uint16_t offset, uint16_t *p_length, uint8_t **pp_value)
{
    T_APP_RESULT cause = APP_RESULT_SUCCESS;
    *p_length = 0;

    PROFILE_PRINT_INFO2("ans_attr_read_cb: attrib_index %d offset %d", attrib_index, offset);

    switch (attrib_index)
    {
    default:
        {
            PROFILE_PRINT_ERROR0("ans_attr_read_cb: unknown attrib_index");
            cause  = APP_RESULT_ATTR_NOT_FOUND;
        }
        break;

    case GATT_SVC_ANS_SUPPORTED_NEW_ALERT_CATEGORY_INDEX:
        {
            T_ANS_CALLBACK_DATA callback_data;
            callback_data.msg_type = SERVICE_CALLBACK_TYPE_READ_CHAR_VALUE;
            callback_data.conn_id = conn_id;
            callback_data.msg_data.read_value_index = ANS_READ_SUPPORTED_NEW_ALERT_CATEGORY_INDEX;
            cause = pfn_ans_cb(service_id, (void *)&callback_data);

            if (offset == 0)
            {
                *pp_value = (uint8_t *)&new_alert_category;
                *p_length = sizeof(new_alert_category);
            }
        }
        break;

    case GATT_SVC_ANS_SUPPORTED_UNREAD_ALERT_CATEGORY_INDEX:
        {
            T_ANS_CALLBACK_DATA callback_data;
            callback_data.msg_type = SERVICE_CALLBACK_TYPE_READ_CHAR_VALUE;
            callback_data.conn_id = conn_id;
            callback_data.msg_data.read_value_index = ANS_READ_SUPPORTED_UNREAD_ALERT_CATEGORY_INDEX;
            cause = pfn_ans_cb(service_id, (void *)&callback_data);

            if (offset == 0)
            {
                *pp_value = (uint8_t *)&unread_alert_category;
                *p_length = sizeof(unread_alert_category);
            }
        }
        break;
    }

    return (cause);
}

static void ans_cp_write_ind_post_proc(uint8_t conn_id, T_SERVER_ID service_id,
                                       uint16_t attrib_index, uint16_t write_length, uint8_t *p_value)
{
    PROFILE_PRINT_INFO2("ans_cp_write_ind_post_proc = %d, length = %x", attrib_index, write_length);

    T_ANS_CONTROL_POINT ans_cp = {ANS_CP_CMD_RFU};
    memcpy(&ans_cp.command_id, p_value, 1);

    if (ans_cp.command_id == ANS_CP_CMD_NOTIFY_NEW_INCOMING_ALERT_IMT)
    {
        ans_new_alert_notify(conn_id, service_id);
    }
    else if (ans_cp.command_id == ANS_CP_CMD_NOTIFY_UNREAD_CATEGORY_STATUS_IMT)
    {
        ans_unread_category_status_notify(conn_id, service_id);
    }
}
/**
  * @brief write characteristic data from service.
  *
  * @param[in] conn_id          Connection id.
  * @param[in] service_id       ServiceID to be written.
  * @param[in] attrib_index     Attribute index of characteristic.
  * @param[in] length           Length of value to be written.
  * @param p_value              Value to be written.
  * @return Profile procedure result
  */
T_APP_RESULT ans_attr_write_cb(uint8_t conn_id, T_SERVER_ID service_id, uint16_t attrib_index,
                               T_WRITE_TYPE write_type, uint16_t length, uint8_t *p_value,
                               P_FUN_WRITE_IND_POST_PROC *p_write_ind_post_proc)
{
    T_APP_RESULT cause = APP_RESULT_SUCCESS;

    PROFILE_PRINT_INFO2("ans_attr_write_cb attrib_index = %d, length = %x", attrib_index, length);

    switch (attrib_index)
    {
    case GATT_SVC_ANS_ALERT_NOTIFICATION_CONTROL_POINT_INDEX:
        {
            /* Attribute value has variable size, make sure written value size is valid. */
            if ((length != sizeof(T_ANS_CONTROL_POINT)) || (p_value == NULL))
            {
                cause = APP_RESULT_INVALID_VALUE_SIZE;
                break;
            }

            T_ANS_CONTROL_POINT ans_cp = {ANS_CP_CMD_RFU};

            memcpy(&ans_cp.command_id, p_value, 1);
            memcpy(&ans_cp.category_id, &p_value[1], 1);
            if ((ans_cp.command_id > ANS_CP_CMD_NOTIFY_UNREAD_CATEGORY_STATUS_IMT) ||
                ((ans_cp.category_id > ANS_CATEGORY_ID_INSTANT_MESSAGE) &&
                 (ans_cp.category_id < ANS_CATEGORY_ID_ALL_SUPPORT)))
            {
                cause = (T_APP_RESULT)ANS_ERR_COMMAND_NOT_SUPPORTED;
                break;
            }

            bool send_notify = ans_cp_check_cmd_cat(ans_cp);
            if (send_notify)
            {
                *p_write_ind_post_proc = ans_cp_write_ind_post_proc;
            }

            T_ANS_CALLBACK_DATA callback_data;
            callback_data.msg_type = SERVICE_CALLBACK_TYPE_WRITE_CHAR_VALUE;
            callback_data.conn_id = conn_id;
            callback_data.msg_data.write.command_id = ans_cp.command_id;
            callback_data.msg_data.write.category_id = ans_cp.category_id;
            cause = pfn_ans_cb(service_id, (void *)&callback_data);
        }
        break;

    default:
        {
            PROFILE_PRINT_ERROR1("ans_attr_write_cb attribIndex = %d not found", attrib_index);
            cause  = APP_RESULT_ATTR_NOT_FOUND;
        }
        break;
    }

    return cause;
}

/**
 * @brief update CCCD bits from the Host.
 *
 * @param conn_id           Connection ID.
 * @param service_id        Service ID.
 * @param index             Attribute index of characteristic data.
 * @param ccc_bits          CCCD bits from the Host.
 * @return None
*/
void ans_cccd_update_cb(uint8_t conn_id, T_SERVER_ID service_id, uint16_t index, uint16_t ccc_bits)
{
    T_ANS_CALLBACK_DATA callback_data = {0};
    callback_data.msg_type = SERVICE_CALLBACK_TYPE_INDIFICATION_NOTIFICATION;
    callback_data.conn_id = conn_id;
    bool handle = true;
    PROFILE_PRINT_INFO2("ans_cccd_update_cb: index %d ccc_bits 0x%04x", index, ccc_bits);

    switch (index)
    {
    default:
        {
            handle = false;
            break;
        }

    case GATT_SVC_ANS_NEW_ALERT_CCCD_INDEX:
        {
            if (ccc_bits & GATT_CLIENT_CHAR_CONFIG_NOTIFY)
            {
                // Enable Notification
                callback_data.msg_data.notification_indification_index = ANS_NOTIFY_ENABLE_NEW_ALERT_CCCD_INDEX;
                ans_notify_indicate_flag.ans_new_alert_notify_enable = 1;
            }
            else
            {
                // Disable Notification
                callback_data.msg_data.notification_indification_index = ANS_NOTIFY_DISABLE_NEW_ALERT_CCCD_INDEX;
                ans_notify_indicate_flag.ans_new_alert_notify_enable = 0;
            }
        }
        break;

    case GATT_SVC_ANS_UNREAD_ALERT_STATUS_CCCD_INDEX:
        {
            if (ccc_bits & GATT_CLIENT_CHAR_CONFIG_NOTIFY)
            {
                // Enable Notification
                callback_data.msg_data.notification_indification_index =
                    ANS_NOTIFY_ENABLE_UNREAD_ALERT_STATUS_CCCD_INDEX;
                ans_notify_indicate_flag.ans_unread_alert_status_notify_enable = 1;
            }
            else
            {
                // Disable Notification
                callback_data.msg_data.notification_indification_index =
                    ANS_NOTIFY_DISABLE_UNREAD_ALERT_STATUS_CCCD_INDEX;
                ans_notify_indicate_flag.ans_unread_alert_status_notify_enable = 0;
            }
        }
        break;
    }

    if (pfn_ans_cb && (handle == true))
    {
        pfn_ans_cb(service_id, (void *)&callback_data);
    }

    return;
}

/**
 * @brief ANS Service Callbacks.
*/
const T_FUN_GATT_SERVICE_CBS ans_cbs =
{
    ans_attr_read_cb,   // Read callback function pointer
    ans_attr_write_cb,  // Write callback function pointer
    ans_cccd_update_cb  // CCCD update callback function pointer
};

/**
  * @brief       Add Alert Notification Service to the Host.
  *
  *
  * @param[in]   p_func  Callback when service attribute was read, write or cccd update.
  * @return Service id generated by the Host: @ref T_SERVER_ID.
  * @retval 0xFF Operation failure.
  * @retval Others Service id assigned by the Host.
  *
  * <b>Example usage</b>
  * \code{.c}
     void profile_init()
     {
         server_init(1);
         ans_id = ans_add_service(app_handle_profile_message);
     }
  * \endcode
  */
T_SERVER_ID ans_add_service(void *p_func)
{
    T_SERVER_ID service_id = 0xff;
    if (false == server_add_service(&service_id,
                                    (uint8_t *)ans_attr_tbl,
                                    ans_attr_tbl_size,
                                    ans_cbs))
    {
        PROFILE_PRINT_ERROR1("ans_add_service: service_id %d", service_id);
        service_id = 0xff;
    }
    pfn_ans_cb = (P_FUN_SERVER_GENERAL_CB)p_func;
    return service_id;
}

