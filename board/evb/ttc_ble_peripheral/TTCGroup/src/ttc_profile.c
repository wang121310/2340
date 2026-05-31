/*******************************************************************************
 * @file ttc_profile.c
 *
 * @brief 蓝牙 Profile 服务实现 — RTL8762 实现
 *
 * 
 *
 * @version 1.0.0
 * @date 2026-05-16
 * @author
 * - Trae AI
 ******************************************************************************/



/*******************************************************************************
 * INCLUDES
 */
#include <gatt.h>
#include <profile_server.h>
#include <string.h>
#include <stddef.h>
#include "ttc_config.h"
#include "ttc_profile.h"

/*******************************************************************************
* GLOBAL VARIABLES
*/

/*******************************************************************************
* LOCAL VARIABLES
*/
extern void ttc_ble_on_profile_write(uint8_t conn_id, uint16_t attr_idx, uint8_t *p_data,
                                     uint16_t len);
extern void ttc_ble_on_profile_read(uint8_t conn_id, uint16_t attr_idx, uint8_t **pp_value,
                                    uint16_t *p_len);
extern void ttc_ble_on_profile_cccd(uint8_t conn_id, uint16_t attr_idx, uint16_t cccbits);

static uint8_t ttc_desc_app_to_ble[] = "APP->BLE";
static uint8_t ttc_desc_ble_to_app[] = "BLE->APP";
static uint8_t ttc_desc_reg_write[] = "REG_WRITE";
static uint8_t ttc_desc_reg_read[] = "REG_READ";
static uint8_t ttc_desc_reg_wr[] = "REG";

/* 
 * 属性表定义。
 * 为了与 CC2340 项目结构保持一致，在 ttc_ble.c 中定义了 profileServTable 
 * 供查阅，这里的属性表内容应与之同步。
 */
static const T_ATTRIB_APPL ttc_pt_attr_tbl[] =
{
    /* Primary Service: TTC Profile */
    {
        (ATTRIB_FLAG_VALUE_INCL | ATTRIB_FLAG_LE),
        {
            LO_WORD(GATT_UUID_PRIMARY_SERVICE),
            HI_WORD(GATT_UUID_PRIMARY_SERVICE),
            LO_WORD(PERI_UUID_TTC_SVER),
            HI_WORD(PERI_UUID_TTC_SVER)
        },
        UUID_16BIT_SIZE,
        NULL,
        GATT_PERM_READ
    },
    /* Characteristic: TC Write (APP -> BLE) */
    {
        ATTRIB_FLAG_VALUE_INCL,
        {
            LO_WORD(GATT_UUID_CHARACTERISTIC),
            HI_WORD(GATT_UUID_CHARACTERISTIC),
            GATT_CHAR_PROP_READ | GATT_CHAR_PROP_WRITE | GATT_CHAR_PROP_WRITE_NO_RSP
        },
        1,
        NULL,
        GATT_PERM_READ
    },
    {
        ATTRIB_FLAG_VALUE_APPL,
        {
            LO_WORD(PERI_UUID_TTC_CHAR_TC_WRITE),
            HI_WORD(PERI_UUID_TTC_CHAR_TC_WRITE)
        },
        0,
        NULL,
        GATT_PERM_WRITE
    },
    /* Characteristic User Description: APP->BLE */
    {
        ATTRIB_FLAG_VOID | ATTRIB_FLAG_ASCII_Z,
        {
            LO_WORD(GATT_UUID_CHAR_USER_DESCR),
            HI_WORD(GATT_UUID_CHAR_USER_DESCR)
        },
        sizeof(ttc_desc_app_to_ble) - 1U,
        ttc_desc_app_to_ble,
        GATT_PERM_READ
    },
    /* Characteristic: TC Notify (BLE -> APP) */
    {
        ATTRIB_FLAG_VALUE_INCL,
        {
            LO_WORD(GATT_UUID_CHARACTERISTIC),
            HI_WORD(GATT_UUID_CHARACTERISTIC),
            GATT_CHAR_PROP_NOTIFY | GATT_CHAR_PROP_READ
        },
        1,
        NULL,
        GATT_PERM_READ
    },
    {
        ATTRIB_FLAG_VALUE_APPL,
        {
            LO_WORD(PERI_UUID_TTC_CHAR_TC_NOTIFY),
            HI_WORD(PERI_UUID_TTC_CHAR_TC_NOTIFY)
        },
        0,
        NULL,
        GATT_PERM_NONE
    },
    /* Client Characteristic Configuration Descriptor (CCCD) */
    {
        ATTRIB_FLAG_VALUE_INCL | ATTRIB_FLAG_CCCD_APPL,
        {
            LO_WORD(GATT_UUID_CHAR_CLIENT_CONFIG),
            HI_WORD(GATT_UUID_CHAR_CLIENT_CONFIG),
            LO_WORD(GATT_CLIENT_CHAR_CONFIG_DEFAULT),
            HI_WORD(GATT_CLIENT_CHAR_CONFIG_DEFAULT)
        },
        2,
        NULL,
        (GATT_PERM_READ | GATT_PERM_WRITE)
    },
    /* Characteristic User Description: BLE->APP */
    {
        ATTRIB_FLAG_VOID | ATTRIB_FLAG_ASCII_Z,
        {
            LO_WORD(GATT_UUID_CHAR_USER_DESCR),
            HI_WORD(GATT_UUID_CHAR_USER_DESCR)
        },
        sizeof(ttc_desc_ble_to_app) - 1U,
        ttc_desc_ble_to_app,
        GATT_PERM_READ
    },
    /* Characteristic: REG Write */
    {
        ATTRIB_FLAG_VALUE_INCL,
        {
            LO_WORD(GATT_UUID_CHARACTERISTIC),
            HI_WORD(GATT_UUID_CHARACTERISTIC),
            GATT_CHAR_PROP_WRITE
        },
        1,
        NULL,
        GATT_PERM_READ
    },
    {
        ATTRIB_FLAG_VALUE_APPL,
        {
            LO_WORD(PERI_UUID_TTC_CHAR_REG_WRITE),
            HI_WORD(PERI_UUID_TTC_CHAR_REG_WRITE)
        },
        0,
        NULL,
        GATT_PERM_WRITE
    },
    /* Characteristic User Description: REG_WRITE */
    {
        ATTRIB_FLAG_VOID | ATTRIB_FLAG_ASCII_Z,
        {
            LO_WORD(GATT_UUID_CHAR_USER_DESCR),
            HI_WORD(GATT_UUID_CHAR_USER_DESCR)
        },
        sizeof(ttc_desc_reg_write) - 1U,
        ttc_desc_reg_write,
        GATT_PERM_READ
    },
    /* Characteristic: REG Read */
    {
        ATTRIB_FLAG_VALUE_INCL,
        {
            LO_WORD(GATT_UUID_CHARACTERISTIC),
            HI_WORD(GATT_UUID_CHARACTERISTIC),
            GATT_CHAR_PROP_READ
        },
        1,
        NULL,
        GATT_PERM_READ
    },
    {
        ATTRIB_FLAG_VALUE_APPL,
        {
            LO_WORD(PERI_UUID_TTC_CHAR_REG_READ),
            HI_WORD(PERI_UUID_TTC_CHAR_REG_READ)
        },
        0,
        NULL,
        GATT_PERM_READ
    },
    /* Characteristic User Description: REG_READ */
    {
        ATTRIB_FLAG_VOID | ATTRIB_FLAG_ASCII_Z,
        {
            LO_WORD(GATT_UUID_CHAR_USER_DESCR),
            HI_WORD(GATT_UUID_CHAR_USER_DESCR)
        },
        sizeof(ttc_desc_reg_read) - 1U,
        ttc_desc_reg_read,
        GATT_PERM_READ
    },
    /* Characteristic: REG Read / Write */
    {
        ATTRIB_FLAG_VALUE_INCL,
        {
            LO_WORD(GATT_UUID_CHARACTERISTIC),
            HI_WORD(GATT_UUID_CHARACTERISTIC),
            GATT_CHAR_PROP_READ | GATT_CHAR_PROP_WRITE
        },
        1,
        NULL,
        GATT_PERM_READ
    },
    {
        ATTRIB_FLAG_VALUE_APPL,
        {
            LO_WORD(PERI_UUID_TTC_CHAR_REG_WR),
            HI_WORD(PERI_UUID_TTC_CHAR_REG_WR)
        },
        0,
        NULL,
        (GATT_PERM_READ | GATT_PERM_WRITE)
    },
    /* Characteristic User Description: REG */
    {
        ATTRIB_FLAG_VOID | ATTRIB_FLAG_ASCII_Z,
        {
            LO_WORD(GATT_UUID_CHAR_USER_DESCR),
            HI_WORD(GATT_UUID_CHAR_USER_DESCR)
        },
        sizeof(ttc_desc_reg_wr) - 1U,
        ttc_desc_reg_wr,
        GATT_PERM_READ
    }
};

/*******************************************************************************
 * FUNCTIONS
 */

/*******************************************************************************
 * @brief  读回调
 * @param  conn_id 连接 ID
 * @param  srv_id  服务 ID
 * @param  attr_idx 属性索引
 * @param  offset  偏移
 * @param  p_len   长度指针
 * @param  pp_value 数据指针
 * @return T_APP_RESULT
 ******************************************************************************/
static T_APP_RESULT ttc_pt_read_cb(uint8_t conn_id, T_SERVER_ID srv_id,
                                   uint16_t attr_idx, uint16_t offset,
                                   uint16_t *p_len, uint8_t **pp_value)
{
    static uint8_t dummy = 0;
    (void)srv_id;
    (void)offset;

    if (attr_idx == TTC_PT_IDX_REG_READ_CHAR || attr_idx == TTC_PT_IDX_REG_WR_CHAR) {
        ttc_ble_on_profile_read(conn_id, attr_idx, pp_value, p_len);
    } else {
        *pp_value = &dummy;
        *p_len = 1;
    }

    return APP_RESULT_SUCCESS;
}

/*******************************************************************************
 * @brief  写回调
 * @param  conn_id 连接 ID
 * @param  srv_id  服务 ID
 * @param  attr_idx 属性索引
 * @param  write_type 写类型
 * @param  length   长度
 * @param  p_value  数据指针
 * @param  p_post_proc 后处理指针
 * @return T_APP_RESULT
 ******************************************************************************/
static T_APP_RESULT ttc_pt_write_cb(uint8_t conn_id, T_SERVER_ID srv_id,
                                    uint16_t attr_idx, T_WRITE_TYPE write_type,
                                    uint16_t length, uint8_t *p_value,
                                    P_FUN_WRITE_IND_POST_PROC *p_post_proc)
{
    (void)srv_id;
    (void)write_type;
    (void)p_post_proc;

    if ((attr_idx == TTC_PT_IDX_TC_WRITE_CHAR ||
         attr_idx == TTC_PT_IDX_REG_WRITE_CHAR ||
         attr_idx == TTC_PT_IDX_REG_WR_CHAR) &&
        p_value != NULL && length > 0) {
        ttc_ble_on_profile_write(conn_id, attr_idx, p_value, length);
    }

    return APP_RESULT_SUCCESS;
}

/*******************************************************************************
 * @brief  CCCD 配置回调
 * @param  conn_id 连接 ID
 * @param  srv_id  服务 ID
 * @param  attr_idx 属性索引
 * @param  cccbits CCCD 值
 * @return none
 ******************************************************************************/
static void ttc_pt_cccd_cb(uint8_t conn_id, T_SERVER_ID srv_id,
                           uint16_t attr_idx, uint16_t cccbits)
{
    (void)srv_id;
    if (attr_idx == TTC_PT_IDX_TC_NOTIFY_CCCD) {
        ttc_ble_on_profile_cccd(conn_id, attr_idx, cccbits);
    }
}

static const T_FUN_GATT_SERVICE_CBS ttc_pt_cbs =
{
    ttc_pt_read_cb,
    ttc_pt_write_cb,
    ttc_pt_cccd_cb
};

/*******************************************************************************
 * @brief  添加 Profile 服务
 * @return 服务 ID
 ******************************************************************************/
T_SERVER_ID ttc_profile_add_service(void)
{
    T_SERVER_ID srv_id = 0xFF;

    if (false == server_add_service_by_start_handle(&srv_id, (uint8_t *)ttc_pt_attr_tbl,
                                                    sizeof(ttc_pt_attr_tbl), ttc_pt_cbs,
                                                    TTC_PT_SERVICE_START_HANDLE)) {
        return 0xFF;
    }

    return srv_id;
}

/*******************************************************************************
 * @brief  发送 Notify 数据
 * @param  conn_id 连接 ID
 * @param  srv_id  服务 ID
 * @param  char_idx 特征索引
 * @param  p_data   数据指针
 * @param  len      长度
 * @return bool 成功=true, 失败=false
 ******************************************************************************/
bool ttc_profile_send_notify(uint8_t conn_id, T_SERVER_ID srv_id,
                             uint16_t char_idx, uint8_t *p_data, uint16_t len)
{
    return server_send_data(conn_id, srv_id, char_idx, p_data, len, GATT_PDU_TYPE_ANY);
}
