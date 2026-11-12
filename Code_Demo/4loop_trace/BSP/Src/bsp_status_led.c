/*****************************************************************************
 * @file      bsp_status_led.c
 * @author    Sunbinyuan（EEE2409036@xmu.edu.my）
 * @version   V1.0.0
 * @date      2026-11-12
 * @brief     板载状态 LED 驱动实现（显式 ON/OFF, 不用三元宏陷阱）
 *
 * @hardware  LED3=PB6 LED4=PB7 LED5=PD8, 共阳低电平点亮
 * @history   V1.0.0 首版                                            ---2026-11-12
 ******************************************************************************/
#include "stm32f1xx_hal.h"
#include "main.h"
#include "bsp_status_led.h"

/* 端口/引脚查表(GPIO_TypeDef *const, 非 const GPIO_TypeDef*: HAL参数兼容) */
static GPIO_TypeDef *const g_led_port[STATUS_LED_COUNT] =
{
    GPIOB, GPIOB, GPIOD,
};
static const uint16_t g_led_pin[STATUS_LED_COUNT] =
{
    GPIO_PIN_6, GPIO_PIN_7, GPIO_PIN_8,
};

/*************************************
 * 函数名称 ： bsp_led_write
 * 描述     ： LED 开关控制(低电平点亮)
 * 输入     ： led_id - LED编号; on - 1亮 0灭
 * 输出     ： 无
 * 返回     ： 无
 **************************************/
void bsp_led_write(uint8_t led_id, uint8_t on)
{
    if ( led_id >= STATUS_LED_COUNT )
    {
        return;
    }
    /* 低电平点亮: on=1 → 输出 RESET */
    HAL_GPIO_WritePin(g_led_port[led_id], g_led_pin[led_id],
                      ( on != 0U ) ? GPIO_PIN_RESET : GPIO_PIN_SET);
}

/*************************************
 * 函数名称 ： bsp_led_toggle
 * 描述     ： 翻转 LED(闪烁由调用方周期调用形成节拍)
 * 输入     ： led_id - LED编号
 * 输出     ： 无
 * 返回     ： 无
 **************************************/
void bsp_led_toggle(uint8_t led_id)
{
    if ( led_id >= STATUS_LED_COUNT )
    {
        return;
    }
    HAL_GPIO_TogglePin(g_led_port[led_id], g_led_pin[led_id]);
}
