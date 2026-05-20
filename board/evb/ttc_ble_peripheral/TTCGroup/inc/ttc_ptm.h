/*******************************************************************************
 * @file      ttc_ptm.h
 * @brief     TTC 产测 (PTM) 模块 — GPIO/AT 进入检测 + HCI-UART 桥接
 *
 *            与 CC2340 ttc_ptm.c 功能一致:
 *            1. GPIO 4引脚电平检测进入 (持续约10ms)
 *            2. AT+PTMTEST=n 指令方式进入 (上电3秒内连续3次)
 *            3. 软件复位不清除 PTM 状态 (noinit变量)
 *            4. PTM 模式为 HCI-UART 桥接
 *
 * @version   1.0.0
 * @date      2026-05-15
 ******************************************************************************/

#ifndef TTC_PTM_H
#define TTC_PTM_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stdbool.h>

/*******************************************************************************
 * FUNCTIONS
 ******************************************************************************/

/**
 * @brief  PTM 初始化 — 检测 GPIO 和 AT 复位码，决定是否进入 PTM 模式
 *         应在 main() 中尽早调用 (GPIO 初始化之后)。
 */
void ttc_ptm_init(void);

/**
 * @brief  GPIO 电平检测 — 判断是否通过 GPIO 进入产测模式
 *         连续采样 100 次 (每次间隔 100us)，全部满足特定电平才确认。
 *
 *         电平要求:  LOW1=0, LOW2=0, HIG1=1, HIG2=1
 *
 * @return true=进入产测模式, false=正常模式
 */
bool ttc_ptm_gpio_check(void);

/**
 * @brief  设置 PTM 复位码 (上电3秒内 AT+PTMTEST 调用3次后设置)
 */
void ttc_ptm_set_reset_code(void);

/**
 * @brief  设置/获取 PTM 模式标志
 */
void ttc_ptm_set_mode(bool flag);
bool ttc_ptm_get_mode(void);
void ttc_ptm_handle_at_cmd(uint8_t param);

/**
 * @brief  PTM 主循环 — HCI-UART 桥接, 永不返回
 */
void ttc_ptm_main_loop(void);

#ifdef __cplusplus
}
#endif

#endif /* TTC_PTM_H */
