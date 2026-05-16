/**
*****************************************************************************************
*     Copyright(c) 2017, Realtek Semiconductor Corporation. All rights reserved.
*****************************************************************************************
  * @file     ans.h
  * @brief    Header file for using alert notification service.
  * @details  ANS data structs and external functions declaration.
  * @author
  * @date
  * @version  v1.0
  * *************************************************************************************
  */

/* Define to prevent recursive inclusion */
#ifndef _ANS_H_
#define _ANS_H_

#ifdef  __cplusplus
extern "C" {
#endif      /* __cplusplus */

/* Add Includes here */
#include "profile_server.h"


/** @defgroup ANS Alert Notification Service
  * @brief  Alert Notification Service
   * @details

     The Alert Notification service exposes alert information in a device. This information includes the following:
     1.Type of alert occurring in a device
     2.Additional text information such as caller ID or sender ID
     3.Count of new alerts
     4.Count of unread alert items.

     The default supported feature provided by ANS is the read property of Supported New Alert Category characteristic
     and Supported Unread Alert Category characteristic, the notify property of New Alert characteristic and Unread Alert Status
     characteristic, the write property of Alert Notification Control Point characteristic.

     Applications shall register Alert Notification Service during initialization through @ref ans_add_service function.

     Applications can set the ANS parameters through @ref ans_set_parameter function.

     Applications can send the New Alert data of ANS to the client with a notification through @ref ans_new_alert_notify function.

     Applications can send the Unread Category Status data of ANS to the client with a notification through @ref
     ans_unread_category_status_notify function.

  * @{
  */

/*============================================================================*
 *                         Macros
 *============================================================================*/
/** @defgroup ANS_Exported_Macros ANS Exported Macros
  * @brief
  * @{
  */
#define GATT_UUID_ALERT_NOTIFICATION                                0x1811
#define GATT_UUID_CHAR_SUPPORTED_NEW_ALERT_CATEGORY                 0x2A47
#define GATT_UUID_CHAR_NEW_ALERT                                    0x2A46
#define GATT_UUID_CHAR_SUPPORTED_UNREAD_ALERT_CATEGORY              0x2A48
#define GATT_UUID_CHAR_UNREAD_ALERT_STATUS                          0x2A45
#define GATT_UUID_CHAR_ALERT_NOTIFICATION_CONTROL_POINT             0x2A44

#define ANS_READ_SUPPORTED_NEW_ALERT_CATEGORY_INDEX                 1
#define ANS_READ_SUPPORTED_UNREAD_ALERT_CATEGORY_INDEX              2

#define ANS_NOTIFY_ENABLE_NEW_ALERT_CCCD_INDEX                      1
#define ANS_NOTIFY_DISABLE_NEW_ALERT_CCCD_INDEX                     2
#define ANS_NOTIFY_ENABLE_UNREAD_ALERT_STATUS_CCCD_INDEX            3
#define ANS_NOTIFY_DISABLE_UNREAD_ALERT_STATUS_CCCD_INDEX           4

#define ANS_ERR_COMMAND_NOT_SUPPORTED                               0xA0
/** End of ANS_Exported_Macros
* @}
*/

/*============================================================================*
 *                         Types
 *============================================================================*/
/** @defgroup ANS_Exported_Types ANS Exported Types
  * @brief
  * @{
  */

/** @brief Alert Notification Service parameter type. */
typedef enum
{
    ANS_PARAM_DISC_CLEAR,
    ANS_PARAM_NEW_ALERT_CATEGORY,
    ANS_PARAM_UNREAD_ALERT_CATEGORY,
    ANS_PARAM_NEW_ALERT,
    ANS_PARAM_UNREAD_ALERT_STATUS,
} T_ANS_PARAM_TYPE;

/** @brief Category ID field. */
typedef enum
{
    ANS_CATEGORY_ID_SIMPLE_ALERT,
    ANS_CATEGORY_ID_EMAIL,
    ANS_CATEGORY_ID_NEWS,
    ANS_CATEGORY_ID_CALL,
    ANS_CATEGORY_ID_MISSED_CALL,
    ANS_CATEGORY_ID_SMS_MMS,
    ANS_CATEGORY_ID_SCHEDULE,
    ANS_CATEGORY_ID_HIGH_PRIORITIZED_ALERT,
    ANS_CATEGORY_ID_INSTANT_MESSAGE,
    ANS_CATEGORY_ID_RFU,
    ANS_CATEGORY_ID_ALL_SUPPORT = 0xFF
} T_ANS_CATEGORY_ID;

/** @brief New Alert. */
typedef struct
{
    T_ANS_CATEGORY_ID category_id;
    uint8_t number_of_new_alert;
    char text_str_info[18];
} T_ANS_NEW_ALERT;

/** @brief Unread Alert Status. */
typedef struct
{
    T_ANS_CATEGORY_ID category_id;
    uint8_t unread_count;
} T_ANS_UNREAD_ALERT_STATUS;

/** @brief Category ID Bit Mask field. */
typedef struct
{
    uint16_t simple_alert: 1;
    uint16_t email: 1;
    uint16_t news: 1;
    uint16_t call: 1;
    uint16_t missed_call: 1;
    uint16_t sms_mms: 1;
    uint16_t schedule: 1;
    uint16_t high_prioritized_alert: 1;
    uint16_t instant_message: 1;
    uint16_t rfu: 7;
} T_ANS_CATEGORY_ID_BIT_MASK;

/** @brief Alert Notification Control Point Command ID. */
typedef enum
{
    ANS_CP_CMD_ENABLE_NEW_INCOMING_ALERT_NOTIF,
    ANS_CP_CMD_ENABLE_UNREAD_CATEGORY_STATUS_NOTIF,
    ANS_CP_CMD_DISABLE_NEW_INCOMING_ALERT_NOTIF,
    ANS_CP_CMD_DISABLE_UNREAD_CATEGORY_STATUS_NOTIF,
    ANS_CP_CMD_NOTIFY_NEW_INCOMING_ALERT_IMT,
    ANS_CP_CMD_NOTIFY_UNREAD_CATEGORY_STATUS_IMT,
    ANS_CP_CMD_RFU
} T_ANS_CP_CMD;

/** @brief Alert Notification Control Point. */
typedef struct
{
    T_ANS_CP_CMD command_id;
    T_ANS_CATEGORY_ID category_id;
} T_ANS_CONTROL_POINT;

/** @brief Flags indicate CCCD */
typedef struct
{
    uint8_t ans_new_alert_notify_enable: 1;
    uint8_t ans_unread_alert_status_notify_enable: 1;
    uint8_t rfu: 6;
} T_ANS_NOTIFY_INDICATE_FLAG;

/** @brief Set Alert Notification Service upstream message data. */
typedef union
{
    uint8_t notification_indification_index;
    uint8_t read_value_index;
    T_ANS_CONTROL_POINT write;
} T_ANS_UPSTREAM_MSG_DATA;

/** @brief Set Alert Notification Service upstream callback data. */
typedef struct
{
    uint8_t                 conn_id;
    T_SERVICE_CALLBACK_TYPE msg_type;
    T_ANS_UPSTREAM_MSG_DATA msg_data;
} T_ANS_CALLBACK_DATA;

/** End of ANS_Exported_Types
* @}
*/


/*============================================================================*
 *                         Functions
 *============================================================================*/
/** @defgroup ANS_Exported_Functions ANS Exported Functions
  * @brief
  * @{
  */

/**
  * @brief       Add Alert Notification Service to the Bluetooth Host.
  *
  *
  * @param[in]   p_func  Callback when service attribute is read, written or CCCD updated.
  * @return Service ID generated by the Bluetooth Host: @ref T_SERVER_ID.
  * @retval 0xFF Operation failure.
  * @retval Others Service ID assigned by Bluetooth Host.
  *
  * <b>Example usage</b>
  * \code{.c}
     void profile_init()
     {
         server_init(service_num);
         ans_id = ans_add_service(app_handle_profile_message);
     }
  * \endcode
  */
T_SERVER_ID ans_add_service(void *p_func);

/**
 * @brief       Set a Alert Notification Service parameter.
 *
 * Call this function with a Alert Notification Service parameter type and it will set the
 * Alert Notification Service parameter. Alert Notification Service parameters are defined in @ref T_ANS_PARAM_TYPE.
 * If the "length" field is set to the size of a "uint16_t", the "p_value" field must point to data with type of "uint16_t".
 *
 * @param[in]   param_type    Alert Notification Service parameter type: @ref T_ANS_PARAM_TYPE.
 * @param[in]   length        Length of data to write.
 * @param[in]   p_value       Pointer to data to write. This is dependent on
                              the parameter type and will be cast to the appropriate data type.
                              If param_type is set to @ref ANS_PARAM_NEW_ALERT, p_value shall point to a new alert @ref T_ANS_NEW_ALERT.
 *
 * @return Operation result.
 * @retval true Operation success.
 * @retval false Operation failure.
 *
 * <b>Example usage</b>
 * \code{.c}
    void test(void)
    {
        bool ret = ans_set_parameter(ANS_PARAM_NEW_ALERT, sizeof(T_ANS_NEW_ALERT), &new_alert);
    }
 * \endcode
 */
bool ans_set_parameter(T_ANS_PARAM_TYPE param_type, uint8_t length, void *p_value);

/**
 * @brief       Send ANS new alert notification data.
 *
 * @param[in]   conn_id  Connection ID.
 * @param[in]   service_id  Service ID.
 * @return Operation result.
 * @retval true Operation success.
 * @retval false Operation failure.
 * <b>Example usage</b>
 * \code{.c}
    void test(void)
    {
        bool ret = ans_new_alert_notify(conn_id, ans_id);
    }
 * \endcode
 */

bool ans_new_alert_notify(uint8_t conn_id, uint8_t service_id);

/**
 * @brief       Send ANS unread category status notification data.
 *
 * @param[in]   conn_id  Connection ID.
 * @param[in]   service_id  Service ID.
 * @return Operation result.
 * @retval true Operation success.
 * @retval false Operation failure.
    void test(void)
    {
        bool ret = ans_unread_category_status_notify(conn_id, ans_id);
    }
 */
bool ans_unread_category_status_notify(uint8_t conn_id, uint8_t service_id);

/** @} End of ANS_Exported_Functions */

/** @} End of ANS */


#ifdef  __cplusplus
}
#endif      /*  __cplusplus */

#endif  /* _ANS_H_ */
