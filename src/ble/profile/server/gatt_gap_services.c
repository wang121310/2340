/**
*********************************************************************************************************
*               Copyright(c) 2014, Realtek Semiconductor Corporation. All rights reserved.
**********************************************************************************************************
* @file     gap_service.c
* @brief    GAP service source file.
* @details  Interfaces to access GAP and GATT services.
* @author   jane
* @date     2015-5-12
* @version  v0.1
*********************************************************************************************************
*/
#include "stdint.h"
#include "string.h"
#include "gatt.h"
#include "trace.h"
#include "gatt_gap_services.h"
#if F_BT_LE_5_1_SUPPORT
#include "gap_storage_le_int.h"
#include "gap_link_mgr.h"
#endif

/********************************************************************************************************
* local static variables defined here, only used in this source file.
********************************************************************************************************/

#define GATT_SERV_GATT_SERVICE_CHANGE_INDEX                        2
#define GATT_SERV_GATT_SERVICE_CHANGE_CCCD_INDEX                   (GATT_SERV_GATT_SERVICE_CHANGE_INDEX + 1)

#define GATT_SERV_GAPS_DEVICE_NAME_INDEX                           2 /**< @brief Index for device name chars's value */
#define GATT_SERV_GAPS_APPEARANCE_INDEX                            (GATT_SERV_GAPS_DEVICE_NAME_INDEX + 2) /**< @brief Index for appearance chars's value */
#define GATT_SERV_GAPS_PERIPHERAL_PREFERRED_CONN_PARAM_INDEX       (GATT_SERV_GAPS_APPEARANCE_INDEX + 2) /**< @brief Index for peripheral preferred connection parameters chars's value */


char gap_device_name[GAP_DEVICE_NAME_LEN] = {0};
uint8_t gap_appearance[2] = {0};
uint8_t gap_peripheral_preferred_conn_param[8] = {0};
uint8_t gap_appearance_property = GATT_CHAR_PROP_READ;
uint8_t gap_device_name_property = GATT_CHAR_PROP_READ;

/**<  Function pointer used to send event to application from gap and gatt profile. */
P_FUN_SERVER_GENERAL_CB gap_cb_fun = NULL;
T_SERVER_ID gatt_service_id;
T_SERVER_ID gap_service_id;

/**< @brief  GATT service definition. */
const T_ATTRIB_APPL gatts_attr_table[] =
{
    /*----------------- GATT Service -------------------*/
    /** Primary Service */
    {
        (ATTRIB_FLAG_VALUE_INCL | ATTRIB_FLAG_LE),  /**< flags     */

        {                                           /**< type_value */
            LO_WORD(GATT_UUID_PRIMARY_SERVICE),
            HI_WORD(GATT_UUID_PRIMARY_SERVICE),
            LO_WORD(GATT_UUID_GATT),                 /**< service UUID */
            HI_WORD(GATT_UUID_GATT)
        },
        UUID_16BIT_SIZE,                            /**< bValueLen     */
        NULL,                                       /**< p_value_context */
        GATT_PERM_READ                              /**< permissions  */
    },
    /** Characteristic */
    {
        ATTRIB_FLAG_VALUE_INCL,                     /**< flags */
        {                                           /**< type_value */
            LO_WORD(GATT_UUID_CHARACTERISTIC),
            HI_WORD(GATT_UUID_CHARACTERISTIC),
            GATT_CHAR_PROP_INDICATE           /* characteristic properties */
            /* characteristic UUID not needed here, is UUID of next attrib. */
        },
        1,                                          /**< bValueLen */
        NULL,
        GATT_PERM_READ                              /**< permissions */
    },
    /** characteristic value */
    {
        ATTRIB_FLAG_VALUE_APPL,  /**< flags */
        {                                           /**< type_value */
            LO_WORD(GATT_UUID_CHAR_SERVICE_CHANGED),
            HI_WORD(GATT_UUID_CHAR_SERVICE_CHANGED)
        },
        0,                                          /**< bValueLen = strlen()+1 */
        NULL,
        GATT_PERM_NONE                  /**< permissions */
    },
    /* client characteristic configuration */
    {
        ATTRIB_FLAG_VALUE_INCL | ATTRIB_FLAG_CCCD_APPL,                 /* flags */
        {                                         /* type_value */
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
};

/**< @brief  GAP service definition. */
const T_ATTRIB_APPL gap_serv_attr_table[] =
{
    /*----------------- GAP Service -------------------*/
    /** Primary Service */
    {
        (ATTRIB_FLAG_VALUE_INCL | ATTRIB_FLAG_LE),  /**< flags     */

        {                                           /**< type_value */
            LO_WORD(GATT_UUID_PRIMARY_SERVICE),
            HI_WORD(GATT_UUID_PRIMARY_SERVICE),
            LO_WORD(GATT_UUID_GAP),                 /**< service UUID */
            HI_WORD(GATT_UUID_GAP)
        },
        UUID_16BIT_SIZE,                            /**< bValueLen     */
        NULL,                                       /**< p_value_context */
        GATT_PERM_READ                              /**< permissions  */
    },
    /** Characteristic */
    {
        ATTRIB_FLAG_VOID,                     /**< flags */
        {                                           /**< type_value */
            LO_WORD(GATT_UUID_CHARACTERISTIC),
            HI_WORD(GATT_UUID_CHARACTERISTIC),
            /* characteristic UUID not needed here, is UUID of next attrib. */
        },
        1,                                          /**< bValueLen */
        &gap_device_name_property,
        GATT_PERM_READ                              /**< permissions */
    },
    /** characteristic value */
    {
        (ATTRIB_FLAG_VALUE_APPL | ATTRIB_FLAG_ASCII_Z),  /**< flags */
        {                                           /**< type_value */
            LO_WORD(GATT_UUID_CHAR_DEVICE_NAME),
            HI_WORD(GATT_UUID_CHAR_DEVICE_NAME)
        },
        0,                                          /**< bValueLen = strlen()+1 */
        NULL,
        GATT_PERM_READ | GATT_PERM_WRITE            /**< permissions */
    },
    /** Characteristic */
    {
        ATTRIB_FLAG_VOID,                     /**< flags */
        {                                           /**< type_value */
            LO_WORD(GATT_UUID_CHARACTERISTIC),
            HI_WORD(GATT_UUID_CHARACTERISTIC),
            /* characteristic UUID not needed here, is UUID of next attrib. */
        },
        1,                                          /**< bValueLen */
        &gap_appearance_property,
        GATT_PERM_READ                              /**< permissions */
    },
    /* characteristic value */
    {
        ATTRIB_FLAG_VALUE_APPL,                     /**< flags */
        {                                           /**< type_value */
            LO_WORD(GATT_UUID_CHAR_APPEARANCE),
            HI_WORD(GATT_UUID_CHAR_APPEARANCE),
        },
        0,                                          /**< bValueLen */
        NULL,
        GATT_PERM_READ | GATT_PERM_WRITE            /* permissions */
    },
    /* <<Characteristic>>, .. */
    {
        ATTRIB_FLAG_VALUE_INCL,                     /* flags */
        {                                           /* type_value */
            LO_WORD(GATT_UUID_CHARACTERISTIC),
            HI_WORD(GATT_UUID_CHARACTERISTIC),
            GATT_CHAR_PROP_READ                       /* characteristic properties */
            /* characteristic UUID not needed here, is UUID of next attrib. */
        },
        1,                                          /* bValueLen */
        NULL,
        GATT_PERM_READ                              /* permissions */
    },
    /* characteristic value */   //XXXXMJMJ configurable thru API ???
    {
        ATTRIB_FLAG_VOID,   /* flags */
        {                                           /* type_value */
            LO_WORD(GATT_UUID_CHAR_PER_PREF_CONN_PARAM),
            HI_WORD(GATT_UUID_CHAR_PER_PREF_CONN_PARAM)
        },
        8,                                          /* bValueLen */
        gap_peripheral_preferred_conn_param,
        GATT_PERM_READ                              /* permissions */
    },
};

const uint16_t gatts_attr_table_size = sizeof(gatts_attr_table);
const uint16_t gap_serv_attr_table_size = sizeof(gap_serv_attr_table);

/**
  * @brief  Set service related data from application.
  *
  * @param[in] param_type            parameter type to set: @ref BAS_Application_Parameters
  * @param[in] length                value length to be set.
  * @param[in] value_ptr             value to set.
  * @return parameter set result.
  * @retval 0 false
  * @retval 1 true
  */
bool gap_serv_set_parameter(T_GAP_SERV_PARAM_TYPE param_type, uint8_t length, void *value_ptr)
{
    bool ret = true;

    switch (param_type)
    {
    case GAP_SERV_PARAM_DEVICE_NAME:
        if (length >= GAP_DEVICE_NAME_LEN)
        {
            length = GAP_DEVICE_NAME_LEN - 1;
        }
        memcpy(gap_device_name, value_ptr, length);
        gap_device_name[length] = 0;
        break;

    case GAP_SERV_PARAM_APPEARANCE:
        if (length == sizeof(uint16_t))
        {
            uint16_t appearance;
            LE_ARRAY_TO_UINT16(appearance, (uint8_t *)value_ptr);
            LE_UINT16_TO_ARRAY(gap_appearance, appearance);
        }
        else
        {
            ret = false;
        }
        break;

    case GAP_SERV_PARAM_DEVICE_NAME_PROPERTY:
        if ((length == sizeof(uint8_t)) && (*((uint8_t *)value_ptr) <= GAPS_PROPERTY_WRITE_ENABLE))
        {
            if (*((uint8_t *)value_ptr) == GAPS_PROPERTY_WRITE_ENABLE)
            {
                gap_device_name_property = GATT_CHAR_PROP_READ | GATT_CHAR_PROP_WRITE;
            }
            else
            {
                gap_device_name_property = GATT_CHAR_PROP_READ;
            }
        }
        else
        {
            ret = false;
        }
        break;

    case GAP_SERV_PARAM_APPEARANCE_PROPERTY:
        if ((length == sizeof(uint8_t)) && (*((uint8_t *)value_ptr) <= GAPS_PROPERTY_WRITE_ENABLE))
        {
            if (*((uint8_t *)value_ptr) == GAPS_PROPERTY_WRITE_ENABLE)
            {
                gap_appearance_property = GATT_CHAR_PROP_READ | GATT_CHAR_PROP_WRITE;
            }
            else
            {
                gap_appearance_property = GATT_CHAR_PROP_READ;
            }
        }
        else
        {
            ret = false;
        }
        break;

    default:
        {
            ret = false;
            PROFILE_PRINT_ERROR1("gap_serv_set_parameter failed: param_type %d", param_type);
        }
        break;
    }

    return ret;
}

void gap_serv_set_peripheral_preferred_conn_param(uint16_t conn_interval_min,
                                                  uint16_t conn_interval_max,
                                                  uint16_t slave_latency,
                                                  uint16_t supervision_timeout)
{
    uint16_t pos = 0;
    LE_UINT16_TO_ARRAY(gap_peripheral_preferred_conn_param + pos, conn_interval_min);
    pos += 2;
    LE_UINT16_TO_ARRAY(gap_peripheral_preferred_conn_param + pos, conn_interval_max);
    pos += 2;
    LE_UINT16_TO_ARRAY(gap_peripheral_preferred_conn_param + pos, slave_latency);
    pos += 2;
    LE_UINT16_TO_ARRAY(gap_peripheral_preferred_conn_param + pos, supervision_timeout);
}

bool gatt_serv_service_changed_indicate(uint8_t conn_id, uint16_t start_handle, uint16_t end_handle)
{
    uint8_t data[4];
    LE_UINT16_TO_ARRAY(data, start_handle);
    LE_UINT16_TO_ARRAY(&data[2], end_handle);
    return server_send_data(conn_id, gatt_service_id, GATT_SERV_GATT_SERVICE_CHANGE_INDEX, data,
                            4, GATT_PDU_TYPE_ANY);
}

void gatts_cccd_callback(uint8_t conn_id, T_SERVER_ID service_id, uint16_t attrib_index,
                         uint16_t ccc_bits)
{
    T_GAP_SERV_CALLBACK_DATA callback_data;

    callback_data.conn_id = conn_id;
    callback_data.msg_type = SERVICE_CALLBACK_TYPE_INDIFICATION_NOTIFICATION;

    if (attrib_index == GATT_SERV_GATT_SERVICE_CHANGE_CCCD_INDEX)
    {
        if (ccc_bits & GATT_CLIENT_CHAR_CONFIG_INDICATE)
        {
            // Enable Indication
            callback_data.msg_data.opcode = GATT_SERVICE_CHANGE_CCCD_ENABLE;
        }
        else
        {
            // Disable Indication
            callback_data.msg_data.opcode = GATT_SERVICE_CHANGE_CCCD_DISABLE;
        }

        if (gap_cb_fun)
        {
            gap_cb_fun(service_id, (void *)&callback_data);
        }
    }
}

/**
 * @brief read characteristic data from service.
 *
 * @param ServiceID          ServiceID to be read.
 * @param attrib_index          Attribute index of getting characteristic data.
 * @param offset                offset of characteritic to be read.
 * @param length_ptr            length of getting characteristic data.
 * @param ppValue            pointer to pointer of characteristic value to be read.
 * @return T_APP_RESULT
*/
T_APP_RESULT  gap_serv_attr_read_callback(uint8_t conn_id, T_SERVER_ID service_id,
                                          uint16_t attrib_index,
                                          uint16_t offset, uint16_t *p_length, uint8_t **pp_value)
{
    T_APP_RESULT  cause  = APP_RESULT_SUCCESS;
    *p_length = 0;
    PROFILE_PRINT_INFO2("gap_serv_attr_read_callback: conn_id %d, attrib_index %d", conn_id,
                        attrib_index);
    switch (attrib_index)
    {
    case GATT_SERV_GAPS_DEVICE_NAME_INDEX:
        {
            *pp_value = (uint8_t *)&gap_device_name;
            *p_length = strlen(gap_device_name) + 1;;
        }
        break;
    case GATT_SERV_GAPS_APPEARANCE_INDEX:
        {
            *pp_value = (uint8_t *)&gap_appearance;
            *p_length = 2;
        }
        break;
    default:
        {
            cause  = APP_RESULT_ATTR_NOT_FOUND;
        }
        break;
    }
    return (cause);
}

T_APP_RESULT gap_serv_attr_write_callback(uint8_t conn_id, T_SERVER_ID service_id,
                                          uint16_t attrib_index, T_WRITE_TYPE write_type,
                                          uint16_t length, uint8_t *p_value, P_FUN_WRITE_IND_POST_PROC *pWriteIndPostProc)
{
    T_GAP_SERV_CALLBACK_DATA callback_data;
    T_APP_RESULT  cause = APP_RESULT_SUCCESS;
    PROFILE_PRINT_INFO3("gap_serv_attr_write_callback: conn_id %d, attrib_index %d, length %d",
                        conn_id, attrib_index, length);
    if (GATT_SERV_GAPS_DEVICE_NAME_INDEX == attrib_index)
    {
        /* Make sure written value size is valid. */
        if ((length > GAP_DEVICE_NAME_LEN) || (p_value == NULL))
        {
            cause  = APP_RESULT_INVALID_VALUE_SIZE;
        }
        else
        {
            /* Notify Application. */
            callback_data.msg_type = SERVICE_CALLBACK_TYPE_WRITE_CHAR_VALUE;
            callback_data.conn_id  = conn_id;
            callback_data.msg_data.opcode = GAPS_WRITE_DEVICE_NAME;
            callback_data.msg_data.len = length;
            callback_data.msg_data.p_value = p_value;

            if (gap_cb_fun)
            {
                cause = gap_cb_fun(service_id, (void *)&callback_data);
            }
            if (cause == APP_RESULT_SUCCESS)
            {
                if (length >= (GAP_DEVICE_NAME_LEN - 1))
                {
                    length = GAP_DEVICE_NAME_LEN - 1;
                }
                memcpy(gap_device_name, p_value, length);
                gap_device_name[length] = 0;
            }
        }
    }
    else if (GATT_SERV_GAPS_APPEARANCE_INDEX == attrib_index)
    {
        if ((length != sizeof(uint16_t)) || (p_value == NULL))
        {
            cause  = APP_RESULT_INVALID_VALUE_SIZE;
        }
        else
        {
            /* Notify Application. */
            callback_data.msg_type = SERVICE_CALLBACK_TYPE_WRITE_CHAR_VALUE;
            callback_data.conn_id  = conn_id;
            callback_data.msg_data.opcode = GAPS_WRITE_APPEARANCE;
            callback_data.msg_data.len = length;
            callback_data.msg_data.p_value = p_value;

            if (gap_cb_fun)
            {
                cause = gap_cb_fun(service_id, (void *)&callback_data);
            }
            if (cause == APP_RESULT_SUCCESS)
            {
                memcpy(gap_appearance, p_value, 2);
            }
        }
    }
    else
    {
        cause = APP_RESULT_ATTR_NOT_FOUND;
    }
    return cause;
}

/**
 * @brief GATT Service Callbacks.
*/
const T_FUN_GATT_SERVICE_CBS gatts_callbacks =
{
    NULL,
    NULL,
    gatts_cccd_callback,  // CCCD update callback function pointer
};

/**
 * @brief GAP Service Callbacks.
*/
const T_FUN_GATT_SERVICE_CBS gaps_callbacks =
{
    gap_serv_attr_read_callback,  // Read callback function pointer
    gap_serv_attr_write_callback, // Write callback function pointer
    NULL,
};

void gatt_gap_services_callback(void *p_func)
{
    gap_cb_fun = (P_FUN_SERVER_GENERAL_CB)p_func;
}
/**
  * @brief add GAP service to application.
  *
  * @param[in] pFunc          pointer of app callback function called by profile.
  * @return service ID auto generated by profile layer.
  * @retval  ServiceId
  */
bool gatt_gap_services_add(bool gatt_service, bool gap_service)
{
    uint16_t gatts_table_size = gatts_attr_table_size;
    uint16_t gaps_table_size = gap_serv_attr_table_size;

    PROFILE_PRINT_INFO0("gatt_gap_services_add");

    if (gatt_service)
    {
        if (false == server_add_service(&gatt_service_id,
                                        (uint8_t *)gatts_attr_table,
                                        gatts_table_size,
                                        gatts_callbacks))
        {
            PROFILE_PRINT_ERROR0("gatt_gap_services_add: Add gatt service failed");
            return false;
        }
        PROFILE_PRINT_INFO0("gatt_gap_services_add: Add gatt service");
    }

    if (gap_service)
    {
        if (false == server_add_service(&gap_service_id,
                                        (uint8_t *)gap_serv_attr_table,
                                        gaps_table_size,
                                        gaps_callbacks))
        {
            PROFILE_PRINT_ERROR0("gatt_gap_services_add: Add gap service failed");
            return false;
        }
        PROFILE_PRINT_INFO0("gatt_gap_services_add: Add gap service");
    }

    return true;
}

