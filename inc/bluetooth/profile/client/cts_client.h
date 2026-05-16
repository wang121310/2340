/**
*****************************************************************************************
*     Copyright(c) 2017, Realtek Semiconductor Corporation. All rights reserved.
*****************************************************************************************
  * @file     cts_client.h
  * @brief    Head file for using CTS Client.
  * @details  current time service client data structs and external functions declaration.
  * @author   Herry
  * @date     2020-10-09
  * @version  v1.0
  * *************************************************************************************
  */


#ifndef _CTS_CLIENT_H_
#define _CTS_CLIENT_H_

#ifdef  __cplusplus
extern "C" {
#endif

/* Add Includes here */
#include <stdint.h>
#include <stdbool.h>
#include <profile_client.h>
#include "cts_define.h"


/** @defgroup CTS_CLIENT Current Time Service Client
  * @brief CTS client
  * @details
     Application shall register cts client when initialization through @ref cts_add_client function.

     Application can start discovery current time service through @ref cts_start_discovery function.

     Application can read current time characteristic value through @ref cts_read_current_time function.

     Application can read local time information characteristic value through @ref cts_read_local_time_information function.

     Application can config the notification flag through @ref cts_write_notify_indicate.

     Application shall handle callback function registered by cts_add_client.
  * \code{.c}
    T_APP_RESULT app_client_callback(T_CLIENT_ID client_id, uint8_t conn_id, void *p_data)
    {
        T_APP_RESULT  result = APP_RESULT_SUCCESS;
        if (client_id == cts_cl_id)
        {
            T_CTS_CLIENT_CB_DATA *p_cts_cb_data = (T_CTS_CLIENT_CB_DATA *)p_data;
            switch (p_cts_cb_data->cb_type)
            {
            case CTS_CLIENT_CB_TYPE_DISC_STATE:
                ......
        }
    }
  * \endcode
  * @{
  */

/*============================================================================*
 *                         Macros
 *============================================================================*/
/** @addtogroup CTS_CLIENT_Exported_Macros CTS Client Exported Macros
  * @brief
  * @{
  */

/** @brief  Define links number. range: 0-4 */
#define CTS_MAX_LINKS  4

/** End of CTS_CLIENT_Exported_Macros
* @}
*/


/*============================================================================*
 *                         Types
 *============================================================================*/
/** @defgroup CTS_CLIENT_Exported_Types CTS Client Exported Types
  * @brief
  * @{
  */

/** @brief CTS client handle type*/
typedef enum
{
    HDL_CTS_SRV_START,                        //!< start handle of current time service
    HDL_CTS_SRV_END,                          //!< end handle of current time service
    HDL_CTS_CURRENT_TIME,                     //!< current time characteristic value handle
    HDL_CTS_CURRENT_TIME_CCCD,                //!< current time characteristic CCCD handle
    HDL_CTS_LOCAL_TIME_INFORMATION,           //!< local time information characteristic value handle
    HDL_CTS_CACHE_LEN                         //!< handle cache length
} T_CTS_HANDLE_TYPE;

/** @brief CTS client discovery state*/
typedef enum
{
    DISC_CTS_IDLE,
    DISC_CTS_START,
    DISC_CTS_DONE,
    DISC_CTS_FAILED
} T_CTS_DISC_STATE;

/** @brief CTS client read data */
typedef union
{
    T_CTS_CURRENT_TIME current_time;
    T_CTS_LOCAL_TIME_INFO local_time_information;
} T_CTS_READ_DATA;

/** @brief CTS client read type*/
typedef enum
{
    CTS_READ_CURRENT_TIME,
    CTS_READ_LOCAL_TIME_INFORMATION
} T_CTS_READ_TYPE;

/** @brief CTS client read result*/
typedef struct
{
    T_CTS_READ_TYPE type;
    T_CTS_READ_DATA data;
    uint16_t cause;
} T_CTS_READ_RESULT;

/** @brief CTS client write type*/
typedef enum
{
    CTS_WRITE_NOTIFY_CURRENT_TIME_ENABLE,
    CTS_WRITE_NOTIFY_CURRENT_TIME_DISABLE
} T_CTS_WRTIE_TYPE;

/** @brief CTS client write result*/
typedef struct
{
    T_CTS_WRTIE_TYPE type;
    uint16_t cause;
} T_CTS_WRITE_RESULT;

/** @brief CTS client notify indication data*/
typedef struct
{
    T_CTS_CURRENT_TIME cur_time;
} T_CTS_NOTIFY_INDICATE_DATA;

/** @brief CTS client callback type*/
typedef enum
{
    CTS_CLIENT_CB_TYPE_DISC_STATE,          //!< Discovery procedure state, done or pending.
    CTS_CLIENT_CB_TYPE_READ_RESULT,         //!< Read request's result data, responsed from server.
    CTS_CLIENT_CB_TYPE_WRITE_RESULT,        //!< Write request result, success or fail.
    CTS_CLIENT_CB_TYPE_NIFY_CURRENT_TIME,   //!< Current time notification data received from server.
    CTS_CLIENT_CB_TYPE_INVALID              //!< Invalid callback type, no practical usage.
} T_CTS_CLIENT_CB_TYPE;

/** @brief CTS client callback content*/
typedef union
{
    T_CTS_DISC_STATE disc_state;
    T_CTS_READ_RESULT read_result;
    T_CTS_NOTIFY_INDICATE_DATA cts_notify_indicate_data;
    T_CTS_WRITE_RESULT write_result;
} T_CTS_CLIENT_CB_CONTENT;

/** @brief CTS client callback data*/
typedef struct
{
    T_CTS_CLIENT_CB_TYPE     cb_type;
    T_CTS_CLIENT_CB_CONTENT  cb_content;
} T_CTS_CLIENT_CB_DATA;
/** End of CTS_CLIENT_Exported_Types*/

/*============================================================================*
 *                         Functions
 *============================================================================*/
/** @defgroup CTS_CLIENT_Exported_Functions CTS Client Exported Functions
  * @brief
  * @{
  */

/**
  * @brief      Add cts client to application.
  * @param[in]  app_cb pointer of app callback function to handle specific client module data.
  * @param[in]  link_num initialize link num.
  * @return Client ID of the specific client module.
  * @retval 0xff failed.
  * @retval other success.
  *
  * <b>Example usage</b>
  * \code{.c}
    void app_le_profile_init(void)
    {
        client_init(1);
        cts_client_id = cts_add_client(app_client_callback, APP_MAX_LINKS);
    }
  * \endcode
  */
T_CLIENT_ID cts_add_client(P_FUN_GENERAL_APP_CB app_cb, uint8_t link_num);

/**
  * @brief  Used by application, to start the discovery procedure of current time service.
  * @param[in]  conn_id connection ID.
  * @retval true send request to upper stack success.
  * @retval false send request to upper stack failed.
  *
  * <b>Example usage</b>
  * \code{.c}
    static T_USER_CMD_PARSE_RESULT cmd_ctsdis(T_USER_CMD_PARSED_VALUE *p_parse_value)
    {
        uint8_t conn_id = p_parse_value->dw_param[0];
        bool ret = cts_start_discovery(conn_id);
        ......
    }

    T_APP_RESULT app_handle_client_message(T_CLIENT_ID client_id, uint8_t conn_id, void *p_data)
    {
        T_APP_RESULT  result = APP_RESULT_SUCCESS;
        ......
        else if (client_id == cts_cl_id)
        {
            APP_PRINT_INFO0("app_handle_client_message: cts_cl_id");

            T_CTS_CLIENT_CB_DATA *p_cts_cb_data = (T_CTS_CLIENT_CB_DATA *)p_data;
            switch (p_cts_cb_data->cb_type)
            {
            case CTS_CLIENT_CB_TYPE_DISC_STATE:
                if (p_cts_cb_data->cb_content.disc_state == DISC_STATE_SRV_DONE)
                {
                    APP_PRINT_INFO0("app_handle_client_message: discovery service procedure done.");
                }
                else
                {
                    APP_PRINT_INFO0("app_handle_client_message: discovery state send to application directly.");
                }
            break;
            ......
            }
        ......
        }
  * \endcode
  */
bool cts_start_discovery(uint8_t conn_id);

/**
  * @brief  Used by application, to read current time. App can call this API after
 *          calling cts_start_discovery and receiving CTS_CLIENT_CB_TYPE_DISC_STATE.
  * @param[in]  conn_id connection ID.
  * @retval true send request to upper stack success.
  * @retval false send request to upper stack failed.
  *
  * <b>Example usage</b>
  * \code{.c}
    static T_USER_CMD_PARSE_RESULT cmd_ctsread(T_USER_CMD_PARSED_VALUE *p_parse_value)
    {
        uint8_t conn_id = p_parse_value->dw_param[0];
        bool ret = false;
        ret = cts_read_current_time(conn_id);
        ......
    }

    T_APP_RESULT app_handle_client_message(T_CLIENT_ID client_id, uint8_t conn_id, void *p_data)
    {
        T_APP_RESULT  result = APP_RESULT_SUCCESS;
        ......
        else if (client_id == cts_cl_id)
        {
            APP_PRINT_INFO0("app_handle_client_message: cts_cl_id");

            T_CTS_CLIENT_CB_DATA *p_cts_cb_data = (T_CTS_CLIENT_CB_DATA *)p_data;
            switch (p_cts_cb_data->cb_type)
            {
            case CTS_CLIENT_CB_TYPE_READ_RESULT:
                if (p_cts_cb_data->cb_content.read_result.type == CTS_READ_CURRENT_TIME)
                {
                    APP_PRINT_INFO0("CTS_CLIENT_CB_TYPE_READ_RESULT current time");
                }
                break;
            ......
            }
        ......
        }
  * \endcode
  */
bool cts_read_current_time(uint8_t conn_id);

/**
  * @brief  Used by application, to read local time information. App can call this API
 *          after calling cts_start_discovery and receiving CTS_CLIENT_CB_TYPE_DISC_STATE.
  * @param[in]  conn_id connection ID.
  * @retval true send request to upper stack success.
  * @retval false send request to upper stack failed.
  *
  * <b>Example usage</b>
  * \code{.c}
    static T_USER_CMD_PARSE_RESULT cmd_ctsread(T_USER_CMD_PARSED_VALUE *p_parse_value)
    {
        uint8_t conn_id = p_parse_value->dw_param[0];
        bool ret = false;
        ret = cts_read_local_time_information(conn_id);
        ......
    }

    T_APP_RESULT app_handle_client_message(T_CLIENT_ID client_id, uint8_t conn_id, void *p_data)
    {
        T_APP_RESULT  result = APP_RESULT_SUCCESS;
        ......
        else if (client_id == cts_cl_id)
        {
            APP_PRINT_INFO0("app_handle_client_message: cts_cl_id");

            T_CTS_CLIENT_CB_DATA *p_cts_cb_data = (T_CTS_CLIENT_CB_DATA *)p_data;
            switch (p_cts_cb_data->cb_type)
            {
            case CTS_CLIENT_CB_TYPE_READ_RESULT:
                if (p_cts_cb_data->cb_content.read_result.type == CTS_READ_LOCAL_TIME_INFORMATION)
                {
                    APP_PRINT_INFO0("CTS_CLIENT_CB_TYPE_READ_RESULT local time information");
                }
                break;
            ......
            }
        ......
        }
  * \endcode
  */
bool cts_read_local_time_information(uint8_t conn_id);
/**
  * @brief  Used by application, to set the notification flag and indication flag. App can
 *          call this API after calling cts_start_discovery and receiving CTS_CLIENT_CB_TYPE_DISC_STATE.
  * @param[in]  conn_id connection ID.
  * @param[in]  write_type Type of T_CTS_WRTIE_TYPE.
  * @retval true send request to upper stack success.
  * @retval false send request to upper stack failed.
  *
  * <b>Example usage</b>
  * \code{.c}
    static T_USER_CMD_PARSE_RESULT cmd_ctswrite(T_USER_CMD_PARSED_VALUE *p_parse_value)
    {
        uint8_t conn_id = p_parse_value->dw_param[0];
        uint8_t write_type = p_parse_value->dw_param[1];
        bool ret;
        ret = cts_write_notify_indicate(conn_id, (T_CTS_WRTIE_TYPE)write_type);
        ......
    }

    T_APP_RESULT app_handle_client_message(T_CLIENT_ID client_id, uint8_t conn_id, void *p_data)
    {
        T_APP_RESULT  result = APP_RESULT_SUCCESS;
        ......
        else if (client_id == cts_cl_id)
        {
            APP_PRINT_INFO0("app_handle_client_message: cts_cl_id");

            T_CTS_CLIENT_CB_DATA *p_cts_cb_data = (T_CTS_CLIENT_CB_DATA *)p_data;
            switch (p_cts_cb_data->cb_type)
            {
            case CTS_CLIENT_CB_TYPE_WRITE_RESULT:
                switch (p_cts_cb_data->cb_content.write_result.type)
                {
                ......
                case CTS_WRITE_NOTIFY_CURRENT_TIME_ENABLE:
                    APP_PRINT_INFO1("CTS_WRITE_NOTIFY_CURRENT_TIME_ENABLE: write result 0x%x",
                                    p_cts_cb_data->cb_content.write_result.cause);
                    break;
                case CTS_WRITE_NOTIFY_CURRENT_TIME_DISABLE:
                    APP_PRINT_INFO1("CTS_WRITE_NOTIFY_CURRENT_TIME_DISABLE: write result 0x%x",
                                    p_cts_cb_data->cb_content.write_result.cause);
                    break;
                default:
                    break;
                }
                break;

            ......

            default:
                break;
            }
        }
        ......
  * \endcode
  */
bool cts_write_notify_indicate(uint8_t conn_id, T_CTS_WRTIE_TYPE write_type);

/** @} End of CTS_CLIENT_Exported_Functions */

/** @} End of CTS_CLIENT */

#ifdef  __cplusplus
}
#endif

#endif

