/*******************************************************************************
 * @file ttc_factory.c
 *
 * @brief TTC 厂测模块 — RTL8762 实现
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
#include "rtl876x_gpio.h"
#include "rtl876x_pinmux.h"
#include "rtl876x_tim.h"
#include "rtl876x_rcc.h"
#include "ttc_config.h"
#include "ttc_factory.h"

/*******************************************************************************
* GLOBAL VARIABLES
*/

/*******************************************************************************
* LOCAL VARIABLES
*/

/** @brief 上一次模式 (0/1/2), 用于模式切换时正确关闭前一个模式 */
static uint8_t last_mode = 0;

/*******************************************************************************
 * FUNCTIONS
 */

/*******************************************************************************
 * @brief  关闭晶振测试输出
 * @return none
 ******************************************************************************/
static void ttc_factory_disable(void)
{
    if (last_mode == 1) {
        /* 关闭 32KHz 时钟输出 */
        Pinmux_Config(XTAL_OUT_PIN, DWGPIO);
        Pad_Config(XTAL_OUT_PIN, PAD_PINMUX_MODE, PAD_IS_PWRON,
                   PAD_PULL_NONE, PAD_OUT_DISABLE, PAD_OUT_LOW);
    } else if (last_mode == 2) {
        /* 关闭 PWM */
        TIM_Cmd(TIM0, DISABLE);

        Pinmux_Config(PWM_1KHZ_PIN, DWGPIO);
        Pad_Config(PWM_1KHZ_PIN, PAD_PINMUX_MODE, PAD_IS_PWRON,
                   PAD_PULL_NONE, PAD_OUT_DISABLE, PAD_OUT_LOW);
    }
}

/*******************************************************************************
 * @brief  输出 32KHz 时钟
 * @return none
 ******************************************************************************/
static void ttc_factory_32k_output(void)
{
    /* 配置引脚为 TIM0 PWM 输出 (timer_pwm0) */
    Pinmux_Config(XTAL_OUT_PIN, timer_pwm0);
    Pad_Config(XTAL_OUT_PIN, PAD_PINMUX_MODE, PAD_IS_PWRON,
               PAD_PULL_NONE, PAD_OUT_ENABLE, PAD_OUT_LOW);

    /* 使能 TIM 外设时钟 */
    RCC_PeriphClockCmd(APBPeriph_TIMER, APBPeriph_TIMER_CLOCK, ENABLE);

    /*
     * TIM0 配置:
     * - 时钟源: 40MHz
     * - Period: 1250 → 40MHz / 1250 = 32KHz
     * - High/Low Count: 625/625 → 50% 占空比
     */
    TIM_TimeBaseInitTypeDef tim_init;
    TIM_StructInit(&tim_init);
    tim_init.TIM_PWM_En         = PWM_ENABLE;
    tim_init.TIM_Period         = 1250 - 1;
    tim_init.TIM_PWM_High_Count = 625 - 1;
    tim_init.TIM_PWM_Low_Count  = 625 - 1;
    tim_init.TIM_Mode           = TIM_Mode_UserDefine;
    TIM_TimeBaseInit(TIM0, &tim_init);

    TIM_Cmd(TIM0, ENABLE);
}

/*******************************************************************************
 * @brief  输出 1KHz PWM
 * @return none
 ******************************************************************************/
static void ttc_factory_1khz_output(void)
{
    /* 配置引脚为 TIM0 PWM 输出 (timer_pwm0) */
    Pinmux_Config(PWM_1KHZ_PIN, timer_pwm0);
    Pad_Config(PWM_1KHZ_PIN, PAD_PINMUX_MODE, PAD_IS_PWRON,
               PAD_PULL_NONE, PAD_OUT_ENABLE, PAD_OUT_LOW);

    /* 使能 TIM 外设时钟 */
    RCC_PeriphClockCmd(APBPeriph_TIMER, APBPeriph_TIMER_CLOCK, ENABLE);

    /*
     * TIM0 配置:
     * - 时钟源: 40MHz
     * - Period: 40000 → 40MHz / 40000 = 1KHz
     * - High/Low Count: 20000/20000 → 50% 占空比
     */
    TIM_TimeBaseInitTypeDef tim_init;
    TIM_StructInit(&tim_init);
    tim_init.TIM_PWM_En         = PWM_ENABLE;
    tim_init.TIM_Period         = 40000 - 1;
    tim_init.TIM_PWM_High_Count = 20000 - 1;
    tim_init.TIM_PWM_Low_Count  = 20000 - 1;
    tim_init.TIM_Mode           = TIM_Mode_UserDefine;
    TIM_TimeBaseInit(TIM0, &tim_init);

    TIM_Cmd(TIM0, ENABLE);
}

/*******************************************************************************
 * @brief  晶振测试/输出 (对应用层接口)
 * @param  mode  0=关闭, 1=32KHz输出, 2=1KHz PWM输出
 * @return 0=成功, 1=失败
 ******************************************************************************/
uint8_t ttc_oscillator_test(uint8_t mode)
{
    /* 先关闭上一个模式 */
    if (mode != last_mode) {
        ttc_factory_disable();
    }

    switch (mode) {
    case 0:
        /* 已在 ttc_factory_disable() 中处理 */
        break;

    case 1:
        ttc_factory_32k_output();
        break;

    case 2:
        ttc_factory_1khz_output();
        break;

    default:
        return 1;
    }

    last_mode = mode;
    return 0;
}

/*******************************************************************************
 * @brief  恢复出厂设置
 * @return none
 ******************************************************************************/
void ttc_factory_restore(void)
{
    /* TODO: 清除 Flash 中的用户配置和配对信息 */
    /* RTL8762: 使用 ftl_save/ftl_load 或 flash_erase */
}
