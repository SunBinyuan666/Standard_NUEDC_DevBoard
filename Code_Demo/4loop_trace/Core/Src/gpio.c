/*******************************************************************************
 * @file      gpio.c
 * @author    Sunbinyuan（EEE2409036@xmu.edu.my）
 * @version   V1.1.0
 * @date      2026-11-13
 * @brief     四电机方向脚与双驱动板STBY初始化
 *
 * @note      8路方向脚和PE11/PE12 STBY均初始化为低电平。
 *           STBY初始低 + 硬件10k下拉 = 复位/下载期间驱动器默认关闭。
 *           循迹传感器、按键和状态LED不再参与本测试固件。
 *
 * @history   V1.1.0 删除循迹/按键/LED GPIO                   ---2026-11-13
 *            V1.0.0 首版: 循迹工程全部GPIO                   ---2026-11-12
 ******************************************************************************/
#include "gpio.h"

/*************************************
 * 函数名称 ： MX_GPIO_Init
 * 描述     ： 配置四路电机方向脚与两个STBY, 上电保持安全低电平
 * 输入     ： 无
 * 输出     ： 无
 * 返回     ： 无
 **************************************/
void MX_GPIO_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    __HAL_RCC_GPIOE_CLK_ENABLE();

    /* 先写初始低电平再配置输出, 避免初始化瞬间产生毛刺 */
    HAL_GPIO_WritePin(GPIOE,
                      GPIO_PIN_2 | GPIO_PIN_3 | GPIO_PIN_4 | GPIO_PIN_5 |
                      GPIO_PIN_7 | GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 |
                      GPIO_PIN_11 | GPIO_PIN_12,
                      GPIO_PIN_RESET);

    GPIO_InitStruct.Pin = GPIO_PIN_2 | GPIO_PIN_3 | GPIO_PIN_4 |
                          GPIO_PIN_5 | GPIO_PIN_7 | GPIO_PIN_8 |
                          GPIO_PIN_9 | GPIO_PIN_10 | GPIO_PIN_11 |
                          GPIO_PIN_12;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOE, &GPIO_InitStruct);
}
