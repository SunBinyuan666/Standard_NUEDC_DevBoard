/*****************************************************************************
 * @file      bsp_key.c
 * @author    Sunbinyuan（EEE2409036@xmu.edu.my）
 * @version   V1.0.0
 * @date      2026-11-12
 * @brief     板载按键原始电平读取实现
 *
 * @hardware  SW2=PE13 SW3=PE14 SW4=PE15, 按下接地, 内部上拉(已配于.ioc)
 * @history   V1.0.0 首版                                            ---2026-11-12
 ******************************************************************************/
#include "stm32f1xx_hal.h"
#include "main.h"
#include "bsp_key.h"

/* 端口/引脚查表驱动: 加按键只加表项不改逻辑 */
static GPIO_TypeDef *const g_key_port[KEY_ID_COUNT] =
{
    GPIOE, GPIOE, GPIOE,
};
static const uint16_t g_key_pin[KEY_ID_COUNT] =
{
    GPIO_PIN_13, GPIO_PIN_14, GPIO_PIN_15,
};

/*************************************
 * 函数名称 ： bsp_key_read_raw
 * 描述     ： 读按键瞬时电平, 低电平=按下
 * 输入     ： key_id - 按键编号
 * 输出     ： 无
 * 返回     ： 1=按下 0=松开/编号非法
 **************************************/
uint8_t bsp_key_read_raw(uint8_t key_id)
{
    if ( key_id >= KEY_ID_COUNT )
    {
        return 0U;
    }
    /* 按下=RESET(接地), 松开=SET(上拉), 返回语义取反为"1=按下" */
    return ( HAL_GPIO_ReadPin(g_key_port[key_id], g_key_pin[key_id])
             == GPIO_PIN_RESET ) ? 1U : 0U;
}
