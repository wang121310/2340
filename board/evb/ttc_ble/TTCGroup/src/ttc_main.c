/*******************************************************************************
 * @file      ttc_main.c
 * @brief     TTC BLE 主入口 + 产测模式 GPIO 检测
 *
 * @details   上电流程:
 *            1. 检测 PTM 引脚电平 → 判断是否进入产测模式
 *            2. 产测模式: 初始化 BLE 栈 (仅 PTM 功能) + UART 命令协议
 *            3. 正常模式: 初始化完整 BLE 栈 + 透传 Profile (后续实现)
 *
 *            产测入口: 测试治具将 PTM_PIN_LOW1/2 接地, PTM_PIN_HIG1/2 接 VDD,
 *            芯片上电持续采样 100 次确认电平稳定后进入产测。
 *
 * @version   1.0.0
 * @date      2026-05-12
 * @author
 * - TTC
 ******************************************************************************/

/*******************************************************************************
 * INCLUDES
 */
#include "app_section.h"
#include "flash_device.h"
#include "gap_le.h"
#include "os_sched.h"
#include "rtl876x_gpio.h"
#include "rtl876x_pinmux.h"
#include "platform_utils.h"
#include "ttc_config.h"
#include "ttc_app_task.h"
#if CONFIG_PASSTHRU_ENABLE
#include "ttc_app_normal.h"
#endif

/*******************************************************************************
* LOCAL VARIABLES
*/
uint8_t ttc_ptm_mode = 0;                  //!< 1=产测模式, 0=正常模式

/*******************************************************************************
 * FUNCTIONS
 */

/*******************************************************************************
 * @brief  GPIO 电平检测——判断是否进入产测模式
 *         连续采样 100 次 (间隔 100us)，全部满足特定电平组合才确认进入。
 *         这样做的目的是防止 GPIO 浮空或抖动导致误触发。
 *
 *         电平要求:
 *           PTM_PIN_LOW1 = 0 (接地)
 *           PTM_PIN_LOW2 = 0 (接地)
 *           PTM_PIN_HIG1 = 1 (接 VDD)
 *           PTM_PIN_HIG2 = 1 (接 VDD)
 *
 *         若未进入产测模式，释放引脚为默认状态，避免影响后续正常功能。
 *
 * @param  none
 * @return 1=进入产测模式, 0=正常模式
 ******************************************************************************/
static uint8_t ttc_ptm_gpio_check(void)
{
    uint8_t count = 0;

    /* 配置检测引脚为输入 */
    Pinmux_Config(PTM_PIN_LOW1, DWGPIO);
    Pinmux_Config(PTM_PIN_LOW2, DWGPIO);
    Pinmux_Config(PTM_PIN_HIG1, DWGPIO);
    Pinmux_Config(PTM_PIN_HIG2, DWGPIO);

    Pad_Config(PTM_PIN_LOW1, PAD_PINMUX_MODE, PAD_IS_PWRON,
               PAD_PULL_UP, PAD_OUT_DISABLE, PAD_OUT_LOW);
    Pad_Config(PTM_PIN_LOW2, PAD_PINMUX_MODE, PAD_IS_PWRON,
               PAD_PULL_UP, PAD_OUT_DISABLE, PAD_OUT_LOW);
    Pad_Config(PTM_PIN_HIG1, PAD_PINMUX_MODE, PAD_IS_PWRON,
               PAD_PULL_DOWN, PAD_OUT_DISABLE, PAD_OUT_LOW);
    Pad_Config(PTM_PIN_HIG2, PAD_PINMUX_MODE, PAD_IS_PWRON,
               PAD_PULL_DOWN, PAD_OUT_DISABLE, PAD_OUT_LOW);

    GPIO_InitTypeDef gpio_init;
    GPIO_StructInit(&gpio_init);
    gpio_init.GPIO_Mode = GPIO_Mode_IN;

    gpio_init.GPIO_Pin = GPIO_GetPin(PTM_PIN_LOW1);
    GPIO_Init(&gpio_init);
    gpio_init.GPIO_Pin = GPIO_GetPin(PTM_PIN_LOW2);
    GPIO_Init(&gpio_init);
    gpio_init.GPIO_Pin = GPIO_GetPin(PTM_PIN_HIG1);
    GPIO_Init(&gpio_init);
    gpio_init.GPIO_Pin = GPIO_GetPin(PTM_PIN_HIG2);
    GPIO_Init(&gpio_init);

    /* 连续采样 100 次 (总延时约 10ms)，全部满足才确认 */
    while (count < 100) {
        if (GPIO_ReadInputDataBit(GPIO_GetPin(PTM_PIN_LOW1)) == 0 &&
            GPIO_ReadInputDataBit(GPIO_GetPin(PTM_PIN_LOW2)) == 0 &&
            GPIO_ReadInputDataBit(GPIO_GetPin(PTM_PIN_HIG1)) == 1 &&
            GPIO_ReadInputDataBit(GPIO_GetPin(PTM_PIN_HIG2)) == 1) {
            count++;
            platform_delay_us(100);
        } else {
            break;
        }
    }

    if (count >= 100) {
        return 1;
    }

    /* 非产测模式，释放引脚为默认状态 */
    Pad_Config(PTM_PIN_LOW1, PAD_PINMUX_MODE, PAD_IS_PWRON,
               PAD_PULL_NONE, PAD_OUT_DISABLE, PAD_OUT_LOW);
    Pad_Config(PTM_PIN_LOW2, PAD_PINMUX_MODE, PAD_IS_PWRON,
               PAD_PULL_NONE, PAD_OUT_DISABLE, PAD_OUT_LOW);
    Pad_Config(PTM_PIN_HIG1, PAD_PINMUX_MODE, PAD_IS_PWRON,
               PAD_PULL_NONE, PAD_OUT_DISABLE, PAD_OUT_LOW);
    Pad_Config(PTM_PIN_HIG2, PAD_PINMUX_MODE, PAD_IS_PWRON,
               PAD_PULL_NONE, PAD_OUT_DISABLE, PAD_OUT_LOW);

    return 0;
}

/*******************************************************************************
 * @brief  APP 主入口
 *
 *         启动流程:
 *         - 产测模式 (ttc_ptm_mode=1):
 *           le_gap_init() → gap_lib_init() → le_register_app_cb(ttc_gap_callback)
 *           → application_task_init() → os_sched_start()
 *           然后由 ttc_mp_task 初始化 UART 命令协议，等待 PC 指令
 *
 *         - 正常模式 (ttc_ptm_mode=0):
 *           后续将添加完整 BLE 栈初始化 + 透传 Profile
 *           当前阶段进入空循环占位
 *
 * @return int (防止编译警告)
 ******************************************************************************/
int main(void)
{
#if CONFIG_PTM_TEST_GPIO
    ttc_ptm_mode = ttc_ptm_gpio_check();
#else
    ttc_ptm_mode = 0;
#endif

    if (ttc_ptm_mode) {
        /* 产测模式 */
        le_gap_init(0);
        gap_lib_init();
        le_register_app_cb(ttc_gap_callback);
        application_task_init();
        os_sched_start();
    }
#if CONFIG_PASSTHRU_ENABLE
    else {
        /* 正常模式: 透传功能 */
        le_gap_init(1);
        gap_lib_init();
        ttc_app_normal_gap_init();
        ttc_app_normal_profile_init();
        ttc_app_normal_task_init();
        os_sched_start();
    }
#else
    else {
        while (1) {
        }
    }
#endif

    return 0;
}
