/*****************************************************************************
 * @file      usart.c
 * @author    Sunbinyuan（EEE2409036@xmu.edu.my）
 * @version   V1.0.0
 * @date      2026-11-12
 * @brief     USART1 调试日志串口初始化(115200-8-N-1, PA9/PA10)
 *
 * @note      板载 CH340C 已交叉连接(TXD→PA10, RXD→PA9), 直出 USB。
 *           仅 status_log_task 阻塞调用 HAL_UART_Transmit,
 *           实时任务日志一律走 app_log 队列(设计要求 §5.7)。
 * @history   V1.0.0 首版                                            ---2026-11-12
 ******************************************************************************/
#include "usart.h"

UART_HandleTypeDef huart1;

/*************************************
 * 函数名称 ： MX_USART1_UART_Init
 * 描述     ： USART1 异步初始化 115200/8/N/1
 * 输入     ： 无
 * 输出     ： 无
 * 返回     ： 无
 **************************************/
void MX_USART1_UART_Init(void)
{
    huart1.Instance = USART1;
    huart1.Init.BaudRate = 115200U;
    huart1.Init.WordLength = UART_WORDLENGTH_8B;
    huart1.Init.StopBits = UART_STOPBITS_1;
    huart1.Init.Parity = UART_PARITY_NONE;
    huart1.Init.Mode = UART_MODE_TX_RX;
    huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    huart1.Init.OverSampling = UART_OVERSAMPLING_16;
    if ( HAL_UART_Init(&huart1) != HAL_OK )
    {
        Error_Handler();
    }
}

/*************************************
 * 函数名称 ： HAL_UART_MspInit
 * 描述     ： USART1 时钟/引脚/NVIC(HAL 弱符号覆盖, 禁止 static)
 * 输入     ： huart - 串口句柄
 * 输出     ： 无
 * 返回     ： 无
 * 注意     ： 只发送不接中断(§4.1 第6条: 无 UART RX 中断需求);
 *           NVIC 不使能 USART1_IRQn
 **************************************/
void HAL_UART_MspInit(UART_HandleTypeDef *huart)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    if ( huart->Instance == USART1 )
    {
        __HAL_RCC_USART1_CLK_ENABLE();
        __HAL_RCC_GPIOA_CLK_ENABLE();

        /* PA9=TX 复用推挽; PA10=RX 浮空输入(F1 无 AF 输入模式) */
        GPIO_InitStruct.Pin = GPIO_PIN_9;
        GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
        GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
        HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

        GPIO_InitStruct.Pin = GPIO_PIN_10;
        GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
        GPIO_InitStruct.Pull = GPIO_NOPULL;
        HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);
    }
}
