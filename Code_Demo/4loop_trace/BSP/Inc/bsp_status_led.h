/*****************************************************************************
 * @file      bsp_status_led.h
 * @author    Sunbinyuan（EEE2409036@xmu.edu.my）
 * @version   V1.0.0
 * @date      2026-11-12
 * @brief     板载状态 LED 接口（低电平点亮）
 *
 * @hardware  LED3=PB6(运行指示) LED4=PB7(丢线指示) LED5=PD8(故障指示);
 *           共阳接法低电平点亮, 初始输出高=熄灭(已配于.ioc)
 * @history   V1.0.0 首版                                            ---2026-11-12
 ******************************************************************************/
#ifndef BSP_STATUS_LED_H
#define BSP_STATUS_LED_H

#include <stdint.h>

/* LED 编号(用板子丝印编号, 不用 demo 相对编号) */
#define STATUS_LED_ID_LED3   0U   /* 运行指示: 运行慢闪/停止熄灭 */
#define STATUS_LED_ID_LED4   1U   /* 丢线指示: 持续丢线常亮 */
#define STATUS_LED_ID_LED5   2U   /* 故障指示: 故障快闪 */
#define STATUS_LED_COUNT     3U

/*************************************
 * 函数名称 ： bsp_led_write
 * 描述     ： 点亮或熄灭指定 LED
 * 输入     ： led_id - STATUS_LED_ID_LED3~LED5
 *            on - 1=点亮(输出低) 0=熄灭(输出高)
 * 输出     ： 无
 * 返回     ： 无
 **************************************/
void bsp_led_write(uint8_t led_id, uint8_t on);

/*************************************
 * 函数名称 ： bsp_led_toggle
 * 描述     ： 翻转指定 LED 状态(闪烁节拍由调用方周期驱动)
 * 输入     ： led_id - LED 编号
 * 输出     ： 无
 * 返回     ： 无
 **************************************/
void bsp_led_toggle(uint8_t led_id);

#endif /* BSP_STATUS_LED_H */
