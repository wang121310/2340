/*******************************************************************************
 * @file      ttc_profile.h
 * @brief     TTC 透传 GATT 服务接口
 * @version   1.0.0
 * @date      2026-05-14
 * @author
 * - TTC
 ******************************************************************************/

#ifndef TTC_PROFILE_H
#define TTC_PROFILE_H

#ifdef __cplusplus
extern "C" {
#endif

/*******************************************************************************
 * INCLUDES
 */
#include <stdint.h>
#include <profile_server.h>

/*******************************************************************************
 * CONSTANTS
 */

/* 属性表索引 (供外部模块引用, 发送 Notify 时需要指定特征值索引) */
#define TTC_PT_IDX_TX_CHAR       2       /* TX 特征值 */
#define TTC_PT_IDX_TX_CCCD       3       /* TX CCCD */
#define TTC_PT_IDX_RX_CHAR       5       /* RX 特征值 */

/*******************************************************************************
 * FUNCTIONS
 */

/**
 * @brief  添加透传 GATT 服务到 BLE 协议栈
 * @param  none
 * @return 服务 ID (0xFF 表示失败)
 */
T_SERVER_ID ttc_profile_add_service(void);

/**
 * @brief  发送 Notify 数据到手机
 * @param  conn_id   连接 ID
 * @param  srv_id    服务 ID
 * @param  char_idx  特征值索引 (TTC_PT_IDX_TX_CHAR)
 * @param  p_data    数据指针
 * @param  len       数据长度
 * @return true 成功, false 失败
 */
bool ttc_profile_send_notify(uint8_t conn_id, T_SERVER_ID srv_id,
                             uint16_t char_idx, uint8_t *p_data, uint16_t len);

/*******************************************************************************
*******************************************************************************/
#ifdef __cplusplus
}
#endif

#endif /* TTC_PROFILE_H */
