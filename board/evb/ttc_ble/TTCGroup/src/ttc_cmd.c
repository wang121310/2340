/*******************************************************************************
 * @file      ttc_cmd.c
 * @brief     TTC UART 命令协议: 帧解析/校验/分发
 *
 * @details   命令帧协议:
 *            PC→芯片 (4字节): [0xA5] [CMD] [PARAM] [CHECKSUM]
 *            芯片→PC (6字节): [0xA5] [CMD] [RESULT] [DATA_H] [DATA_L] [CHECKSUM]
 *            CHECKSUM = 前面各字节累加和的低8位
 *
 *            UART0: P3_0=TX, P3_1=RX, 115200bps 8N1
 *
 * @version   1.0.0
 * @date      2026-05-12
 * @author
 * - TTC
 ******************************************************************************/

/*******************************************************************************
 * INCLUDES
 */
#include "rtl876x_nvic.h"
#include "rtl876x_rcc.h"
#include "rtl876x_pinmux.h"
#include "rtl876x_uart.h"
#include "ttc_config.h"
#include "ttc_cmd.h"

#if CONFIG_PTM_ENABLE
#include "ttc_ptm.h"
#endif

#if CONFIG_XTAL_ENABLE
#include "ttc_xtal.h"
#endif

#if CONFIG_IO_ENABLE
#include "ttc_io.h"
#endif

#if CONFIG_CONN_ENABLE
#include "ttc_conn.h"
#endif

#if CONFIG_PASSTHRU_ENABLE
#include "ttc_bridge.h"
#endif

/*******************************************************************************
* LOCAL VARIABLES
*/

/** @brief 产测模式标志 (定义在 ttc_main.c) */
extern uint8_t ttc_ptm_mode;

/** @brief UART 接收缓冲区 (4字节命令帧) */
static uint8_t rx_buf[TTC_FRAME_CMD_LEN];

/** @brief 接收状态: 当前缓冲区索引 */
static uint8_t rx_idx   = 0;

/** @brief 解析后的命令/参数/校验和 */
static uint8_t rx_cmd   = 0;
static uint8_t rx_param = 0;
static uint8_t rx_cksum = 0;

/*******************************************************************************
 * FUNCTIONS
 */

/*******************************************************************************
 * @brief  UART 命令协议初始化
 *         配置 UART0 (P3_0=TX, P3_1=RX):
 *         - 波特率 115200 (由 UART_StructInit 默认值)
 *         - RX FIFO 触发等级 4 字节 (匹配命令帧长度)
 *         - 使能接收中断，优先级 5
 *         注意: 调用此函数前需确保 RCC 外设时钟已使能
 * @param  none
 * @return none
 ******************************************************************************/
void ttc_cmd_init(void)
{
    Pinmux_Config(DATA_UART_TX_PIN, UART0_TX);
    Pinmux_Config(DATA_UART_RX_PIN, UART0_RX);

    Pad_Config(DATA_UART_TX_PIN, PAD_PINMUX_MODE, PAD_IS_PWRON,
               PAD_PULL_NONE, PAD_OUT_ENABLE, PAD_OUT_HIGH);
    Pad_Config(DATA_UART_RX_PIN, PAD_PINMUX_MODE, PAD_IS_PWRON,
               PAD_PULL_UP, PAD_OUT_DISABLE, PAD_OUT_LOW);

    RCC_PeriphClockCmd(APBPeriph_UART0, APBPeriph_UART0_CLOCK, ENABLE);

    UART_InitTypeDef uart_init;
    UART_StructInit(&uart_init);
    uart_init.rxTriggerLevel = UART_RX_FIFO_TRIGGER_LEVEL_4BYTE;
    UART_Init(UART, &uart_init);

    UART_INTConfig(UART, UART_INT_RD_AVA, ENABLE);

    NVIC_InitTypeDef nvic_init;
    nvic_init.NVIC_IRQChannel         = UART0_IRQn;
    nvic_init.NVIC_IRQChannelCmd      = ENABLE;
    nvic_init.NVIC_IRQChannelPriority = 5;
    NVIC_Init(&nvic_init);
}

/*******************************************************************************
 * @brief  透传模式 UART 初始化
 *         与 ttc_cmd_init() 相同的引脚配置 (P3_0=TX, P3_1=RX, 115200),
 *         但 RX FIFO 触发等级设为 1 字节以便逐字节接收透传数据。
 *         注意: 此函数由正常模式主任务调用, 与产测模式的 UART 互斥使用。
 * @param  none
 * @return none
 ******************************************************************************/
#if CONFIG_PASSTHRU_ENABLE
void ttc_uart_init_for_passthru(void)
{
    Pinmux_Config(DATA_UART_TX_PIN, UART0_TX);
    Pinmux_Config(DATA_UART_RX_PIN, UART0_RX);

    Pad_Config(DATA_UART_TX_PIN, PAD_PINMUX_MODE, PAD_IS_PWRON,
               PAD_PULL_NONE, PAD_OUT_ENABLE, PAD_OUT_HIGH);
    Pad_Config(DATA_UART_RX_PIN, PAD_PINMUX_MODE, PAD_IS_PWRON,
               PAD_PULL_UP, PAD_OUT_DISABLE, PAD_OUT_LOW);

    RCC_PeriphClockCmd(APBPeriph_UART0, APBPeriph_UART0_CLOCK, ENABLE);

    UART_InitTypeDef uart_init;
    UART_StructInit(&uart_init);
    uart_init.rxTriggerLevel = UART_RX_FIFO_TRIGGER_LEVEL_1BYTE;
    UART_Init(UART, &uart_init);

    UART_INTConfig(UART, UART_INT_RD_AVA, ENABLE);

    NVIC_InitTypeDef nvic_init;
    nvic_init.NVIC_IRQChannel         = UART0_IRQn;
    nvic_init.NVIC_IRQChannelCmd      = ENABLE;
    nvic_init.NVIC_IRQChannelPriority = 5;
    NVIC_Init(&nvic_init);
}
#endif /* CONFIG_PASSTHRU_ENABLE */

/*******************************************************************************
 * @brief  发送 6 字节应答帧到 PC
 *
 *         帧格式: [0xA5] [CMD] [RESULT] [DATA_H] [DATA_L] [CHECKSUM]
 *
 *         每个字节发送前等待 TX FIFO 就绪，带超时保护 (约 100000 次循环)，
 *         防止 UART 硬件故障时死循环。
 *
 * @param  cmd     原命令类型
 * @param  result  测试结果 (TTC_RESULT_PASS=0x00 / TTC_RESULT_FAIL=0x01)
 * @param  data    附加数据 (高字节在前)
 * @return none
 ******************************************************************************/
void ttc_send_result(uint8_t cmd, uint8_t result, uint16_t data)
{
    uint8_t buf[TTC_FRAME_RSP_LEN];
    uint8_t cksum;
    uint8_t i;

    buf[0] = TTC_FRAME_HEADER;
    buf[1] = cmd;
    buf[2] = result;
    buf[3] = (data >> 8) & 0xFF;
    buf[4] = data & 0xFF;

    cksum = 0;
    for (i = 0; i < 5; i++) {
        cksum += buf[i];
    }
    buf[5] = cksum;

    for (i = 0; i < TTC_FRAME_RSP_LEN; i++) {
        uint32_t timeout = 100000;
        while (UART_GetFlagState(UART, UART_FLAG_THR_EMPTY) != SET) {
            if (--timeout == 0) {
                return;     /* UART TX 硬件异常，放弃发送 */
            }
        }
        UART_SendData(UART, &buf[i], 1);
    }
}

/*******************************************************************************
 * @brief  命令分发 — 根据 CMD 字段调用对应测试模块
 *
 *         由 UART 中断服务 UART0_Handler() 在成功接收并校验一帧后调用。
 *         各 test 函数内部调用 ttc_send_result() 发送应答。
 *
 * @param  cmd    命令码 (TTC_CMD_*)
 * @param  param  参数字节 (含义因命令而异)
 * @return none
 ******************************************************************************/
static void ttc_dispatch_cmd(uint8_t cmd, uint8_t param)
{
    uint8_t  result;
    uint16_t data = 0;
#if CONFIG_XTAL_ENABLE || (CONFIG_PTM_ENABLE && CONFIG_XTAL_ENABLE && CONFIG_IO_ENABLE)
    uint8_t  cal_result = 0;
#endif
#if CONFIG_IO_ENABLE || (CONFIG_PTM_ENABLE && CONFIG_XTAL_ENABLE && CONFIG_IO_ENABLE)
    uint8_t  io_status = 0;
#endif

    switch (cmd) {

#if CONFIG_PTM_ENABLE
    /* DTM 接收测试: PARAM=信道号(0~39) */
    case TTC_CMD_PTM_RX_TEST:
        result = ttc_ptm_rx_test(param & TTC_PTM_CHANNEL_MASK);
        ttc_send_result(cmd, result, 0);
        break;

    /* DTM 发送测试: PARAM=信道号(0~39) */
    case TTC_CMD_PTM_TX_TEST:
        result = ttc_ptm_tx_test(param & TTC_PTM_CHANNEL_MASK);
        ttc_send_result(cmd, result, 0);
        break;

    /* DTM 停止测试: 返回包数 */
    case TTC_CMD_PTM_END:
        data = ttc_ptm_end_test();
        result = (data == 0xFFFF) ? TTC_RESULT_FAIL : TTC_RESULT_PASS;
        ttc_send_result(cmd, result, data);
        break;
#endif /* CONFIG_PTM_ENABLE */

#if CONFIG_XTAL_ENABLE
    /* 晶振测试: PARAM=阈值(KHz), 0=使用默认 35KHz */
    case TTC_CMD_XTAL_TEST:
        {
            uint32_t xtal_threshold = (param == 0) ? 0 : ((uint32_t)param * 1000);
            result = ttc_xtal_test(xtal_threshold, &cal_result);
            data = cal_result;
            ttc_send_result(cmd, result, data);
        }
        break;
#endif /* CONFIG_XTAL_ENABLE */

#if CONFIG_IO_ENABLE
    /* IO 回路测试: PARAM=引脚掩码 (bit0=PIN0, bit1=PIN1...) */
    case TTC_CMD_IO_TEST:
        result = ttc_io_test(param, &io_status);
        data = io_status;
        ttc_send_result(cmd, result, data);
        break;
#endif /* CONFIG_IO_ENABLE */

#if CONFIG_CONN_ENABLE
    /* 启动 BLE 广播 */
    case TTC_CMD_CONN_ADV_START:
        result = ttc_conn_adv_start();
        ttc_send_result(cmd, result, 0);
        break;

    /* 停止 BLE 广播 */
    case TTC_CMD_CONN_ADV_STOP:
        result = ttc_conn_adv_stop();
        ttc_send_result(cmd, result, 0);
        break;

    /* 查询连接状态: DATA=0x0001(已连接) 或 0x0000(未连接) */
    case TTC_CMD_CONN_STATUS:
        {
            uint8_t connected = 0;
            result = ttc_conn_get_status(&connected);
            data = connected;
            ttc_send_result(cmd, result, data);
        }
        break;
#endif /* CONFIG_CONN_ENABLE */

#if CONFIG_PTM_ENABLE && CONFIG_XTAL_ENABLE && CONFIG_IO_ENABLE
    /* 一键全部测试: 晶振→IO(全部4路)→DTM发送(CH19) */
    case TTC_CMD_ALL_TEST:
        {
            uint8_t all_pass    = TTC_RESULT_PASS;
            uint8_t _cal_result = 0;
            uint8_t _io_status  = 0;

            if (ttc_xtal_test(0, &_cal_result) != TTC_RESULT_PASS) all_pass = TTC_RESULT_FAIL;
            if (ttc_io_test(0xFF, &_io_status) != TTC_RESULT_PASS)  all_pass = TTC_RESULT_FAIL;
            if (ttc_ptm_tx_test(19) != TTC_RESULT_PASS)             all_pass = TTC_RESULT_FAIL;

            ttc_send_result(cmd, all_pass, 0);
        }
        break;
#endif /* ALL_TEST */

    /* 未知命令 */
    default:
        ttc_send_result(cmd, TTC_RESULT_FAIL, 0);
        break;
    }
}

/*******************************************************************************
 * @brief  UART0 中断服务
 *
 *         帧同步机制: 等待帧头 0xA5 → 接收后续 3 字节 → 校验 → 分发。
 *         非 0xA5 的字节在帧头位置被丢弃，实现自动帧同步。
 *
 *         注意: 处理期间临时关闭 UART 中断，防止嵌套。
 *
 * @param  none
 * @return none
 ******************************************************************************/
void UART0_Handler(void)
{
    uint32_t int_status = UART_GetIID(UART);
    uint8_t  ch;

#if CONFIG_PASSTHRU_ENABLE
    /* 透传模式: 字节直接推入环形缓冲, 不做帧解析 */
    if (!ttc_ptm_mode) {
        while (UART_GetFlagState(UART, UART_FLAG_RX_DATA_RDY) == SET) {
            UART_ReceiveData(UART, &ch, 1);
            ttc_bridge_uart_push(ch);
        }
        return;
    }
#endif

    UART_INTConfig(UART, UART_INT_RD_AVA | UART_INT_LINE_STS, DISABLE);

    switch (int_status) {
    case UART_INT_ID_RX_LEVEL_REACH:
    case UART_INT_ID_RX_TMEOUT:
        while (UART_GetFlagState(UART, UART_FLAG_RX_DATA_RDY) == SET) {
            UART_ReceiveData(UART, &ch, 1);

            /* 帧同步: 仅在缓冲区为空时寻找帧头 0xA5 */
            if (rx_idx == 0) {
                if (ch == TTC_FRAME_HEADER) {
                    rx_buf[rx_idx++] = ch;
                }
                /* 非帧头字节丢弃，等待下一个 */
            } else {
                rx_buf[rx_idx++] = ch;
            }

            /* 收满 4 字节命令帧，进行校验和分发 */
            if (rx_idx == TTC_FRAME_CMD_LEN) {
                rx_idx  = 0;
                rx_cmd   = rx_buf[1];
                rx_param = rx_buf[2];
                rx_cksum = rx_buf[3];

                /* 校验和: 前 3 字节累加和低 8 位 */
                uint8_t calc = (rx_buf[0] + rx_buf[1] + rx_buf[2]) & 0xFF;
                if (calc == rx_cksum) {
                    ttc_dispatch_cmd(rx_cmd, rx_param);
                }
                /* 校验失败则静默丢弃该帧 */
            }
        }
        break;

    case UART_INT_ID_TX_EMPTY:
    case UART_INT_ID_LINE_STATUS:
    default:
        break;
    }

    UART_INTConfig(UART, UART_INT_RD_AVA, ENABLE);
}
