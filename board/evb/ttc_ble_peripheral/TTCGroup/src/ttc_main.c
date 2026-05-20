/*******************************************************************************
 * @file ttc_main.c
 *
 * @brief TTC BLE 透传固件主入口 — RTL8762 实现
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
#include <string.h>
#include "app_section.h"
#include "flash_device.h"
#include "os_task.h"
#include "os_msg.h"
#include "gap_le.h"
#include "gap_adv.h"
#include "os_sched.h"
#include "rtl876x_gpio.h"
#include "rtl876x_pinmux.h"
#include "rtl876x_rcc.h"
#include "platform_utils.h"
#include "dlps.h"
#include "rtl876x_io_dlps.h"
#include "app_msg.h"
#include "trace.h"
#include "ttc_config.h"
#include "ttc_ble.h"
#include "ttc_ptm.h"
#include "ttc_cmd.h"
#include "ttc_uart.h"
#include "ttc_gpio.h"
#include "ttc_passthru.h"

/*******************************************************************************
* GLOBAL VARIABLES
*/
uint8_t ttc_ptm_mode = 0;   /* 1=产测模式, 0=正常模式 (与 CC2340 一致) */

/*
 * PTM 复位码 — 放在 noinit 段以在软件复位后保持
 * 非 static, 供 ttc_ptm.c 中 ttc_ptm_set_reset_code() 访问
 * 0x55AA55AA = 进入 PTM, 0x00000000 = 正常模式
 */
#if defined(__CC_ARM) || defined(__ARMCC_VERSION)
uint32_t ptm_reset_code __attribute__((section("NO_INIT"), zero_init));
#else
uint32_t ptm_reset_code __attribute__((section(".noinit")));
#endif

/*******************************************************************************
* LOCAL VARIABLES
*/
static const char *startup_mode_msg = "Mode: Normal\r\n";
/* #region debug-point uart-wakeup-low */
static uint32_t ttc_dlps_enter_count = 0;
static uint32_t ttc_dlps_exit_count = 0;
static uint32_t ttc_system_wakeup_irq_count = 0;
/* #endregion debug-point uart-wakeup-low */

/*******************************************************************************
 * FUNCTIONS
 */

static uint8_t ttc_dlps_get_wakeup_active_level(void)
{
    return ttcBle.wakeupPinEnableState ? 1U : 0U;
}

static PAD_WAKEUP_POL_VAL ttc_dlps_get_wakeup_polarity(void)
{
    return ttc_dlps_get_wakeup_active_level() ? PAD_WAKEUP_POL_HIGH : PAD_WAKEUP_POL_LOW;
}

static void ttc_enter_dlps_config(void)
{
    /* #region debug-point uart-wakeup-low */
    ttc_dlps_enter_count++;
    DBG_DIRECT("[WUDBG] e=DE de=%u dx=%u sys=%u pin=%u", ttc_dlps_enter_count,
               ttc_dlps_exit_count, ttc_system_wakeup_irq_count, ttc_gpio_read(WAKEUP_PIN));
    /* #endregion debug-point uart-wakeup-low */

    ttc_uart_enter_dlps();

    /* UART pads follow the SDK DLPS UART sample: switch to software mode before sleep. */
    Pad_ControlSelectValue(DATA_UART_TX_PIN, PAD_SW_MODE);
    Pad_ControlSelectValue(DATA_UART_RX_PIN, PAD_SW_MODE);
    Pad_ControlSelectValue(WAKEUP_PIN, PAD_SW_MODE);
    System_WakeUpPinEnable(WAKEUP_PIN, ttc_dlps_get_wakeup_polarity(), PAD_WK_DEBOUNCE_ENABLE);
}

static void ttc_exit_dlps_config(void)
{
    Pad_ControlSelectValue(DATA_UART_TX_PIN, PAD_PINMUX_MODE);
    Pad_ControlSelectValue(DATA_UART_RX_PIN, PAD_PINMUX_MODE);
    Pad_ControlSelectValue(WAKEUP_PIN, PAD_PINMUX_MODE);
    ttc_uart_fast_wakeup();

    /* #region debug-point uart-wakeup-low */
    ttc_dlps_exit_count++;
    DBG_DIRECT("[WUDBG] e=DX de=%u dx=%u sys=%u pin=%u", ttc_dlps_enter_count,
               ttc_dlps_exit_count, ttc_system_wakeup_irq_count, ttc_gpio_read(WAKEUP_PIN));
    /* #endregion debug-point uart-wakeup-low */
}

static bool ttc_dlps_enter_check(void)
{
    /* 1. 只有控制引脚允许时才允许进入 DLPS */
    if (!ttc_uart_dlps_allowed()) {
        return false;
    }

    /* 2. 检查串口是否允许休眠 (硬件空闲且无待处理 RX 数据) */
    if (!ttc_uart_can_sleep()) {
        return false;
    }

    /* 3. 检查透传队列是否有待发送数据 (UART->BLE) */
    if (ttcPassthru_is_busy()) {
        return false;
    }

    /* 4. 检查是否处于产测运行状态 (如 1KHz PWM 输出) */
    if (ttc_ble_get_fun_state0() != 0 || ttc_ble_get_fun_state1() != 0) {
        return false;
    }

    return true;
}

static void ttc_pwr_mgr_init(void)
{
    dlps_check_cb_reg(ttc_dlps_enter_check);
    DLPS_IORegUserDlpsEnterCb(ttc_enter_dlps_config);
    DLPS_IORegUserDlpsExitCb(ttc_exit_dlps_config);
    DLPS_IORegister();
    lps_mode_set(LPM_DLPS_MODE);
    System_WakeUpPinEnable(WAKEUP_PIN, ttc_dlps_get_wakeup_polarity(), PAD_WK_DEBOUNCE_ENABLE);
}

/*******************************************************************************
 * @brief  发送普通启动提示文本
 * @param  msg 提示字符串
 * @return none
 ******************************************************************************/
static void ttc_main_send_text(const char *msg)
{
    if (msg != NULL) {
        ttc_uart_send((uint8_t *)msg, (uint16_t)strlen(msg));
    }
}

/*******************************************************************************
 * @brief  系统时钟和外设初始化
 * @return none
 ******************************************************************************/
static void ttc_system_init(void)
{
    RCC_PeriphClockCmd(APBPeriph_UART0, APBPeriph_UART0_CLOCK, ENABLE);
    RCC_PeriphClockCmd(APBPeriph_GPIO,  APBPeriph_GPIO_CLOCK,  ENABLE);
}

/*******************************************************************************
 * @brief  产测任务
 * @param  p_param 参数
 * @return none
 ******************************************************************************/
static void ttc_ptm_task(void *p_param)
{
    (void)p_param;
    uint8_t event;

    /* 启动 BLE 栈 (PTM 模式: 仅 DTM, 无广播/无 GATT) */
    ttc_ble_start_ptm();

    /* UART 初始化 */
    ttc_uart_init(UART_DEFAULT_BAUDRATE);

    /* AT 命令初始化 */
    ttcCmd_init();

    ttc_main_send_text(startup_mode_msg);
    ttc_uart_process();

    /* PTM 模式下的消息循环 (DTM HCI 处理需要消息驱动) */
    while (1) {
        if (os_msg_recv(ttc_ble_get_evt_queue(), &event, 0xFFFFFFFF)) {
            if (event == EVENT_IO_TO_APP) {
                T_IO_MSG io_msg;
                os_msg_recv(ttc_ble_get_io_queue(), &io_msg, 0);
            } else {
                gap_handle_msg(event);
            }
        }

        /* WAKEUP/INT 门控和 UART 收发处理 */
        ttc_uart_process();
        ttc_cmd_process();
    }
}

/*******************************************************************************
 * @brief  正常模式 UART RX 回调
 * @param  pData 数据指针
 * @param  len   长度
 * @return none
 ******************************************************************************/
static void ttc_normal_uart_rx_callback(uint8_t *pData, uint16_t len)
{
    if (pData == NULL || len == 0) return;

    /* 判断是否是 AT 命令 (支持 AT, at, At, aT) */
    if (len >= 2 && 
        (pData[0] == 'A' || pData[0] == 'a') && 
        (pData[1] == 'T' || pData[1] == 't')) {
        ttcCmd_atDecode(pData, len);
    } else {
        /* 数据透传: 按消息写入透传队列 */
        ttcPassthru_writeData(pData, len);
    }
}

/*******************************************************************************
 * @brief  正常模式任务
 * @param  p_param 参数
 * @return none
 ******************************************************************************/
#if CONFIG_PASSTHRU_ENABLE
static void ttc_normal_task(void *p_param)
{
    (void)p_param;
    uint8_t event;

    ttcCmd_init();
    ttc_ble_start();
    ttc_uart_init(UART_DEFAULT_BAUDRATE);
    ttc_uart_set_rx_callback(ttc_normal_uart_rx_callback);
    ttcPassthru_init();

    ttc_main_send_text(startup_mode_msg);
    ttcCmd_atRsp(0, AT_RSP_POWERON_INFO);
    ttc_uart_process();

    /* 消息驱动 + 透传主处理循环 */
    while (1) {
        if (os_msg_recv(ttc_ble_get_evt_queue(), &event, 0xFFFFFFFF)) {
            if (event == EVENT_IO_TO_APP) {
                T_IO_MSG io_msg;
                if (os_msg_recv(ttc_ble_get_io_queue(), &io_msg, 0)) {
                    ttc_ble_handle_io_msg(&io_msg);
                }
            } else {
                gap_handle_msg(event);
            }
        }

        /* 处理 UART ↔ BLE 透传数据 */
        ttc_uart_process();
        ttcPassthru_process();
        ttc_cmd_process();
    }
}
#endif

/*******************************************************************************
 * @brief  应用任务初始化
 * @return none
 ******************************************************************************/
static void application_task_init(void)
{
    void *task_handle;

    if (ttc_ptm_mode) {
        os_task_create(&task_handle, "ttc_ptm_task", ttc_ptm_task, 0,
                       512 * 4, 1);
    }
#if CONFIG_PASSTHRU_ENABLE
    else {
        os_task_create(&task_handle, "ttc_normal_task", ttc_normal_task, 0,
                       1024 * 4, 1);
    }
#endif
}

/*******************************************************************************
 * @brief  APP 主入口
 * @return int
 ******************************************************************************/
int main(void)
{
    /* 1. 系统初始化 */
    ttc_system_init();

    /* 2. GPIO 初始化 */
    ttc_gpio_init();

    /* 3. BLE 模块初始化 (参数默认值) */
    ttc_ble_init();

    /* 4. PTM 检测 */
    ttc_ptm_init();

#if CONFIG_PTM_TEST_GPIO
    if (ttc_ptm_get_mode()) {
        ttc_ptm_mode = 1;
        startup_mode_msg = "Mode: PTM (GPIO)\r\n";
    }
#endif

#if CONFIG_PTM_TEST_AT
    if (ptm_reset_code == PTM_RESET_CODE_ENTER) {
        ttc_ptm_set_mode(true);
        ttc_ptm_mode = 1;
        startup_mode_msg = "Mode: PTM (AT)\r\n";
    }
#endif

    if (ttc_ptm_mode) {
        /* ============ 产测模式 ============ */
        le_gap_init(0);
        gap_lib_init();
        ttc_pwr_mgr_init();
        application_task_init();
        os_sched_start();
    }
#if CONFIG_PASSTHRU_ENABLE
    else {
        /* ============ 正常模式 ============ */
        le_gap_init(CONFIG_BLE_MAX_CONNS);
        gap_lib_init();
        ttc_ble_gap_init();
        ttc_ble_profile_init();
        ttc_pwr_mgr_init();
        application_task_init();
        os_sched_start();
    }
#else
    else {
        /* 正常模式占位 */
        ttc_uart_init(UART_DEFAULT_BAUDRATE);
        ttcCmd_init();
        while (1) {}
    }
#endif

    return 0;
}

void System_Handler(void)
{
    if (System_WakeUpInterruptValue(WAKEUP_PIN) == SET) {
        uint8_t event = EVENT_IO_TO_APP;
        void *evt_queue = ttc_ble_get_evt_queue();

        /* #region debug-point uart-wakeup-low */
        ttc_system_wakeup_irq_count++;
        DBG_DIRECT("[WUDBG] e=SY de=%u dx=%u sys=%u pin=%u", ttc_dlps_enter_count,
                   ttc_dlps_exit_count, ttc_system_wakeup_irq_count, ttc_gpio_read(WAKEUP_PIN));
        /* #endregion debug-point uart-wakeup-low */

        System_WakeUpPinDisable(WAKEUP_PIN);
        Pad_ClearWakeupINTPendingBit(WAKEUP_PIN);
        ttc_uart_set_dlps_allowed(false);

        /* DLPS 唤醒后唤起主任务，确保 UART 状态机能及时恢复运行。 */
        if (evt_queue != NULL) {
            os_msg_send(evt_queue, &event, 0);
        }
    }
}
