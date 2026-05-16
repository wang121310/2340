/*******************************************************************************
 * @file      ttc_config.h
 * @brief     TTC BLE 项目功能配置
 * @version   1.0.0
 * @date      2026-05-12
 * @author
 * - TTC
 ******************************************************************************/

#ifndef TTC_CONFIG_H
#define TTC_CONFIG_H

#ifdef __cplusplus
extern "C" {
#endif

/*******************************************************************************
 * INCLUDES
 */
#include "board.h"

/*******************************************************************************
 * 功能开关
 */

/**
 * @brief 支持 BT5 DTM (Enhanced Receiver/Transmitter Test)
 *        1=支持 BT5 命令, 0=仅支持 BT4.x 命令
 */
#define F_BT_LE_5_0_SUPPORT              1

/**
 * @brief 使能 GPIO 引脚电平检测进入产测模式
 *        1=上电时检测 PTM_PIN_LOW1/2 + PTM_PIN_HIG1/2 电平,
 *          满足条件则跳过正常应用直接进入产测
 *        0=上电直接进入正常应用模式
 */
#define CONFIG_PTM_TEST_GPIO              1

/**
 * @brief 产测功能子模块开关
 *        CONFIG_PTM_ENABLE:  DTM 射频收发测试 (依赖 gap_dtm.h + BLE 测试仪)
 *        CONFIG_XTAL_ENABLE: 晶振频偏测试 (依赖 auto_k_rf.a + BLE 测试仪)
 *        CONFIG_IO_ENABLE:   GPIO 回路测试 (依赖测试治具短接)
 *        CONFIG_CONN_ENABLE: BLE 广播/连接测试 (依赖手机或 BLE 扫描设备)
 */
#define CONFIG_PTM_ENABLE                 1
#define CONFIG_XTAL_ENABLE                1
#define CONFIG_IO_ENABLE                  1
#define CONFIG_CONN_ENABLE                1

/**
 * @brief 调试日志开关
 *        1=通过 UART 输出调试日志, 0=关闭
 */
#define CONFIG_TTC_UART_LOG               0

/**
 * @brief 透传功能开关
 *        1=正常模式启动透传, 0=正常模式仅占位空循环
 */
#define CONFIG_PASSTHRU_ENABLE            1

/*
 * 透传 GATT 服务 UUID (16-bit)
 */
#define PERI_UUID_TTC_SVER                0x1000  /* 透传服务 UUID */
#define PERI_UUID_TTC_CHAR_TX             0x1001  /* TX Char: 芯片->手机 (Notify) */
#define PERI_UUID_TTC_CHAR_RX             0x1002  /* RX Char: 手机->芯片 (Write) */

/*
 * 透传属性表索引
 */
#define TTC_PT_IDX_TX_CHAR                2       /* TX 特征值在属性表中的索引 */
#define TTC_PT_IDX_TX_CCCD                3       /* TX CCCD 在属性表中的索引 */
#define TTC_PT_IDX_RX_CHAR                5       /* RX 特征值在属性表中的索引 */

/**
 * @brief UART 透传环形缓冲区大小 (字节)
 */
#define CONFIG_PT_UART_RX_BUF_SIZE        1024

/**
 * @brief 透传连接参数
 */
#define CONFIG_PT_CONN_INTERVAL_MIN       6       /* 连接间隔最小值 (x1.25ms) */
#define CONFIG_PT_CONN_INTERVAL_MAX       16      /* 连接间隔最大值 (x1.25ms) */
#define CONFIG_PT_SLAVE_LATENCY           0       /* 从机延迟 */
#define CONFIG_PT_CONN_TIMEOUT            1000    /* 连接超时 (x10ms) */

/**
 * @brief 透传广播参数
 */
#define CONFIG_PT_ADV_INTERVAL_MIN        0x0020  /* 32ms */
#define CONFIG_PT_ADV_INTERVAL_MAX        0x0040  /* 64ms */
#define CONFIG_PT_DEVICE_NAME             "TTC_PASSTHRU"

/*******************************************************************************
*******************************************************************************/
#ifdef __cplusplus
}
#endif

#endif /* TTC_CONFIG_H */
