/*******************************************************************************
 * @file ttc_pwr_mgr.c
 *
 * @brief TTC 低功耗管理模块 (DLPS) — RTL8762 实现
 * 
 * @version 1.0.0
 * @date 2026-05-27
 * @author
 * - Trae AI
 ******************************************************************************/

/*******************************************************************************
 * INCLUDES
 */
#include "dlps.h"
#include "platform_utils.h"
#include "rtl876x_io_dlps.h"
#include "rtl876x_pinmux.h"
#include "rtl876x_rcc.h"
#include "app_msg.h"
#include "os_msg.h"
#include "ttc_ble.h"
#include "ttc_config.h"
#include "ttc_gpio.h"
#include "ttc_pwr_mgr.h"
#include "ttc_uart.h"

/*******************************************************************************
 * LOCAL FUNCTIONS
 */
static PAD_WAKEUP_POL_VAL ttc_pwr_mgr_get_wakeup_polarity(void)
{
    return ttc_uart_get_wakeup_active_level() ? PAD_WAKEUP_POL_HIGH : PAD_WAKEUP_POL_LOW;
}

/*******************************************************************************
 * @brief  DLPS 进入配置 (IO/时钟收敛，降低漏电，并配置唤醒源)
 * @return none
 ******************************************************************************/
static void ttc_enter_dlps_config(void)
{
    ttc_uart_enter_dlps();

    /* 1. WAKEUP 引脚 (P0_0) — 必须 PAD_IS_PWRON */
    /* 按照要求：拉高进入休眠，拉低唤醒。因此空闲电平为高，需配置为 PAD_PULL_UP */
    Pad_Config(WAKEUP_PIN, PAD_SW_MODE, PAD_IS_PWRON, PAD_PULL_UP, PAD_OUT_DISABLE, PAD_OUT_LOW);

    /* 2. 所有其他引脚 — 设为 PAD_NOT_PWRON 并锁定，彻底切断电源域漏电 */
    /* 注意：UART RX 设为 PULL_UP 以匹配 UART 空闲态(高电平)，并切换 Pinmux 为 IDLE 防止回显 */
    Pinmux_Config(DATA_UART_TX_PIN, IDLE_MODE);
    Pinmux_Config(DATA_UART_RX_PIN, IDLE_MODE);
    Pad_Config(DATA_UART_TX_PIN, PAD_SW_MODE, PAD_IS_PWRON,  PAD_PULL_UP,   PAD_OUT_ENABLE,  PAD_OUT_HIGH);
    Pad_Config(DATA_UART_RX_PIN, PAD_SW_MODE, PAD_NOT_PWRON, PAD_PULL_UP,   PAD_OUT_DISABLE, PAD_OUT_LOW);

    Pad_Config(BLE_STATE_PIN,    PAD_SW_MODE, PAD_NOT_PWRON, PAD_PULL_DOWN, PAD_OUT_DISABLE, PAD_OUT_LOW);
    Pad_Config(INT_PIN,          PAD_SW_MODE, PAD_NOT_PWRON, PAD_PULL_DOWN, PAD_OUT_DISABLE, PAD_OUT_LOW);

    Pad_Config(PTM_PIN_LOW1, PAD_SW_MODE, PAD_NOT_PWRON, PAD_PULL_DOWN, PAD_OUT_DISABLE, PAD_OUT_LOW);
    Pad_Config(PTM_PIN_LOW2, PAD_SW_MODE, PAD_NOT_PWRON, PAD_PULL_DOWN, PAD_OUT_DISABLE, PAD_OUT_LOW);
    Pad_Config(PTM_PIN_HIG1, PAD_SW_MODE, PAD_NOT_PWRON, PAD_PULL_DOWN, PAD_OUT_DISABLE, PAD_OUT_LOW);
    Pad_Config(PTM_PIN_HIG2, PAD_SW_MODE, PAD_NOT_PWRON, PAD_PULL_DOWN, PAD_OUT_DISABLE, PAD_OUT_LOW);

    Pad_Config(BLE_CTRL_PIN,  PAD_SW_MODE, PAD_NOT_PWRON, PAD_PULL_UP,   PAD_OUT_DISABLE, PAD_OUT_LOW);
    Pad_Config(XTAL_OUT_PIN,  PAD_SW_MODE, PAD_NOT_PWRON, PAD_PULL_DOWN, PAD_OUT_DISABLE, PAD_OUT_LOW);
    Pad_Config(PWM_1KHZ_PIN,  PAD_SW_MODE, PAD_NOT_PWRON, PAD_PULL_DOWN, PAD_OUT_DISABLE, PAD_OUT_LOW);

    /* SWD + Log 引脚同样 PAD_NOT_PWRON */
    Pinmux_Config(P0_4, IDLE_MODE);
    Pinmux_Config(P0_5, IDLE_MODE);
    Pinmux_Config(P1_0, IDLE_MODE);
    Pinmux_Config(P1_1, IDLE_MODE);
    Pad_Config(P0_4, PAD_SW_MODE, PAD_NOT_PWRON, PAD_PULL_DOWN, PAD_OUT_DISABLE, PAD_OUT_LOW);
    Pad_Config(P0_5, PAD_SW_MODE, PAD_NOT_PWRON, PAD_PULL_DOWN, PAD_OUT_DISABLE, PAD_OUT_LOW);
    Pad_Config(P1_0, PAD_SW_MODE, PAD_NOT_PWRON, PAD_PULL_DOWN, PAD_OUT_DISABLE, PAD_OUT_LOW);
    Pad_Config(P1_1, PAD_SW_MODE, PAD_NOT_PWRON, PAD_PULL_DOWN, PAD_OUT_DISABLE, PAD_OUT_LOW);

    Pad_Config(P0_1, PAD_SW_MODE, PAD_NOT_PWRON, PAD_PULL_DOWN, PAD_OUT_DISABLE, PAD_OUT_LOW);
    Pad_Config(P0_2, PAD_SW_MODE, PAD_NOT_PWRON, PAD_PULL_DOWN, PAD_OUT_DISABLE, PAD_OUT_LOW);
    Pad_Config(P0_3, PAD_SW_MODE, PAD_NOT_PWRON, PAD_PULL_UP,   PAD_OUT_DISABLE, PAD_OUT_LOW);

    /* 3. 关闭外设时钟（GPIO 时钟留给 IO DLPS 驱动管理，不要在这里关，
     *    否则驱动无法正确保存/恢复 GPIO 中断和方向寄存器） */
    RCC_PeriphClockCmd(APBPeriph_UART0, APBPeriph_UART0_CLOCK, DISABLE);
    RCC_PeriphClockCmd(APBPeriph_GDMA,  APBPeriph_GDMA_CLOCK,  DISABLE);
    RCC_PeriphClockCmd(APBPeriph_TIMER, APBPeriph_TIMER_CLOCK, DISABLE);
    RCC_PeriphClockCmd(APBPeriph_ADC,   APBPeriph_ADC_CLOCK,   DISABLE);

    /* 使使唤醒源 */
    System_WakeUpPinEnable(WAKEUP_PIN, ttc_pwr_mgr_get_wakeup_polarity(), PAD_WK_DEBOUNCE_ENABLE);
}

/*******************************************************************************
 * @brief  DLPS 退出配置 (恢复外设时钟与引脚功能，并快速恢复 UART 状态)
 * @return none
 ******************************************************************************/
static void ttc_exit_dlps_config(void)
{
    /* 1. 恢复外设时钟 */
    RCC_PeriphClockCmd(APBPeriph_UART0, APBPeriph_UART0_CLOCK, ENABLE);
    RCC_PeriphClockCmd(APBPeriph_GPIO,  APBPeriph_GPIO_CLOCK,  ENABLE);
    
    /* 2. 根据 WAKEUP 状态恢复 UART 引脚：
     *    WAKEUP=LOW → TX 正常输出，串口工作
     *    WAKEUP=HIGH → TX 切断 pinmux + 关输出 + 上拉，杜绝任何输出 */
    if (ttc_gpio_read(WAKEUP_PIN) == ttc_uart_get_wakeup_active_level()) {
        /* WAKEUP 有效（低）：TX 正常驱动 */
        Pinmux_Config(DATA_UART_TX_PIN, UART0_TX);
        Pad_Config(DATA_UART_TX_PIN, PAD_PINMUX_MODE, PAD_IS_PWRON,
                   PAD_PULL_NONE, PAD_OUT_ENABLE, PAD_OUT_HIGH);
    } else {
        /* WAKEUP 无效（高）：TX Pinmux 切断 + Pad 关输出 */
        Pinmux_Config(DATA_UART_TX_PIN, IDLE_MODE);
        Pad_Config(DATA_UART_TX_PIN, PAD_PINMUX_MODE, PAD_IS_PWRON,
                   PAD_PULL_UP, PAD_OUT_DISABLE, PAD_OUT_LOW);
    }
    Pinmux_Config(DATA_UART_RX_PIN, UART0_RX);
    Pad_Config(DATA_UART_RX_PIN, PAD_PINMUX_MODE, PAD_IS_PWRON, PAD_PULL_UP, PAD_OUT_DISABLE, PAD_OUT_LOW);
    Pad_Config(WAKEUP_PIN, PAD_PINMUX_MODE, PAD_IS_PWRON, 
               ttc_uart_get_wakeup_active_level() ? PAD_PULL_DOWN : PAD_PULL_UP, 
               PAD_OUT_DISABLE, PAD_OUT_LOW);
    
    /* 3. 恢复蓝牙状态灯、中断引脚和控制引脚 */
    Pad_Config(BLE_STATE_PIN, PAD_PINMUX_MODE, PAD_IS_PWRON, PAD_PULL_NONE, PAD_OUT_ENABLE,  PAD_OUT_LOW);
    Pad_Config(INT_PIN,       PAD_PINMUX_MODE, PAD_IS_PWRON, PAD_PULL_NONE, PAD_OUT_ENABLE,  PAD_OUT_LOW);
    Pad_Config(BLE_CTRL_PIN,  PAD_PINMUX_MODE, PAD_IS_PWRON, PAD_PULL_UP,   PAD_OUT_DISABLE, PAD_OUT_LOW);

    /* 4. 恢复 PTM 产测引脚的初始上下拉 (防止唤醒后功能异常) */
    Pad_Config(PTM_PIN_LOW1, PAD_PINMUX_MODE, PAD_IS_PWRON, PAD_PULL_UP,   PAD_OUT_DISABLE, PAD_OUT_LOW);
    Pad_Config(PTM_PIN_LOW2, PAD_PINMUX_MODE, PAD_IS_PWRON, PAD_PULL_UP,   PAD_OUT_DISABLE, PAD_OUT_LOW);
    Pad_Config(PTM_PIN_HIG1, PAD_PINMUX_MODE, PAD_IS_PWRON, PAD_PULL_DOWN, PAD_OUT_DISABLE, PAD_OUT_LOW);
    Pad_Config(PTM_PIN_HIG2, PAD_PINMUX_MODE, PAD_IS_PWRON, PAD_PULL_DOWN, PAD_OUT_DISABLE, PAD_OUT_LOW);

    /* 5. 恢复 SWD 引脚，便于唤醒后继续调试 */
    Pinmux_Config(P0_4, SWD_CLK);
    Pinmux_Config(P0_5, SWD_DIO);
    Pad_Config(P0_4, PAD_PINMUX_MODE, PAD_IS_PWRON, PAD_PULL_NONE, PAD_OUT_DISABLE, PAD_OUT_LOW);
    Pad_Config(P0_5, PAD_PINMUX_MODE, PAD_IS_PWRON, PAD_PULL_NONE, PAD_OUT_DISABLE, PAD_OUT_LOW);

    /* 6. 恢复其他被进入 DLPS 时关闭的引脚 */
    Pad_Config(P1_0, PAD_PINMUX_MODE, PAD_IS_PWRON, PAD_PULL_DOWN, PAD_OUT_DISABLE, PAD_OUT_LOW);
    Pad_Config(P1_1, PAD_PINMUX_MODE, PAD_IS_PWRON, PAD_PULL_DOWN, PAD_OUT_DISABLE, PAD_OUT_LOW);
    Pad_Config(P0_1, PAD_PINMUX_MODE, PAD_IS_PWRON, PAD_PULL_DOWN, PAD_OUT_DISABLE, PAD_OUT_LOW);
    Pad_Config(P0_2, PAD_PINMUX_MODE, PAD_IS_PWRON, PAD_PULL_DOWN, PAD_OUT_DISABLE, PAD_OUT_LOW);
    Pad_Config(P0_3, PAD_PINMUX_MODE, PAD_IS_PWRON, PAD_PULL_UP,   PAD_OUT_DISABLE, PAD_OUT_LOW);
    
    Pad_Config(XTAL_OUT_PIN, PAD_PINMUX_MODE, PAD_IS_PWRON, PAD_PULL_DOWN, PAD_OUT_DISABLE, PAD_OUT_LOW);
    Pad_Config(PWM_1KHZ_PIN, PAD_PINMUX_MODE, PAD_IS_PWRON, PAD_PULL_DOWN, PAD_OUT_DISABLE, PAD_OUT_LOW);

    ttc_uart_fast_wakeup();
}

static bool ttc_dlps_enter_check(void)
{
    /* 1. 检查 WAKEUP 引脚电平 (P0_0) */
    /* 逻辑：拉高 (1) 允许休眠，拉低 (0) 强制唤醒工作 */
    if (ttc_gpio_read(WAKEUP_PIN) == ttc_uart_get_wakeup_active_level()) {
        return false;
    }

    /* 2. 检查 UART 是否允许进入低功耗 */
    if (!ttc_uart_can_sleep()) {
        return false;
    }
    return true;
}

/*******************************************************************************
 * PUBLIC FUNCTIONS
 */
/*******************************************************************************
 * @brief  低功耗管理初始化 (注册 DLPS 回调并配置唤醒源)
 * @return none
 ******************************************************************************/
void ttc_pwr_mgr_init(void)
{
    dlps_check_cb_reg(ttc_dlps_enter_check);
    DLPS_IORegUserDlpsEnterCb(ttc_enter_dlps_config);
    DLPS_IORegUserDlpsExitCb(ttc_exit_dlps_config);
    DLPS_IORegister();
    lps_mode_set(LPM_DLPS_MODE);

    /* 核心唤醒配置：根据配置决定极性 */
    System_WakeUpPinEnable(WAKEUP_PIN, ttc_pwr_mgr_get_wakeup_polarity(), PAD_WK_DEBOUNCE_ENABLE);
}

void System_Handler(void)
{
    if (System_WakeUpInterruptValue(WAKEUP_PIN) == SET) {
        uint8_t event = EVENT_IO_TO_APP;
        void *evt_queue = ttc_ble_get_evt_queue();

        System_WakeUpPinDisable(WAKEUP_PIN);
        Pad_ClearWakeupINTPendingBit(WAKEUP_PIN);
        ttc_uart_set_dlps_allowed(false);

        /* DLPS 唤醒后唤起主任务，确保 UART 状态机能及时恢复运行。 */
        if (evt_queue != NULL) {
            os_msg_send(evt_queue, &event, 0);
        }
    }
}

