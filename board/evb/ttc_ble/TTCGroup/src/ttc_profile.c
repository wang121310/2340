/*******************************************************************************
 * @file      ttc_profile.c
 * @brief     TTC 透传 GATT 服务实现
 *
 * @details   基于 RTL8762C SDK profile_server.h API 实现自定义 GATT 服务:
 *           - 透传服务 UUID: 0x1000
 *           - TX Characteristic (0x1001, Notify): 芯片→手机数据
 *           - RX Characteristic (0x1002, Write No Rsp): 手机→芯片数据
 *
 *           参照 SDK simple_ble_service.c 的属性表定义模式
 *
 * @version   1.0.0
 * @date      2026-05-14
 * @author
 * - TTC
 ******************************************************************************/

/*******************************************************************************
 * INCLUDES
 */
#include <string.h>
#include <gatt.h>
#include <gap.h>
#include <profile_server.h>
#include "ttc_config.h"
#include "ttc_profile.h"
#include "trace.h"

/*******************************************************************************
 * EXTERNAL FUNCTIONS (ttc_bridge 模块)
 */
extern void ttc_bridge_ble_to_uart(uint8_t conn_id, uint8_t *data, uint16_t len);
extern void ttc_bridge_set_notify(uint8_t conn_id, uint8_t en);

/*******************************************************************************
* LOCAL VARIABLES
*/

/** @brief 透传 GATT 服务属性表
 *
 *  索引  内容                         UUID        权限
 *  [0]   Primary Service Declaration  0x2800      READ
 *  [1]   TX Characteristic Decl       0x2803      READ  (prop=NOTIFY)
 *  [2]   TX Characteristic Value      0x1001      NONE  (Notify 推送)
 *  [3]   TX CCCD                      0x2902      R+W
 *  [4]   RX Characteristic Decl       0x2803      READ  (prop=WRITE_NO_RSP)
 *  [5]   RX Characteristic Value      0x1002      WRITE
 */
static const T_ATTRIB_APPL ttc_pt_attr_tbl[] =
{
    /* ─── [0] Primary Service Declaration ─── */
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
    /* ─── [1] TX Characteristic Declaration (Notify) ─── */
    {
        ATTRIB_FLAG_VALUE_INCL,
        {
            LO_WORD(GATT_UUID_CHARACTERISTIC),
            HI_WORD(GATT_UUID_CHARACTERISTIC),
            GATT_CHAR_PROP_NOTIFY
        },
        1,
        NULL,
        GATT_PERM_READ
    },
    /* ─── [2] TX Characteristic Value ─── */
    {
        ATTRIB_FLAG_VALUE_APPL,
        {
            LO_WORD(PERI_UUID_TTC_CHAR_TX),
            HI_WORD(PERI_UUID_TTC_CHAR_TX)
        },
        0,
        NULL,
        GATT_PERM_NONE
    },
    /* ─── [3] TX CCCD ─── */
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
    /* ─── [4] RX Characteristic Declaration (Write No Rsp) ─── */
    {
        ATTRIB_FLAG_VALUE_INCL,
        {
            LO_WORD(GATT_UUID_CHARACTERISTIC),
            HI_WORD(GATT_UUID_CHARACTERISTIC),
            GATT_CHAR_PROP_WRITE_NO_RSP
        },
        1,
        NULL,
        GATT_PERM_READ
    },
    /* ─── [5] RX Characteristic Value ─── */
    {
        ATTRIB_FLAG_VALUE_APPL,
        {
            LO_WORD(PERI_UUID_TTC_CHAR_RX),
            HI_WORD(PERI_UUID_TTC_CHAR_RX)
        },
        0,
        NULL,
        GATT_PERM_WRITE
    },
};

/*******************************************************************************
 * FUNCTIONS
 */

/*******************************************************************************
 * @brief  GATT Read 回调 — 透传场景不需要 Read
 *         返回 1 字节 0 (协议要求至少返回 1 字节)
 ******************************************************************************/
static T_APP_RESULT ttc_pt_read_cb(uint8_t conn_id, T_SERVER_ID srv_id,
                                    uint16_t attr_idx, uint16_t offset,
                                    uint16_t *p_len, uint8_t **pp_value)
{
    (void)conn_id;
    (void)srv_id;
    (void)attr_idx;
    (void)offset;

    static uint8_t dummy = 0;
    *pp_value = &dummy;
    *p_len    = 1;

    return APP_RESULT_SUCCESS;
}

/*******************************************************************************
 * @brief  GATT Write 回调 — 手机写入 RX Characteristic
 *         将收到的数据通过 UART 发出
 ******************************************************************************/
static T_APP_RESULT ttc_pt_write_cb(uint8_t conn_id, T_SERVER_ID srv_id,
                                     uint16_t attr_idx, T_WRITE_TYPE write_type,
                                     uint16_t length, uint8_t *p_value,
                                     P_FUN_WRITE_IND_POST_PROC *p_post_proc)
{
    (void)srv_id;
    (void)write_type;
    (void)p_post_proc;

    if (attr_idx == TTC_PT_IDX_RX_CHAR && p_value != NULL && length > 0) {
        ttc_bridge_ble_to_uart(conn_id, p_value, length);
    }

    return APP_RESULT_SUCCESS;
}

/*******************************************************************************
 * @brief  GATT CCCD 回调 — 手机使能/禁止 TX Notify
 ******************************************************************************/
static void ttc_pt_cccd_cb(uint8_t conn_id, T_SERVER_ID srv_id,
                            uint16_t attr_idx, uint16_t cccbits)
{
    (void)srv_id;

    if (attr_idx == TTC_PT_IDX_TX_CCCD) {
        uint8_t en = (cccbits & GATT_CLIENT_CHAR_CONFIG_NOTIFY) ? 1 : 0;
        ttc_bridge_set_notify(conn_id, en);
    }
}

/** @brief GATT 服务回调结构体 */
static const T_FUN_GATT_SERVICE_CBS ttc_pt_cbs =
{
    ttc_pt_read_cb,     /* Read callback */
    ttc_pt_write_cb,    /* Write callback */
    ttc_pt_cccd_cb      /* CCCD update callback */
};

/*******************************************************************************
 * @brief  添加透传 GATT 服务到 BLE 协议栈
 *         调用 server_add_service() 注册属性表和回调
 * @param  none
 * @return 服务 ID (0xFF 表示注册失败)
 ******************************************************************************/
T_SERVER_ID ttc_profile_add_service(void)
{
    T_SERVER_ID srv_id;

    if (false == server_add_service(&srv_id,
                                    (uint8_t *)ttc_pt_attr_tbl,
                                    sizeof(ttc_pt_attr_tbl),
                                    ttc_pt_cbs))
    {
        APP_PRINT_ERROR1("ttc_profile_add_service: fail, srv_id=%d", srv_id);
        return 0xFF;
    }

    APP_PRINT_INFO1("ttc_profile_add_service: OK, srv_id=%d", srv_id);
    return srv_id;
}

/*******************************************************************************
 * @brief  发送 Notify 数据到手机
 * @param  conn_id   连接 ID
 * @param  srv_id    服务 ID
 * @param  char_idx  特征值在属性表中的索引 (TTC_PT_IDX_TX_CHAR)
 * @param  p_data    数据
 * @param  len       长度
 * @return true 成功, false 失败
 ******************************************************************************/
bool ttc_profile_send_notify(uint8_t conn_id, T_SERVER_ID srv_id,
                             uint16_t char_idx, uint8_t *p_data, uint16_t len)
{
    return server_send_data(conn_id, srv_id, char_idx,
                            p_data, len, GATT_PDU_TYPE_ANY);
}
