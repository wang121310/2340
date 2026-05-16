/*******************************************************************************
 * @file      board.h
 * @brief     引脚定义 — 根据实际 PCB 硬件修改
 *
 * @details   包含以下引脚组:
 *            - UART 通信引脚 (DATA_UART_TX/RX): P3_0 / P3_1
 *            - 产测入口 GPIO 检测引脚 (PTM_PIN_*): P2_0~P2_3
 *            - IO 测试回路引脚 (IO_TEST_OUT/IN_*): P2_0~P2_7
 *            - LED 状态指示引脚 (LED_*): P1_0~P1_2
 *
 *            注意: PTM 检测引脚 (P2_0~P2_3) 与 IO 测试输出引脚
 *            (IO_TEST_OUT_PIN_0~3) 共享相同 GPIO，分时复用不冲突。
 *            PTM 检测仅在启动早期 (main 函数开头) 使用，进入产测后
 *            IO 测试可重新配置这些引脚为输出。
 *
 * @version   1.0.0
 * @date      2026-05-12
 * @author
 * - TTC
 ******************************************************************************/

#ifndef _BOARD_H_
#define _BOARD_H_

#ifdef __cplusplus
extern "C" {
#endif

/*******************************************************************************
 * UART 通信引脚 (与 PC 或测试治具通信)
 */
#define DATA_UART_TX_PIN                  P3_0    //!< UART0 TX
#define DATA_UART_RX_PIN                  P3_1    //!< UART0 RX

/*******************************************************************************
 * 产测入口 GPIO 检测引脚
 * 治具将 LOW 引脚接地、HIG 引脚接 VDD，
 * 芯片上电检测到特定电平组合后进入产测模式
 */
#define PTM_PIN_LOW1                      P2_0    //!< 需低电平 (接地)
#define PTM_PIN_LOW2                      P2_1    //!< 需低电平 (接地)
#define PTM_PIN_HIG1                      P2_2    //!< 需高电平 (接 VDD)
#define PTM_PIN_HIG2                      P2_3    //!< 需高电平 (接 VDD)

/*******************************************************************************
 * IO 测试回路引脚
 * 测试治具将 OUT 与 IN 物理短接，芯片输出→输入形成回路
 */
#define IO_TEST_OUT_PIN_0                 P2_0    //!< 输出引脚 0 (与 PTM_PIN_LOW1 共享)
#define IO_TEST_OUT_PIN_1                 P2_1    //!< 输出引脚 1 (与 PTM_PIN_LOW2 共享)
#define IO_TEST_OUT_PIN_2                 P2_2    //!< 输出引脚 2 (与 PTM_PIN_HIG1 共享)
#define IO_TEST_OUT_PIN_3                 P2_3    //!< 输出引脚 3 (与 PTM_PIN_HIG2 共享)

#define IO_TEST_IN_PIN_0                  P2_4    //!< 输入引脚 0 (与 OUT_PIN_0 短接)
#define IO_TEST_IN_PIN_1                  P2_5    //!< 输入引脚 1 (与 OUT_PIN_1 短接)
#define IO_TEST_IN_PIN_2                  P2_6    //!< 输入引脚 2 (与 OUT_PIN_2 短接)
#define IO_TEST_IN_PIN_3                  P2_7    //!< 输入引脚 3 (与 OUT_PIN_3 短接)

/*******************************************************************************
 * LED 状态指示引脚 (可选，根据实际 PCB 决定是否使用)
 */
#define LED_PASS_PIN                      P1_0    //!< 测试通过 LED (高电平亮)
#define LED_FAIL_PIN                      P1_1    //!< 测试失败 LED (高电平亮)
#define LED_BUSY_PIN                      P1_2    //!< 测试进行中 LED (高电平亮)

#ifdef __cplusplus
}
#endif

#endif /* _BOARD_H_ */
