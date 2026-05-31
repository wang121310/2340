/*******************************************************************************
 * @file ttc_ble.c
 *
 * @brief 蓝牙相关代码 — RTL8762 实现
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
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "gap.h"
#include "gap_adv.h"
#include "gap_bond_le.h"
#include "gap_conn_le.h"
#include "gap_dtm.h"
#include "gap_le.h"
#include "gap_msg.h"
#include "os_msg.h"
#include "app_msg.h"
#include "profile_server.h"
#include "ttc_ble.h"
#include "crc16btx.h"
#include "ftl.h"
#include "ttc_cmd.h"
#include "ttc_gpio.h"
#include "ttc_passthru.h"
#include "ttc_profile.h"
#include "ttc_uart.h"
#include "board.h"

/*******************************************************************************
* GLOBAL VARIABLES
*/
ttc_ble_obj_t ttcBle;

volatile uint8_t dtm_test_complete = 0;
volatile uint16_t dtm_packet_count = 0;

/*******************************************************************************
* SERVICE TABLE (与 CC2340 保持一致)
* 注：此表仅作参考，实际属性表在 ttc_profile.c 中定义
*/
#if 0
static const ttcProfileServTable_t profileServTable[] =
{
    /* 服务 1: TTC Profile */
    {
        .service = DECLARE_SERV_UUID16(PERI_UUID_TTC_SVER),
        .character = (ttcProfileChar_t[])
        {
            {
                .uuid = DECLARE_CHAR_UUID16(PERI_UUID_TTC_CHAR_TC_WRITE),
                .desc = DECLARE_CHAR_DESC("APP->BLE"),
                .prop = GATT_CHAR_PROP_READ | GATT_CHAR_PROP_WRITE | GATT_CHAR_PROP_WRITE_NO_RSP,
            },
            {
                .uuid = DECLARE_CHAR_UUID16(PERI_UUID_TTC_CHAR_TC_NOTIFY),
                .desc = DECLARE_CHAR_DESC("BLE->APP"),
                .prop = GATT_CHAR_PROP_NOTIFY | GATT_CHAR_PROP_READ,
            },
            {
                .uuid = DECLARE_CHAR_UUID16(PERI_UUID_TTC_CHAR_REG_WRITE),
                .desc = DECLARE_CHAR_DESC("REG_WRITE"),
                .prop = GATT_CHAR_PROP_WRITE,
            },
            {
                .uuid = DECLARE_CHAR_UUID16(PERI_UUID_TTC_CHAR_REG_READ),
                .desc = DECLARE_CHAR_DESC("REG_READ"),
                .prop = GATT_CHAR_PROP_READ,
            },
            {
                .uuid = DECLARE_CHAR_UUID16(PERI_UUID_TTC_CHAR_REG_WR),
                .desc = DECLARE_CHAR_DESC("REG"),
                .prop = GATT_CHAR_PROP_READ | GATT_CHAR_PROP_WRITE,
            },
            { 0 } /* 结束符 */
        }
    }
};
#endif

/*******************************************************************************
* LOCAL VARIABLES
*/
static ttc_ble_gap_cb_t gap_callback = NULL;
static void *evt_queue_handle = NULL;
static void *io_queue_handle  = NULL;
static T_SERVER_ID ttc_srv_id = 0xFF;
static uint8_t app_rw_cmd = CMD_ID_TEST;
static uint8_t app_rsp_buf[AT_CMD_MAX_LEN];
static uint16_t app_rsp_len = 0;
static T_APP_RESULT ttc_ble_gap_callback(uint8_t cb_type, void *p_cb_data);
static void ttc_ble_handle_gap_io_msg(const T_IO_MSG *p_io_msg);

#define TTC_MEMBER_SIZE(type, member)   sizeof(((type *)0)->member)

typedef struct {
    size_t obj_offset;
    size_t cfg_offset;
    size_t size;
} ttc_ble_cfg_field_map_t;

static const ttcBleCfgFlash_t ttc_ble_cfg_defaults = {
    .advInterval = 160,
    .conInterval = 16,
    .slaveLatency = 0,
    .conTimeout = 200,
    .paraTimeout = 2,
    .txPower = TX_POWER_DEFAULT,
    .pairMode = 0,
    .pairCode = 123456,
    .advMfrSpcLen = 0,
    .advFullDataLen = 0,
};

static const ttc_ble_cfg_field_map_t ttc_ble_cfg_field_map[] = {
    { offsetof(ttc_ble_obj_t, devName),      offsetof(ttcBleCfgFlash_t, devName),
      TTC_MEMBER_SIZE(ttcBleCfgFlash_t, devName) },
    { offsetof(ttc_ble_obj_t, advInterval),  offsetof(ttcBleCfgFlash_t, advInterval),
      TTC_MEMBER_SIZE(ttcBleCfgFlash_t, advInterval) },
    { offsetof(ttc_ble_obj_t, conInterval),  offsetof(ttcBleCfgFlash_t, conInterval),
      TTC_MEMBER_SIZE(ttcBleCfgFlash_t, conInterval) },
    { offsetof(ttc_ble_obj_t, slaveLatency), offsetof(ttcBleCfgFlash_t, slaveLatency),
      TTC_MEMBER_SIZE(ttcBleCfgFlash_t, slaveLatency) },
    { offsetof(ttc_ble_obj_t, conTimeout),   offsetof(ttcBleCfgFlash_t, conTimeout),
      TTC_MEMBER_SIZE(ttcBleCfgFlash_t, conTimeout) },
    { offsetof(ttc_ble_obj_t, paraTimeout),  offsetof(ttcBleCfgFlash_t, paraTimeout),
      TTC_MEMBER_SIZE(ttcBleCfgFlash_t, paraTimeout) },
    { offsetof(ttc_ble_obj_t, txPower),      offsetof(ttcBleCfgFlash_t, txPower),
      TTC_MEMBER_SIZE(ttcBleCfgFlash_t, txPower) },
    { offsetof(ttc_ble_obj_t, pairMode),     offsetof(ttcBleCfgFlash_t, pairMode),
      TTC_MEMBER_SIZE(ttcBleCfgFlash_t, pairMode) },
    { offsetof(ttc_ble_obj_t, pairCode),     offsetof(ttcBleCfgFlash_t, pairCode),
      TTC_MEMBER_SIZE(ttcBleCfgFlash_t, pairCode) },
};

static bool ttc_ble_cfg_lengths_valid(const ttcBleCfgFlash_t *cfg)
{
    if (cfg == NULL) {
        return false;
    }

    if (cfg->advMfrSpcLen > sizeof(cfg->advMfrSpc)) {
        return false;
    }

    if (cfg->advFullDataLen > sizeof(cfg->advFullData)) {
        return false;
    }

    return true;
}

static void ttc_ble_cfg_copy_to_obj(const ttcBleCfgFlash_t *cfg)
{
    uint8_t i;

    if (cfg == NULL) {
        return;
    }

    for (i = 0; i < (uint8_t)(sizeof(ttc_ble_cfg_field_map) / sizeof(ttc_ble_cfg_field_map[0])); i++) {
        memcpy(((uint8_t *)&ttcBle) + ttc_ble_cfg_field_map[i].obj_offset,
               ((const uint8_t *)cfg) + ttc_ble_cfg_field_map[i].cfg_offset,
               ttc_ble_cfg_field_map[i].size);
    }

    memcpy(ttcBle.advMfrSpc, cfg->advMfrSpc, cfg->advMfrSpcLen);
    ttcBle.advMfrSpcLen = cfg->advMfrSpcLen;
    memset(ttcBle.advMfrSpc + ttcBle.advMfrSpcLen, 0,
           sizeof(ttcBle.advMfrSpc) - ttcBle.advMfrSpcLen);

    memcpy(ttcBle.advFullData, cfg->advFullData, cfg->advFullDataLen);
    ttcBle.advFullDataLen = cfg->advFullDataLen;
    memset(ttcBle.advFullData + ttcBle.advFullDataLen, 0,
           sizeof(ttcBle.advFullData) - ttcBle.advFullDataLen);

    ttcBle.devName[sizeof(ttcBle.devName) - 1U] = '\0';
}

static void ttc_ble_cfg_copy_from_obj(ttcBleCfgFlash_t *cfg)
{
    uint8_t i;

    if (cfg == NULL) {
        return;
    }

    memset(cfg, 0, sizeof(*cfg));

    for (i = 0; i < (uint8_t)(sizeof(ttc_ble_cfg_field_map) / sizeof(ttc_ble_cfg_field_map[0])); i++) {
        memcpy(((uint8_t *)cfg) + ttc_ble_cfg_field_map[i].cfg_offset,
               ((const uint8_t *)&ttcBle) + ttc_ble_cfg_field_map[i].obj_offset,
               ttc_ble_cfg_field_map[i].size);
    }

    cfg->devName[sizeof(cfg->devName) - 1U] = '\0';
    cfg->advMfrSpcLen = (ttcBle.advMfrSpcLen <= sizeof(cfg->advMfrSpc)) ?
                        ttcBle.advMfrSpcLen : (uint8_t)sizeof(cfg->advMfrSpc);
    memcpy(cfg->advMfrSpc, ttcBle.advMfrSpc, cfg->advMfrSpcLen);

    cfg->advFullDataLen = (ttcBle.advFullDataLen <= sizeof(cfg->advFullData)) ?
                          ttcBle.advFullDataLen : (uint8_t)sizeof(cfg->advFullData);
    memcpy(cfg->advFullData, ttcBle.advFullData, cfg->advFullDataLen);
}

/*******************************************************************************
 * @brief  构造默认设备名
 * @return none
 ******************************************************************************/
static void ttc_ble_build_default_name(void)
{
    uint8_t mac[6] = {0};

    gap_get_param(GAP_PARAM_BD_ADDR, mac);
    snprintf((char *)ttcBle.devName, sizeof(ttcBle.devName),
             "BLE#0x%02X%02X%02X%02X%02X%02X",
             mac[5], mac[4], mac[3], mac[2], mac[1], mac[0]);
}

/*******************************************************************************
 * @brief  构造广播数据
 * @return none
 ******************************************************************************/
static void ttc_ble_build_adv_data(void)
{
    uint8_t mac[6] = {0};
    uint8_t name_len = (uint8_t)strlen((const char *)ttcBle.devName);
    uint8_t tx_power = (uint8_t)ttcCmd_idxToTxPower(ttcBle.txPower);
    uint8_t adv_len = 0;
    uint8_t mfr_len = ttcBle.advMfrSpcLen;

    memset(ttcBle.advData, 0, sizeof(ttcBle.advData));
    memset(ttcBle.scanRespData, 0, sizeof(ttcBle.scanRespData));

    gap_get_param(GAP_PARAM_BD_ADDR, mac);

    if (ttcBle.advFullDataLen > 0U) {
        memcpy(ttcBle.advData, ttcBle.advFullData, ttcBle.advFullDataLen);
        ttcBle.advDataLen = ttcBle.advFullDataLen;
        goto build_scan_rsp;
    }

    /* Flags */
    ttcBle.advData[adv_len++] = 0x02;
    ttcBle.advData[adv_len++] = GAP_ADTYPE_FLAGS;
    ttcBle.advData[adv_len++] = GAP_ADTYPE_FLAGS_GENERAL | GAP_ADTYPE_FLAGS_BREDR_NOT_SUPPORTED;

    /* 16-bit Service UUID (与 CC2340 默认广播格式保持一致) */
    ttcBle.advData[adv_len++] = 0x03;
    ttcBle.advData[adv_len++] = GAP_ADTYPE_16BIT_MORE;
    ttcBle.advData[adv_len++] = LO_WORD(PERI_UUID_TTC_SVER);
    ttcBle.advData[adv_len++] = HI_WORD(PERI_UUID_TTC_SVER);

    if (mfr_len == 0U) {
        memcpy(ttcBle.advMfrSpc, mac, sizeof(mac));
        mfr_len = sizeof(mac);
        ttcBle.advMfrSpcLen = mfr_len;
    }

    /* 默认附带厂商自定义数据，这里默认写入 MAC，便于和 CC2340 行为对齐 */
    if ((adv_len + 2U + mfr_len) <= TTC_BLE_MAX_ADV_DATA_LEN) {
        ttcBle.advData[adv_len++] = (uint8_t)(mfr_len + 1U);
        ttcBle.advData[adv_len++] = GAP_ADTYPE_MANUFACTURER_SPECIFIC;
        memcpy(&ttcBle.advData[adv_len], ttcBle.advMfrSpc, mfr_len);
        adv_len = (uint8_t)(adv_len + mfr_len);
    }

    ttcBle.advDataLen = adv_len;

build_scan_rsp:
    /* Scan Response: 先放发射功率，再放本地名称 */
    ttcBle.scanRespData[0] = 0x02;
    ttcBle.scanRespData[1] = GAP_ADTYPE_POWER_LEVEL;
    ttcBle.scanRespData[2] = tx_power;

    if (name_len > (TTC_BLE_MAX_ADV_DATA_LEN - 5U)) {
        name_len = TTC_BLE_MAX_ADV_DATA_LEN - 5U;
    }

    ttcBle.scanRespData[3] = (uint8_t)(name_len + 1U);
    ttcBle.scanRespData[4] = GAP_ADTYPE_LOCAL_NAME_COMPLETE;
    memcpy(&ttcBle.scanRespData[5], ttcBle.devName, name_len);
    ttcBle.scanRespDataLen = (uint8_t)(name_len + 5U);
}

/*******************************************************************************
 * @brief  应用广播参数到协议栈
 * @return none
 ******************************************************************************/
static void ttc_ble_apply_adv_params(void)
{
    uint8_t  adv_type = GAP_ADTYPE_ADV_IND;
    uint8_t  adv_direct_type = GAP_REMOTE_ADDR_LE_PUBLIC;
    uint8_t  adv_direct_addr[GAP_BD_ADDR_LEN] = {0};
    uint8_t  adv_ch = GAP_ADVCHAN_ALL;
    uint8_t  adv_filter = GAP_ADV_FILTER_ANY;

    le_set_gap_param(GAP_PARAM_DEVICE_NAME, (uint8_t)strlen((char *)ttcBle.devName), ttcBle.devName);
    le_adv_set_param(GAP_PARAM_ADV_EVENT_TYPE, sizeof(adv_type), &adv_type);
    le_adv_set_param(GAP_PARAM_ADV_DIRECT_ADDR_TYPE, sizeof(adv_direct_type), &adv_direct_type);
    le_adv_set_param(GAP_PARAM_ADV_DIRECT_ADDR, sizeof(adv_direct_addr), adv_direct_addr);
    le_adv_set_param(GAP_PARAM_ADV_INTERVAL_MIN, sizeof(ttcBle.advInterval), &ttcBle.advInterval);
    le_adv_set_param(GAP_PARAM_ADV_INTERVAL_MAX, sizeof(ttcBle.advInterval), &ttcBle.advInterval);
    le_adv_set_param(GAP_PARAM_ADV_CHANNEL_MAP, sizeof(adv_ch), &adv_ch);
    le_adv_set_param(GAP_PARAM_ADV_FILTER_POLICY, sizeof(adv_filter), &adv_filter);
    le_adv_set_param(GAP_PARAM_ADV_DATA, ttcBle.advDataLen, ttcBle.advData);
    le_adv_set_param(GAP_PARAM_SCAN_RSP_DATA, ttcBle.scanRespDataLen, ttcBle.scanRespData);
}

/*******************************************************************************
 * @brief  刷新广播数据
 * @return none
 ******************************************************************************/
static void ttc_ble_refresh_adv(void)
{
    ttc_ble_build_adv_data();
    ttc_ble_apply_adv_params();
}

/*******************************************************************************
 * @brief  初始化 GAP / Bond 参数
 * @return none
 ******************************************************************************/
static void ttc_ble_gap_param_init(void)
{
    uint16_t appearance = GAP_GATT_APPEARANCE_UNKNOWN;
    uint8_t slave_init_mtu_req = false;
    uint8_t auth_pair_mode = GAP_PAIRING_MODE_PAIRABLE;
    uint8_t auth_oob = false;
    uint8_t auth_use_fix_passkey = false;
    uint16_t auth_flags = GAP_AUTHEN_BIT_BONDING_FLAG;
    uint16_t auth_sec_req_flags = GAP_AUTHEN_BIT_BONDING_FLAG;
    uint8_t auth_io_cap = GAP_IO_CAP_NO_INPUT_NO_OUTPUT;
    uint32_t auth_fix_passkey = ttcBle.pairCode;

    if (ttcBle.pairMode == 2) {
        auth_flags |= GAP_AUTHEN_BIT_MITM_FLAG;
        auth_sec_req_flags |= GAP_AUTHEN_BIT_MITM_FLAG;
        auth_io_cap = GAP_IO_CAP_DISPLAY_ONLY;
        auth_use_fix_passkey = true;
    }

    le_set_gap_param(GAP_PARAM_DEVICE_NAME, (uint8_t)strlen((char *)ttcBle.devName), ttcBle.devName);
    le_set_gap_param(GAP_PARAM_APPEARANCE, sizeof(appearance), &appearance);
    le_set_gap_param(GAP_PARAM_SLAVE_INIT_GATT_MTU_REQ, sizeof(slave_init_mtu_req),
                     &slave_init_mtu_req);

    gap_set_param(GAP_PARAM_BOND_PAIRING_MODE, sizeof(auth_pair_mode), &auth_pair_mode);
    gap_set_param(GAP_PARAM_BOND_AUTHEN_REQUIREMENTS_FLAGS, sizeof(auth_flags), &auth_flags);
    gap_set_param(GAP_PARAM_BOND_IO_CAPABILITIES, sizeof(auth_io_cap), &auth_io_cap);
    gap_set_param(GAP_PARAM_BOND_OOB_ENABLED, sizeof(auth_oob), &auth_oob);

    le_bond_set_param(GAP_PARAM_BOND_FIXED_PASSKEY, sizeof(auth_fix_passkey), &auth_fix_passkey);
    le_bond_set_param(GAP_PARAM_BOND_FIXED_PASSKEY_ENABLE, sizeof(auth_use_fix_passkey),
                      &auth_use_fix_passkey);
    le_bond_set_param(GAP_PARAM_BOND_SEC_REQ_REQUIREMENT, sizeof(auth_sec_req_flags),
                      &auth_sec_req_flags);
}

/*******************************************************************************
 * @brief  根据连接状态决定是否重启广播
 * @return none
 ******************************************************************************/
static void ttc_ble_adv_restart_if_needed(void)
{
    if (ttcBle.advEnable && ttc_ble_get_conn_num(TTC_BLE_ROLE_ALL) < TTC_BLE_MAX_CONNS) {
        le_adv_stop();
        le_adv_start();
    }
}

/*******************************************************************************
 * @brief  更新 STATE 引脚输出
 * @return none
 ******************************************************************************/
static void ttc_ble_update_state_pin(void)
{
    uint8_t connected = 0;

    for (uint8_t i = 0; i < TTC_BLE_MAX_CONNS; i++) {
        if (ttcBle.connStateSendFlag[i]) {
            connected = 1;
            break;
        }
    }

    ttc_gpio_write(BLE_STATE_PIN, connected);
}

/*******************************************************************************
 * @brief  统一处理连接状态主动上报和状态引脚
 * @param  connIndex 连接索引
 * @param  connected true=连接, false=断开
 * @return none
 ******************************************************************************/
static void ttc_ble_conn_state_change(uint8_t connIndex, bool connected)
{
    if (connIndex >= TTC_BLE_MAX_CONNS) {
        return;
    }

    if (connected) {
        if (!ttcBle.connStateSendFlag[connIndex]) {
            ttcCmd_atRsp(connIndex, AT_RSP_CONN_SUCCESS);
        }
        ttcBle.connStateSendFlag[connIndex] = true;
    } else {
        if (ttcBle.connStateSendFlag[connIndex]) {
            ttcCmd_atRsp(connIndex, AT_RSP_CONN_STOP);
        }
        ttcBle.connStateSendFlag[connIndex] = false;
    }

    ttc_ble_update_state_pin();
}

/*******************************************************************************
 * @brief  处理连接建立事件
 * @param  conn_id 连接 ID
 * @return none
 ******************************************************************************/
static void ttc_ble_handle_connected(uint8_t conn_id)
{
    uint8_t idx = 0xFF;
    uint8_t remote_addr_type = GAP_REMOTE_ADDR_LE_PUBLIC;

    for (uint8_t i = 0; i < TTC_BLE_MAX_CONNS; i++) {
        if (ttcBle.connList[i].connHandle == TTC_BLE_CONNHANDLE_INVALID) {
            idx = i;
            break;
        }
    }

    if (idx == 0xFF) {
        le_disconnect(conn_id);
        return;
    }

    ttcBle.connList[idx].connHandle = conn_id;
    ttcBle.connList[idx].role = TTC_BLE_ROLE_PERIPH;
    ttcBle.connList[idx].notifyEnabled = 0;
    ttcBle.connList[idx].mtu = 20;
    le_get_conn_param(GAP_PARAM_CONN_INTERVAL, &ttcBle.connList[idx].connInterval, conn_id);
    le_get_conn_addr(conn_id, ttcBle.connList[idx].mac, &remote_addr_type);
    ttcPassthru_onConnect(conn_id, 23);
    ttc_ble_conn_state_change(idx, true);
    ttc_ble_adv_restart_if_needed();
}

/*******************************************************************************
 * @brief  处理连接断开事件
 * @param  conn_id    连接 ID
 * @param  disc_cause 断开原因
 * @return none
 ******************************************************************************/
static void ttc_ble_handle_disconnected(uint8_t conn_id, uint16_t disc_cause)
{
    uint8_t idx = ttc_ble_get_conn_index(conn_id);
    (void)disc_cause;

    if (idx < TTC_BLE_MAX_CONNS) {
        ttcBle.connList[idx].disReason = (uint8_t)disc_cause;
        ttcBle.connList[idx].connHandle = TTC_BLE_CONNHANDLE_INVALID;
        ttcBle.connList[idx].mtu = 20;
        ttcBle.connList[idx].notifyEnabled = 0;
        ttcPassthru_onDisconnect();
        ttc_ble_conn_state_change(idx, false);
    }

    ttc_ble_adv_restart_if_needed();
}

/*******************************************************************************
 * @brief  Profile 回调函数
 * @param  service_id 服务ID
 * @param  p_data     回调数据
 * @return T_APP_RESULT
 ******************************************************************************/
static T_APP_RESULT ttc_ble_profile_callback(T_SERVER_ID service_id, void *p_data)
{
    if (service_id == SERVICE_PROFILE_GENERAL_ID) {
        T_SERVER_APP_CB_DATA *p_param = (T_SERVER_APP_CB_DATA *)p_data;
        if (p_param->eventId == PROFILE_EVT_SEND_DATA_COMPLETE) {
            ttcPassthru_notifyDone();
        }
    }

    return APP_RESULT_SUCCESS;
}

/*******************************************************************************
 * @brief  正常模式 GAP 初始化
 * @return none
 ******************************************************************************/
void ttc_ble_gap_init(void)
{
    if (ttcBle.devName[0] == '\0') {
        ttc_ble_build_default_name();
    }
    ttc_ble_gap_param_init();
    ttc_ble_refresh_adv();
    le_register_app_cb(ttc_ble_gap_callback);
}

/*******************************************************************************
 * @brief  蓝牙初始化
 * @return none
 ******************************************************************************/
void ttc_ble_init(void)
{
    memset(&ttcBle, 0, sizeof(ttcBle));
    ttc_ble_cfg_copy_to_obj(&ttc_ble_cfg_defaults);
    ttcBle.advEnable = 1;
    ttcBle.rxGain = 1;
    ttcBle.bleDataTxChan = 0;
    ttcBle.bleDataRxChan = 0;
    ttcBle.funState0 = 0;
    ttcBle.funState1 = 0;
    ttcBle.wakeupPinEnableState = UART_WAKEUP_ENABLE_LEVEL ? 1U : 0U;
    ttcBle.intPinEnableState = UART_INT_ENABLE_LEVEL ? 1U : 0U;
    ttcBle.intPinRelease10ms = UART_INT_RELEASE_10MS ? 1U : 0U;
    ttcBle.wakeDelayTx10ms = UART_WAKE_DELAY_TX_10MS ? 1U : 0U;
    ttcBle.tcHandleWrite = TTC_PT_HANDLE_TC_WRITE;
    ttcBle.tcHandleNotify = TTC_PT_HANDLE_TC_NOTIFY;
    ttcBle.cmdHandleWrite = TTC_PT_HANDLE_REG_WRITE;
    ttcBle.cmdHandleRead = TTC_PT_HANDLE_REG_READ;
    ttcBle.cmdHandleWR = TTC_PT_HANDLE_REG_WR;
    app_rw_cmd = CMD_ID_TEST;
    app_rsp_len = 0;

    for (uint8_t i = 0; i < TTC_BLE_MAX_CONNS; i++) {
        ttcBle.connList[i].connHandle = TTC_BLE_CONNHANDLE_INVALID;
        ttcBle.connList[i].mtu = 20;
    }

    ttc_gpio_init_pin(BLE_STATE_PIN, GPIO_MODE_OUTPUT_PP);
    ttc_gpio_write(BLE_STATE_PIN, 0);

    ttc_ble_load_config();
}

static uint16_t ttc_ble_cfg_crc(const ttcBleCfgFlash_t *p)
{
    uint16_t crc = BTXFCS_INIT;

    if (!ttc_ble_cfg_lengths_valid(p)) {
        return 0U;
    }

    crc = btxfcs(crc, (uint8_t *)p->devName, sizeof(p->devName));
    crc = btxfcs(crc, (uint8_t *)&p->advInterval, sizeof(p->advInterval));
    crc = btxfcs(crc, (uint8_t *)&p->conInterval, sizeof(p->conInterval));
    crc = btxfcs(crc, (uint8_t *)&p->slaveLatency, sizeof(p->slaveLatency));
    crc = btxfcs(crc, (uint8_t *)&p->conTimeout, sizeof(p->conTimeout));
    crc = btxfcs(crc, (uint8_t *)&p->paraTimeout, sizeof(p->paraTimeout));
    crc = btxfcs(crc, (uint8_t *)&p->txPower, sizeof(p->txPower));
    crc = btxfcs(crc, (uint8_t *)&p->pairMode, sizeof(p->pairMode));
    crc = btxfcs(crc, (uint8_t *)&p->pairCode, sizeof(p->pairCode));
    crc = btxfcs(crc, (uint8_t *)p->advMfrSpc, p->advMfrSpcLen);
    crc = btxfcs(crc, (uint8_t *)p->advFullData, p->advFullDataLen);
    return crc;
}

void ttc_ble_save_config(void)
{
    ttcBleCfgFlash_t cfg;
    ttc_ble_cfg_copy_from_obj(&cfg);
    cfg.sign = TTC_BLE_CFG_SIGN;
    cfg.crc = ttc_ble_cfg_crc(&cfg);

    ftl_save(&cfg, TTC_FTL_OFFSET_BLE_CFG, sizeof(cfg));
}

void ttc_ble_restore_factory_config(bool preserve_name)
{
    uint8_t dev_name[TTC_BLE_DEVICE_NAME_LEN + 1];

    memcpy(dev_name, ttcBle.devName, sizeof(dev_name));
    dev_name[sizeof(dev_name) - 1U] = '\0';

    ttc_ble_cfg_copy_to_obj(&ttc_ble_cfg_defaults);

    if (preserve_name) {
        memcpy(ttcBle.devName, dev_name, sizeof(ttcBle.devName));
        ttcBle.devName[sizeof(ttcBle.devName) - 1U] = '\0';
    }

    ttc_ble_save_config();
}

bool ttc_ble_load_config(void)
{
    ttcBleCfgFlash_t cfg;
    memset(&cfg, 0, sizeof(cfg));

    if (ftl_load(&cfg, TTC_FTL_OFFSET_BLE_CFG, sizeof(cfg)) != 0) {
        return false;
    }

    if (cfg.sign != TTC_BLE_CFG_SIGN) {
        return false;
    }

    if (!ttc_ble_cfg_lengths_valid(&cfg)) {
        return false;
    }

    uint16_t calc_crc = ttc_ble_cfg_crc(&cfg);
    if (calc_crc != cfg.crc) {
        return false;
    }

    if (cfg.advInterval < 32 || cfg.advInterval > 16384) {
        return false;
    }
    if (cfg.conInterval < 6 || cfg.conInterval > 3200) {
        return false;
    }
    if (cfg.txPower > 15) {
        return false;
    }
    if (cfg.pairMode > 2) {
        return false;
    }

    ttc_ble_cfg_copy_to_obj(&cfg);

    return true;
}

void ttc_ble_erase_config(void)
{
    ttcBleCfgFlash_t cfg;
    memset(&cfg, 0xFF, sizeof(cfg));
    ftl_save(&cfg, TTC_FTL_OFFSET_BLE_CFG, sizeof(cfg));
    memset(&cfg, 0xFF, sizeof(cfg));
    ftl_save(&cfg, TTC_FTL_OFFSET_UART_CFG, sizeof(cfg));
}

uint8_t ttc_ble_get_fun_state0(void)
{
    return ttcBle.funState0;
}

uint8_t ttc_ble_get_fun_state1(void)
{
    return ttcBle.funState1;
}

/*******************************************************************************
 * @brief  注册 GAP 回调
 * @param  cb 回调函数
 * @return none
 ******************************************************************************/
void ttc_ble_register_gap_cb(ttc_ble_gap_cb_t cb)
{
    gap_callback = cb;
}

/*******************************************************************************
 * @brief  GAP 回调处理
 * @param  cb_type 类型
 * @param  p_cb_data 数据
 * @return T_APP_RESULT
 ******************************************************************************/
static T_APP_RESULT ttc_ble_gap_callback(uint8_t cb_type, void *p_cb_data)
{
    T_LE_CB_DATA *p_data = (T_LE_CB_DATA *)p_cb_data;

    switch (cb_type) {
    case GAP_MSG_LE_DTM_RECEIVER_TEST:
#if F_BT_LE_5_0_SUPPORT
    case GAP_MSG_LE_DTM_ENHANCED_RECEIVER_TEST:
#endif
        if (p_data->le_cause.cause == 0) {
            uint8_t rsp[] = {0x04, 0x0F, 0x04, 0x00, 0x01, 0x1D, 0x20};
            ttc_uart_send(rsp, sizeof(rsp));
        }
        break;

    case GAP_MSG_LE_DTM_TRANSMITTER_TEST:
#if F_BT_LE_5_0_SUPPORT
    case GAP_MSG_LE_DTM_ENHANCED_TRANSMITTER_TEST:
#endif
        if (p_data->le_cause.cause == 0) {
            uint8_t rsp[] = {0x04, 0x0F, 0x04, 0x00, 0x01, 0x1E, 0x20};
            ttc_uart_send(rsp, sizeof(rsp));
        }
        break;

    case GAP_MSG_LE_DTM_TEST_END:
        dtm_packet_count = p_data->p_le_dtm_test_end_rsp->num_pkts;
        dtm_test_complete = 1;
        break;

    default:
        break;
    }

    if (gap_callback != NULL) {
        return gap_callback(cb_type, p_cb_data);
    }

    return APP_RESULT_SUCCESS;
}

static void ttc_ble_handle_gap_io_msg(const T_IO_MSG *p_io_msg)
{
    T_LE_GAP_MSG gap_msg;

    if (p_io_msg == NULL) {
        return;
    }

    if (p_io_msg->type == IO_MSG_TYPE_OTHERS) {
        switch (p_io_msg->subtype) {
        case TTC_IO_MSG_SUBTYPE_SYNC_CONN_PARAM:
        {
            uint8_t i;
            for (i = 0; i < TTC_BLE_MAX_CONNS; i++) {
                if (ttcBle.connList[i].connHandle != TTC_BLE_CONNHANDLE_INVALID) {
                    ttc_ble_update_conn_param(ttcBle.connList[i].connHandle);
                }
            }
            return;
        }

        case TTC_IO_MSG_SUBTYPE_UART_WAKEUP:
        case TTC_IO_MSG_SUBTYPE_UART_SLEEP:
            ttc_uart_handle_wakeup_state(ttc_gpio_read(WAKEUP_PIN));
            return;

        case TTC_IO_MSG_SUBTYPE_UART_RX_DATA:
            /* UART RX 中断已把数据搬进 ring buffer，这里只负责唤醒任务继续跑 parser。 */
            return;

        default:
            return;
        }
    }

    if (p_io_msg->type != IO_MSG_TYPE_BT_STATUS) {
        return;
    }

    memcpy(&gap_msg, &p_io_msg->u.param, sizeof(p_io_msg->u.param));

    switch (p_io_msg->subtype) {
    case GAP_MSG_LE_DEV_STATE_CHANGE:
    {
        T_GAP_DEV_STATE new_state = gap_msg.msg_data.gap_dev_state_change.new_state;
        if (new_state.gap_init_state == GAP_INIT_STATE_STACK_READY && ttcBle.advEnable) {
            le_adv_start();
        }
        break;
    }

    case GAP_MSG_LE_CONN_STATE_CHANGE:
    {
        T_GAP_CONN_STATE new_state = (T_GAP_CONN_STATE)gap_msg.msg_data.gap_conn_state_change.new_state;
        uint8_t conn_id = gap_msg.msg_data.gap_conn_state_change.conn_id;
        uint16_t disc_cause = gap_msg.msg_data.gap_conn_state_change.disc_cause;

        if (new_state == GAP_CONN_STATE_CONNECTED) {
            ttc_ble_handle_connected(conn_id);
        } else if (new_state == GAP_CONN_STATE_DISCONNECTED) {
            ttc_ble_handle_disconnected(conn_id, disc_cause);
        }
        break;
    }

    case GAP_MSG_LE_CONN_MTU_INFO:
    {
        T_GAP_CONN_MTU_INFO *mi = &gap_msg.msg_data.gap_conn_mtu_info;
        uint8_t idx = ttc_ble_get_conn_index(mi->conn_id);
        if (idx < TTC_BLE_MAX_CONNS) {
            ttcBle.connList[idx].mtu = (mi->mtu_size > 3) ? (uint16_t)(mi->mtu_size - 3) : 20;
            ttcPassthru_onMtuUpdate(mi->conn_id, mi->mtu_size);
        }
        break;
    }

    case GAP_MSG_LE_CONN_PARAM_UPDATE:
    {
        T_GAP_CONN_PARAM_UPDATE *up = &gap_msg.msg_data.gap_conn_param_update;
        uint8_t idx = ttc_ble_get_conn_index(up->conn_id);
        if (idx < TTC_BLE_MAX_CONNS) {
            le_get_conn_param(GAP_PARAM_CONN_INTERVAL, &ttcBle.connList[idx].connInterval,
                              up->conn_id);
        }
        break;
    }

    case GAP_MSG_LE_AUTHEN_STATE_CHANGE:
    {
        T_GAP_AUTHEN_STATE *auth = &gap_msg.msg_data.gap_authen_state;
        if (auth->new_state == GAP_AUTHEN_STATE_COMPLETE && auth->status != GAP_SUCCESS) {
            le_disconnect(auth->conn_id);
        }
        break;
    }

    case GAP_MSG_LE_BOND_JUST_WORK:
        le_bond_just_work_confirm(gap_msg.msg_data.gap_bond_just_work_conf.conn_id,
                                  GAP_CFM_CAUSE_ACCEPT);
        break;

    case GAP_MSG_LE_BOND_USER_CONFIRMATION:
        le_bond_user_confirm(gap_msg.msg_data.gap_bond_user_conf.conn_id, GAP_CFM_CAUSE_ACCEPT);
        break;

    case GAP_MSG_LE_BOND_PASSKEY_DISPLAY:
        le_bond_passkey_display_confirm(gap_msg.msg_data.gap_bond_passkey_display.conn_id,
                                        GAP_CFM_CAUSE_ACCEPT);
        break;

    case GAP_MSG_LE_BOND_PASSKEY_INPUT:
        le_bond_passkey_input_confirm(gap_msg.msg_data.gap_bond_passkey_input.conn_id,
                                      ttcBle.pairCode, GAP_CFM_CAUSE_ACCEPT);
        break;

    default:
        break;
    }
}

/*******************************************************************************
 * @brief  启动 PTM 模式
 * @return none
 ******************************************************************************/
void ttc_ble_start_ptm(void)
{
    le_register_app_cb(ttc_ble_gap_callback);
    os_msg_queue_create(&io_queue_handle, 0x20, sizeof(T_IO_MSG));
    os_msg_queue_create(&evt_queue_handle, 0x20, sizeof(uint8_t));
    gap_start_bt_stack(evt_queue_handle, io_queue_handle, 0x20);
}

/*******************************************************************************
 * @brief  Profile 初始化
 * @return none
 ******************************************************************************/
void ttc_ble_profile_init(void)
{
    server_init(1);
    ttc_srv_id = ttc_profile_add_service();
    server_register_app_cb(ttc_ble_profile_callback);
}

/*******************************************************************************
 * @brief  启动蓝牙
 * @return none
 ******************************************************************************/
void ttc_ble_start(void)
{
    os_msg_queue_create(&io_queue_handle, 0x20, sizeof(T_IO_MSG));
    os_msg_queue_create(&evt_queue_handle, 0x20, sizeof(uint8_t));
    gap_start_bt_stack(evt_queue_handle, io_queue_handle, 0x20);
}

/*******************************************************************************
 * @brief  广播初始化
 * @return none
 ******************************************************************************/
void ttc_ble_adv_init(void)
{
    ttc_ble_refresh_adv();
    ttc_ble_adv_restart_if_needed();
}

/*******************************************************************************
 * @brief  广播使能
 * @param  flag 1=使能, 0=禁止
 * @return none
 ******************************************************************************/
void ttc_ble_adv_enable(uint8_t flag)
{
    ttcBle.advEnable = flag ? 1U : 0U;
    if (ttcBle.advEnable) {
        ttc_ble_adv_restart_if_needed();
    } else {
        le_adv_stop();
    }
}

/*******************************************************************************
 * @brief  获取当前连接数
 * @param  role 角色
 * @return 连接数
 ******************************************************************************/
uint8_t ttc_ble_get_conn_num(ttc_ble_role_t role)
{
    uint8_t num = 0;
    for (uint8_t i = 0; i < TTC_BLE_MAX_CONNS; i++) {
        if (ttcBle.connList[i].connHandle != TTC_BLE_CONNHANDLE_INVALID) {
            if (role == TTC_BLE_ROLE_ALL || ttcBle.connList[i].role == role) {
                num++;
            }
        }
    }
    return num;
}

/*******************************************************************************
 * @brief  获取连接句柄
 * @param  connIndex 索引
 * @return 连接句柄
 ******************************************************************************/
uint16_t ttc_ble_get_conn_handle(uint8_t connIndex)
{
    if (connIndex < TTC_BLE_MAX_CONNS) {
        return ttcBle.connList[connIndex].connHandle;
    }
    return TTC_BLE_CONNHANDLE_INVALID;
}

/*******************************************************************************
 * @brief  根据句柄获取索引
 * @param  connHandle 句柄
 * @return 索引
 ******************************************************************************/
uint8_t ttc_ble_get_conn_index(uint16_t connHandle)
{
    for (uint8_t i = 0; i < TTC_BLE_MAX_CONNS; i++) {
        if (ttcBle.connList[i].connHandle == connHandle) {
            return i;
        }
    }
    return 0xFF;
}

/*******************************************************************************
 * @brief  获取连接状态
 * @param  connIndex 索引
 * @return 状态
 ******************************************************************************/
uint8_t ttc_ble_get_conn_state(uint8_t connIndex)
{
    if (connIndex >= TTC_BLE_MAX_CONNS) {
        return 0;
    }
    return (ttcBle.connList[connIndex].connHandle != TTC_BLE_CONNHANDLE_INVALID) ? 1U : 0U;
}

/*******************************************************************************
 * @brief  断开指定连接
 * @param  connIndex 索引
 * @return none
 ******************************************************************************/
void ttc_ble_disconnect(uint8_t connIndex)
{
    if (connIndex < TTC_BLE_MAX_CONNS &&
        ttcBle.connList[connIndex].connHandle != TTC_BLE_CONNHANDLE_INVALID) {
        le_disconnect((uint8_t)ttcBle.connList[connIndex].connHandle);
    }
}

/*******************************************************************************
 * @brief  断开所有连接
 * @return none
 ******************************************************************************/
void ttc_ble_disconnect_all(void)
{
    for (uint8_t i = 0; i < TTC_BLE_MAX_CONNS; i++) {
        ttc_ble_disconnect(i);
    }
}

/*******************************************************************************
 * @brief  获取 MAC 地址
 * @param  mac 接收缓冲区
 * @return none
 ******************************************************************************/
void ttc_ble_get_mac(uint8_t *mac)
{
    if (mac != NULL) {
        gap_get_param(GAP_PARAM_BD_ADDR, mac);
    }
}

/*******************************************************************************
 * @brief  获取事件队列句柄
 * @return 句柄
 ******************************************************************************/
void *ttc_ble_get_evt_queue(void)
{
    return evt_queue_handle;
}

/*******************************************************************************
 * @brief  获取 IO 队列句柄
 * @return 句柄
 ******************************************************************************/
void *ttc_ble_get_io_queue(void)
{
    return io_queue_handle;
}

bool ttc_ble_post_io_message(uint16_t type, uint16_t subtype, uint32_t param)
{
    T_IO_MSG io_msg;
    uint8_t event = EVENT_IO_TO_APP;

    if (io_queue_handle == NULL || evt_queue_handle == NULL) {
        return false;
    }

    io_msg.type = type;
    io_msg.subtype = subtype;
    io_msg.u.param = param;

    if (os_msg_send(io_queue_handle, &io_msg, 0)) {
        /* 只要成功往 IO 队列塞了消息，就必须往事件队列发一个信号唤醒任务。 */
        if (!os_msg_send(evt_queue_handle, &event, 0)) {
            /* 如果事件队列满了，说明任务已经有事要做了，其实也没关系，但返回 false 记录状态。 */
            return false;
        }
        return true;
    }

    return false;
}

void ttc_ble_handle_io_msg(void *p_io_msg)
{
    ttc_ble_handle_gap_io_msg((const T_IO_MSG *)p_io_msg);
}

/*******************************************************************************
 * @brief  设置发射功率
 * @param  idx 功率索引
 * @return none
 ******************************************************************************/
void ttc_ble_set_tx_power(uint8_t idx)
{
    ttcBle.txPower = idx;
    le_adv_set_tx_power(GAP_ADV_TX_POW_SET_1M, idx);

    for (uint8_t i = 0; i < TTC_BLE_MAX_CONNS; i++) {
        if (ttcBle.connList[i].connHandle != TTC_BLE_CONNHANDLE_INVALID) {
            le_set_conn_tx_power((uint8_t)ttcBle.connList[i].connHandle, false, idx);
        }
    }
}

/*******************************************************************************
 * @brief  读取 RSSI
 * @param  connIndex 索引
 * @return RSSI 值
 ******************************************************************************/
int8_t ttc_ble_read_rssi(uint8_t connIndex)
{
    if (connIndex >= TTC_BLE_MAX_CONNS ||
        ttcBle.connList[connIndex].connHandle == TTC_BLE_CONNHANDLE_INVALID) {
        return 0;
    }
    return ttcBle.connList[connIndex].rssi;
}

/*******************************************************************************
 * @brief  设置配对模式
 * @return none
 ******************************************************************************/
void ttc_ble_set_pair_mode(void)
{
    uint8_t  auth_pair_mode = GAP_PAIRING_MODE_PAIRABLE;
    uint8_t  auth_oob = false;
    uint8_t  use_fix_passkey = false;
    uint16_t auth_flags = GAP_AUTHEN_BIT_BONDING_FLAG;
    uint16_t sec_req_flags = GAP_AUTHEN_BIT_BONDING_FLAG;
    uint8_t  io_cap = (uint8_t)GAP_IO_CAP_NO_INPUT_NO_OUTPUT;
    uint32_t fix_passkey = ttcBle.pairCode;

    if (ttcBle.pairMode == 2) {
        io_cap = (uint8_t)GAP_IO_CAP_DISPLAY_ONLY;
        auth_flags |= GAP_AUTHEN_BIT_MITM_FLAG;
        sec_req_flags |= GAP_AUTHEN_BIT_MITM_FLAG;
        use_fix_passkey = true;
    }

    gap_set_param(GAP_PARAM_BOND_PAIRING_MODE, sizeof(auth_pair_mode), &auth_pair_mode);
    gap_set_param(GAP_PARAM_BOND_OOB_ENABLED, sizeof(auth_oob), &auth_oob);
    gap_set_param(GAP_PARAM_BOND_IO_CAPABILITIES, sizeof(io_cap), &io_cap);
    gap_set_param(GAP_PARAM_BOND_AUTHEN_REQUIREMENTS_FLAGS, sizeof(auth_flags), &auth_flags);
    le_bond_set_param(GAP_PARAM_BOND_FIXED_PASSKEY, sizeof(fix_passkey), &fix_passkey);
    le_bond_set_param(GAP_PARAM_BOND_FIXED_PASSKEY_ENABLE, sizeof(use_fix_passkey),
                      &use_fix_passkey);
    le_bond_set_param(GAP_PARAM_BOND_SEC_REQ_REQUIREMENT, sizeof(sec_req_flags),
                      &sec_req_flags);
}

/*******************************************************************************
 * @brief  发送通知
 * @param  connHandle 连接句柄
 * @param  charHandle 特征句柄
 * @param  pData      数据
 * @param  len        长度
 * @return 0=成功, -1=失败
 ******************************************************************************/
int ttc_ble_send_notify(uint16_t connHandle, uint16_t charHandle, uint8_t *pData, uint8_t len)
{
    (void)charHandle;

    if (ttc_srv_id == 0xFF || pData == NULL || len == 0) {
        return -1;
    }

    if (ttc_profile_send_notify((uint8_t)connHandle, ttc_srv_id, TTC_PT_IDX_TC_NOTIFY_CHAR,
                                pData, len)) {
        return 0;
    }

    return -1;
}

/*******************************************************************************
 * @brief  更新连接参数
 * @param  connHandle 连接句柄
 * @return none
 ******************************************************************************/
void ttc_ble_update_conn_param(uint16_t connHandle)
{
    if (connHandle == TTC_BLE_CONNHANDLE_INVALID) {
        return;
    }

    le_update_conn_param((uint8_t)connHandle,
                         ttcBle.conInterval,
                         ttcBle.conInterval,
                         ttcBle.slaveLatency,
                         ttcBle.conTimeout,
                         (uint16_t)(ttcBle.conInterval * 2U),
                         (uint16_t)(ttcBle.conInterval * 2U));
}

/*******************************************************************************
 * @brief  将当前连接参数同步到所有已连接链路
 * @return none
 ******************************************************************************/
void ttc_ble_sync_conn_param(void)
{
    T_IO_MSG io_msg;
    io_msg.type = (uint8_t)IO_MSG_TYPE_OTHERS;
    io_msg.subtype = TTC_IO_MSG_SUBTYPE_SYNC_CONN_PARAM;
    os_msg_send(io_queue_handle, &io_msg, 0);
}

/*******************************************************************************
 * @brief  启动 100ms 定时器
 * @return none
 ******************************************************************************/
void ttc_ble_start_100ms_timer(void)
{
}

/*******************************************************************************
 * @brief  Profile 读回调
 * @param  conn_id 连接 ID
 * @param  attr_idx 属性索引
 * @param  pp_value 返回数据指针
 * @param  p_len   返回长度
 * @return none
 ******************************************************************************/
void ttc_ble_on_profile_read(uint8_t conn_id, uint16_t attr_idx, uint8_t **pp_value, uint16_t *p_len)
{
    static uint8_t dummy = 0;
    (void)conn_id;

    if (pp_value == NULL || p_len == NULL) {
        return;
    }

    if (attr_idx == TTC_PT_IDX_REG_READ_CHAR || attr_idx == TTC_PT_IDX_REG_WR_CHAR) {
        *pp_value = (app_rsp_len > 0U) ? app_rsp_buf : &dummy;
        *p_len = app_rsp_len;
    } else {
        *pp_value = &dummy;
        *p_len = 1;
    }
}

/*******************************************************************************
 * @brief  Profile 写回调
 * @param  conn_id 连接 ID
 * @param  attr_idx 属性索引
 * @param  pData   数据
 * @param  len     长度
 * @return none
 ******************************************************************************/
void ttc_ble_on_profile_write(uint8_t conn_id, uint16_t attr_idx, uint8_t *pData, uint16_t len)
{
    uint8_t idx = ttc_ble_get_conn_index(conn_id);

    if (idx >= TTC_BLE_MAX_CONNS || pData == NULL || len == 0U) {
        return;
    }

    if (attr_idx == TTC_PT_IDX_TC_WRITE_CHAR) {
        if (ttcBle.bleDataRxChan != idx) {
            ttcBle.bleDataRxChan = idx;
            ttcCmd_atRsp(idx, AT_RSP_TC_DATA_CHANNEL);
        }
        ttcPassthru_bleToUart(conn_id, pData, len);
        return;
    }

    if (attr_idx == TTC_PT_IDX_REG_WR_CHAR) {
        int16_t cmd_idx;

        app_rw_cmd = pData[0];
        app_rsp_len = 0;
        cmd_idx = ttcCmd_searchIdxByCmdId(app_rw_cmd);

        if (cmd_idx >= 0 && cmd_idx < (int16_t)ttcCmd.cmdTableLen) {
            ttcCmd_cmdHandler((uint8_t)cmd_idx, CMD_SRC_APP, EXECUTE,
                              (len > 1U) ? &pData[1] : NULL,
                              (len > 1U) ? (uint16_t)(len - 1U) : 0U);
            ttcCmd_cmdHandler((uint8_t)cmd_idx, CMD_SRC_APP, READ, NULL, 0);
            app_rsp_len = ttcCmd.rspData.dataSize;
            if (app_rsp_len > sizeof(app_rsp_buf)) {
                app_rsp_len = sizeof(app_rsp_buf);
            }
            if (app_rsp_len > 0U) {
                memcpy(app_rsp_buf, ttcCmd.rspData.pData, app_rsp_len);
            }
        }
        return;
    }

    if (attr_idx == TTC_PT_IDX_REG_WRITE_CHAR) {
        int16_t cmd_idx = ttcCmd_searchIdxByCmdId(app_rw_cmd);

        if (cmd_idx >= 0 && cmd_idx < (int16_t)ttcCmd.cmdTableLen) {
            ttcCmd_cmdHandler((uint8_t)cmd_idx, CMD_SRC_APP, WRITE, pData, len);
            app_rsp_len = ttcCmd.rspData.dataSize;
            if (app_rsp_len > sizeof(app_rsp_buf)) {
                app_rsp_len = sizeof(app_rsp_buf);
            }
            if (app_rsp_len > 0U) {
                memcpy(app_rsp_buf, ttcCmd.rspData.pData, app_rsp_len);
            }
        } else {
            app_rsp_len = 0;
        }
    }
}

/*******************************************************************************
 * @brief  Profile CCCD 回调
 * @param  conn_id 连接 ID
 * @param  attr_idx 属性索引
 * @param  cccbits CCCD 值
 * @return none
 ******************************************************************************/
void ttc_ble_on_profile_cccd(uint8_t conn_id, uint16_t attr_idx, uint16_t cccbits)
{
    uint8_t idx = ttc_ble_get_conn_index(conn_id);
    (void)attr_idx;

    if (idx < TTC_BLE_MAX_CONNS) {
        ttcBle.connList[idx].notifyEnabled =
            (cccbits & GATT_CLIENT_CHAR_CONFIG_NOTIFY) ? 1U : 0U;
        ttcPassthru_setNotify(conn_id, ttcBle.connList[idx].notifyEnabled);
    }
}
