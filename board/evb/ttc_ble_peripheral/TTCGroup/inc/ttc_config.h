/*******************************************************************************
 * @file      ttc_config.h
 * @brief     TTC 产测项目功能配置
 *
 *            功能开关与 CC2340 透传规格保持一致。
 *            当前 Phase 1 仅实现产测相关功能。
 *
 * @version   1.0.0
 * @date      2026-05-15
 ******************************************************************************/

#ifndef TTC_CONFIG_H
#define TTC_CONFIG_H

#ifdef __cplusplus
extern "C" {
#endif

#include "board.h"

/*******************************************************************************
 * BLE 版本支持
 */
#define F_BT_LE_5_0_SUPPORT              1   /* 支持 BT5 DTM */

/*******************************************************************************
 * 产测相关功能开关 (与 CC2340 ttc_cfig.h 对应)
 */
#define CONFIG_PTM_TEST_GPIO              1   /* GPIO 引脚电平检测进入产测 */
#define CONFIG_PTM_TEST_AT                1   /* AT 指令方式进入产测 */
#define CONFIG_PTM_ENABLE                 1   /* DTM 射频收发测试 */
#define CONFIG_XTAL_ENABLE                1   /* 晶振频偏测试/输出 */
#define CONFIG_IO_ENABLE                  1   /* GPIO 回路测试 */

/*******************************************************************************
 * 调试日志 (UART 输出)
 */
#define CONFIG_TTC_UART_LOG               0   /* 1=使能调试日志 */

/*******************************************************************************
 * 透传功能 (Phase 2+)
 */
#define CONFIG_PASSTHRU_ENABLE            1   /* 产测阶段先支持单连接透传 */

/*******************************************************************************
 * BLE 连接配置
 */
#define CONFIG_BLE_MAX_CONNS              1   /* 单连接版本 */

/*******************************************************************************
 * 服务 UUID (与 CC2340 一致)
 */
#define PERI_UUID_TTC_SVER                0x1000
#define PERI_UUID_TTC_CHAR_TC_WRITE       0x1001
#define PERI_UUID_TTC_CHAR_TC_NOTIFY      0x1002
#define PERI_UUID_TTC_CHAR_REG_WRITE      0x1003
#define PERI_UUID_TTC_CHAR_REG_READ       0x1004
#define PERI_UUID_TTC_CHAR_REG_WR         0x1005

/* 兼容旧命名 */
#define PERI_UUID_TTC_CHAR_TX             PERI_UUID_TTC_CHAR_TC_WRITE
#define PERI_UUID_TTC_CHAR_RX             PERI_UUID_TTC_CHAR_TC_NOTIFY

/*******************************************************************************
 * 软件版本 (十六进制编码, 如 0x0110 = V1.16)
 */
#define TTC_BLE_SW_VER_HEX                0x0110

/*******************************************************************************
 * 编译日期
 */
#define TTC_DEV_INF_SN_YEAR               2026
#define TTC_DEV_INF_SN_MONTH              5
#define TTC_DEV_INF_SN_DAY                15

/*******************************************************************************
 * 广播厂商数据最大长度
 */
#define ADV_MFR_SPC_LEN                   22

/*******************************************************************************
 * 管脚数量
 */
#define GPIO_NUM_MAX                      32

/*******************************************************************************
 * 用户保存数据长度
 */
#define USER_SAVE_DATA_LEN                50

/*******************************************************************************
 * SNV Flash 存储签名 (与 CC2340 一致: 0x5A010101)
 */
#define TTC_SNV_SIGN_VAL                  0x5A010101

/*******************************************************************************
 * SNV 数据基地址 (FTL offset)
 */
#define TTC_FTL_OFFSET_CMD_DATA           0x0000
#define TTC_FTL_OFFSET_UART_CFG           0x0010  /* AT+UART_CFG 配置存储 */
#define TTC_FTL_OFFSET_BLE_CFG            0x0020  /* BLE 参数配置存储 */
#define TTC_FTL_SIZE                      0x0400  /* 1KB for SNV data */

/*******************************************************************************
 * PTM 复位码 (noinit 变量, 软件复位不清除)
 */
#define PTM_RESET_CODE_EXIT               0x00000000
#define PTM_RESET_CODE_ENTER              0x55AA55AA

/*******************************************************************************
 * 发射功率索引 (与 CC2340 一致)
 */
#define TX_POWER_DEFAULT                  12      /* +5dBm */

/*******************************************************************************
 * UART 配置默认值
 */
#define UART_DEFAULT_BAUDRATE             256000  /* 默认波特率 */
#define UART_DEFAULT_DATALEN              3       /* 文档格式: 3=8bits */
#define UART_DEFAULT_STOPBIT              0       /* 文档格式: 0=1bit */
#define UART_DEFAULT_PARITY               0       /* 文档格式: 0=无校验 */

/*******************************************************************************
 * UART WAKEUP / INT 行为
 * 说明:
 * - 语义对齐 CC2340 当前默认规格
 * - WAKEUP 有效时串口进入工作态, 无效时进入休眠态
 * - INT 为模块对外通知脚, 有待发数据或刚被唤醒时拉到有效电平
 */
#define UART_WAKEUP_ENABLE_LEVEL          0       /* 0=低电平唤醒, 1=高电平唤醒 */
#define UART_INT_ENABLE_LEVEL             0       /* 0=低电平有效, 1=高电平有效 */
#define UART_INT_RELEASE_10MS             1       /* 首次唤醒且暂无数据时, INT 保持 10ms */
#define UART_WAKE_DELAY_TX_10MS           0       /* 唤醒后延时 10ms 再输出数据 */
#define UART_INT_RELEASE_MS               10U
#define UART_WAKE_DELAY_TX_MS             10U

/*******************************************************************************
 * UART RX 缓冲区大小
 */
#define UART_RX_BUF_SIZE                  1024
#define CONFIG_PT_UART_RX_BUF_SIZE        UART_RX_BUF_SIZE

/*******************************************************************************
 * UART -> BLE 透传队列保护
 * 说明:
 * - 双向持续大包场景下, BLE notify 吞吐可能长期低于 UART 输入吞吐
 * - 为避免队列无限增长拖垮 BLE 栈, 对排队字节数做硬限制
 */
#define PASSTHRU_TX_QUEUE_MAX_BYTES       4096

/*******************************************************************************
 * AT 命令帧最大长度
 */
#define AT_CMD_MAX_LEN                    512

/* 正常模式设备名 */
#define CONFIG_PT_DEVICE_NAME             "BLE#RTL8762"

/*******************************************************************************
 * 结果码 (与 CC2340 一致)
 */
#define TTC_RESULT_PASS                   0x00
#define TTC_RESULT_FAIL                   0x01

/*******************************************************************************
*******************************************************************************/
#ifdef __cplusplus
}
#endif

#endif /* TTC_CONFIG_H */
