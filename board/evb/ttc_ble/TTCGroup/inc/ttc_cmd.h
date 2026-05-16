/*******************************************************************************
 * @file      ttc_cmd.h
 * @brief     TTC UART 命令协议定义
 * @version   1.0.0
 * @date      2026-05-12
 * @author
 * - TTC
 ******************************************************************************/

#ifndef TTC_CMD_H
#define TTC_CMD_H

#ifdef __cplusplus
extern "C" {
#endif

/*******************************************************************************
 * INCLUDES
 */
#include <stdint.h>

/*******************************************************************************
 * CONSTANTS
 */

/* ============ 帧协议 ============ */
#define TTC_FRAME_HEADER                  0xA5    //!< 帧头标识
#define TTC_FRAME_CMD_LEN                 4       //!< PC→芯片 命令帧长度 (字节)
#define TTC_FRAME_RSP_LEN                 6       //!< 芯片→PC 应答帧长度 (字节)

/*
 * 帧格式说明:
 *   PC→芯片 (4字节): [HEADER(0xA5)] [CMD] [PARAM] [CHECKSUM]
 *   芯片→PC (6字节): [HEADER(0xA5)] [CMD] [RESULT] [DATA_H] [DATA_L] [CHECKSUM]
 *   CHECKSUM = 前面各字节累加和的低8位
 */

/* ============ 命令码 ============ */

/**
 * @brief DTM 接收测试 — 芯片进入 RX 模式，由外部测试仪发送 PRBS9 数据包
 *        PARAM: 信道号 (0~39)，如 19 = 2440 MHz
 *        RSP:   PASS/FAIL
 */
#define TTC_CMD_PTM_RX_TEST               0x01

/**
 * @brief DTM 发送测试 — 芯片在指定信道发送 37字节 PRBS9 数据包
 *        PARAM: 信道号 (0~39)
 *        RSP:   PASS/FAIL
 */
#define TTC_CMD_PTM_TX_TEST               0x02

/**
 * @brief DTM 停止测试 — 停止当前 DTM 收发测试，返回收发包数
 *        PARAM: 无 (填0)
 *        RSP:   PASS/FAIL, DATA=收发包数(低15位)
 */
#define TTC_CMD_PTM_END                   0x03

/**
 * @brief 晶振频偏测试 — 检测外部 40MHz 晶振频偏是否在允许范围内
 *        需要外部 BLE 测试仪在 CH19(2440MHz) 发出标准参考信号
 *        PARAM: 频偏阈值(KHz), 0=使用默认值 35KHz
 *        RSP:   PASS/FAIL, DATA=频偏测量值
 */
#define TTC_CMD_XTAL_TEST                 0x10

/**
 * @brief GPIO IO 回路测试 — 验证 GPIO 引脚焊接和电气连通性
 *        测试治具将输出引脚与输入引脚物理短接形成回路
 *        PARAM: 待测试引脚掩码 (bit0=PIN0, bit1=PIN1...)
 *        RSP:   PASS/FAIL, DATA=失败引脚掩码
 */
#define TTC_CMD_IO_TEST                   0x20

/**
 * @brief 启动 BLE 广播 — 设备名 "TTC_BLE"，广播间隔 32ms~64ms
 *        PARAM: 无 (填0)
 *        RSP:   PASS/FAIL
 */
#define TTC_CMD_CONN_ADV_START            0x30

/**
 * @brief 停止 BLE 广播
 *        PARAM: 无 (填0)
 *        RSP:   PASS/FAIL
 */
#define TTC_CMD_CONN_ADV_STOP             0x31

/**
 * @brief 查询 BLE 连接状态
 *        PARAM: 无 (填0)
 *        RSP:   PASS/FAIL, DATA=0x0001(已被连接过) / 0x0000(未连接)
 */
#define TTC_CMD_CONN_STATUS               0x32

/**
 * @brief 一键全部测试 — 自动依次执行: 晶振→IO(全部4路)→DTM发送(CH19)
 *        PARAM: 无 (填0)
 *        RSP:   PASS(全部通过) / FAIL(任一项失败)
 */
#define TTC_CMD_ALL_TEST                  0xF0

/* ============ 结果码 ============ */
#define TTC_RESULT_PASS                   0x00    //!< 测试通过
#define TTC_RESULT_FAIL                   0x01    //!< 测试失败

/* ============ 参数掩码 ============ */
#define TTC_PTM_CHANNEL_MASK              0x3F    //!< DTM 信道号掩码 (0~39)
#define TTC_IO_PIN_0                      0x01    //!< IO 回路 0 掩码
#define TTC_IO_PIN_1                      0x02    //!< IO 回路 1 掩码
#define TTC_IO_PIN_2                      0x04    //!< IO 回路 2 掩码
#define TTC_IO_PIN_3                      0x08    //!< IO 回路 3 掩码

/*******************************************************************************
 * FUNCTIONS
 */

/**
 * @brief  初始化 UART 命令接收
 *         配置 UART0 (P3_0=TX, P3_1=RX), 115200-8N1, 使能接收中断
 * @param  none
 * @return none
 */
void ttc_cmd_init(void);

/**
 * @brief  透传模式 UART 初始化
 *         与 ttc_cmd_init() 相同引脚, RX FIFO 触发等级 1 字节
 *         由正常模式主任务调用, 与产测模式 UART 互斥使用
 * @param  none
 * @return none
 */
void ttc_uart_init_for_passthru(void);

/**
 * @brief  向 PC 发送测试结果应答帧 (6字节)
 * @param  cmd     原命令类型
 * @param  result  测试结果 (TTC_RESULT_PASS / TTC_RESULT_FAIL)
 * @param  data    附加数据 (如频偏值、IO状态、收发包数等)
 * @return none
 */
void ttc_send_result(uint8_t cmd, uint8_t result, uint16_t data);

/*******************************************************************************
*******************************************************************************/
#ifdef __cplusplus
}
#endif

#endif /* TTC_CMD_H */
