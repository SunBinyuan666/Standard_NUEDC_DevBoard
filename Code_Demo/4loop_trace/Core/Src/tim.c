/*****************************************************************************
 * @file      tim.c
 * @author    Sunbinyuan（EEE2409036@xmu.edu.my）
 * @version   V1.0.0
 * @date      2026-11-12
 * @brief     TIM3 四路 20kHz 电机 PWM 与 TIM2 FreeRTOS HAL 时基初始化
 *           （对应 .ioc: TIM3 CH1~CH4 PSC=0 ARR=3599; TIM2 PSC=71 ARR=999）
 *
 * @note      TIM3 频率推导(设计要求 §3.1):
 *           定时器时钟 = APB1 定时器时钟 = 72MHz(APB1=36MHz 分频≠1 时×2)
 *           PWM频率 = 72e6 / ((PSC+1)*(ARR+1)) = 72e6/(1*3600) = 20kHz
 *           CCR=Pulse=0 → 上电占空比 0%, 电机不动(安全默认)
 *
 *           TIM2 作 HAL 时基(设计要求 §4.1 第4条): SysTick 已被
 *           FreeRTOS 独占, HAL_GetTick/HAL_Delay 改由 TIM2 中断驱动,
 *           1MHz 计数(PSC=71), 1ms 溢出(ARR=999)。
 * @history   V1.0.0 首版: 手工生成(等价 CubeMX 输出结构)     ---2026-11-12
 ******************************************************************************/
#include "tim.h"

TIM_HandleTypeDef htim2;
TIM_HandleTypeDef htim3;

/*************************************
 * 函数名称 ： MX_TIM2_Init
 * 描述     ： TIM2 初始化为 1ms 中断时基(HAL tick 源)
 * 输入     ： 无
 * 输出     ： 无
 * 返回     ： 无
 **************************************/
void MX_TIM2_Init(void)
{
    TIM_ClockConfigTypeDef sClockSourceConfig = {0};
    TIM_MasterConfigTypeDef sMasterConfig = {0};

    htim2.Instance = TIM2;
    htim2.Init.Prescaler = 71U;                     /* 72MHz/72 = 1MHz */
    htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
    htim2.Init.Period = 999U;                       /* 1MHz/1000 = 1kHz */
    htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
    htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
    if ( HAL_TIM_Base_Init(&htim2) != HAL_OK )
    {
        Error_Handler();
    }
    sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
    if ( HAL_TIM_ConfigClockSource(&htim2, &sClockSourceConfig) != HAL_OK )
    {
        Error_Handler();
    }
    sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
    sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
    if ( HAL_TIMEx_MasterConfigSynchronization(&htim2,
                                               &sMasterConfig) != HAL_OK )
    {
        Error_Handler();
    }
}

/*************************************
 * 函数名称 ： MX_TIM3_Init
 * 描述     ： TIM3 四通道 PWM 初始化(20kHz, CCR 全 0)
 * 输入     ： 无
 * 输出     ： 无
 * 返回     ： 无
 **************************************/
void MX_TIM3_Init(void)
{
    TIM_ClockConfigTypeDef sClockSourceConfig = {0};
    TIM_MasterConfigTypeDef sMasterConfig = {0};
    TIM_OC_InitTypeDef sConfigOC = {0};

    htim3.Instance = TIM3;
    htim3.Init.Prescaler = 0U;                      /* 72MHz 直通 */
    htim3.Init.CounterMode = TIM_COUNTERMODE_UP;
    htim3.Init.Period = 3599U;                      /* 72e6/3600 = 20kHz */
    htim3.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
    htim3.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
    if ( HAL_TIM_Base_Init(&htim3) != HAL_OK )
    {
        Error_Handler();
    }
    sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
    if ( HAL_TIM_ConfigClockSource(&htim3, &sClockSourceConfig) != HAL_OK )
    {
        Error_Handler();
    }
    if ( HAL_TIM_PWM_Init(&htim3) != HAL_OK )
    {
        Error_Handler();
    }
    sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
    sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
    if ( HAL_TIMEx_MasterConfigSynchronization(&htim3,
                                               &sMasterConfig) != HAL_OK )
    {
        Error_Handler();
    }

    /* PWM mode 1: CNT<CCR 输出有效; Pulse=0 上电安全零占空比 */
    sConfigOC.OCMode = TIM_OCMODE_PWM1;
    sConfigOC.Pulse = 0U;
    sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
    sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;

    if ( HAL_TIM_PWM_ConfigChannel(&htim3, &sConfigOC,
                                   TIM_CHANNEL_1) != HAL_OK )
    {
        Error_Handler();
    }
    if ( HAL_TIM_PWM_ConfigChannel(&htim3, &sConfigOC,
                                   TIM_CHANNEL_2) != HAL_OK )
    {
        Error_Handler();
    }
    if ( HAL_TIM_PWM_ConfigChannel(&htim3, &sConfigOC,
                                   TIM_CHANNEL_3) != HAL_OK )
    {
        Error_Handler();
    }
    if ( HAL_TIM_PWM_ConfigChannel(&htim3, &sConfigOC,
                                   TIM_CHANNEL_4) != HAL_OK )
    {
        Error_Handler();
    }
}

/*************************************
 * 函数名称 ： HAL_TIM_Base_MspInit
 * 描述     ： TIM2/TIM3 时钟与引脚复用初始化(HAL 弱符号覆盖, 禁止 static)
 * 输入     ： htim_base - 定时器句柄
 * 输出     ： 无
 * 返回     ： 无
 * 注意     ： F1 的 PWM 引脚 = GPIO_MODE_AF_PP(复用推挽);
 *           NVIC: 仅 TIM2(HAL时基)开中断, TIM3 纯硬件输出无中断
 **************************************/
void HAL_TIM_Base_MspInit(TIM_HandleTypeDef *htim_base)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    if ( htim_base->Instance == TIM2 )
    {
        __HAL_RCC_TIM2_CLK_ENABLE();
        HAL_NVIC_SetPriority(TIM2_IRQn, 0, 0);
        HAL_NVIC_EnableIRQ(TIM2_IRQn);
    }
    else if ( htim_base->Instance == TIM3 )
    {
        __HAL_RCC_TIM3_CLK_ENABLE();
        __HAL_RCC_GPIOA_CLK_ENABLE();
        __HAL_RCC_GPIOB_CLK_ENABLE();

        /* TIM3_CH1=PA6, CH2=PA7 (F1: AF 推挽, 无 AFRL 选择器) */
        GPIO_InitStruct.Pin = GPIO_PIN_6 | GPIO_PIN_7;
        GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
        GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
        HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

        /* TIM3_CH3=PB0, CH4=PB1 */
        GPIO_InitStruct.Pin = GPIO_PIN_0 | GPIO_PIN_1;
        HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);
    }
}
