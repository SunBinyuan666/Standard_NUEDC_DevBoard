/*****************************************************************************
 * @file      usart.c
 * @author    Sunbinyuan（EEE2409036@xmu.edu.my）
 * @version   V1.1.0
 * @date      2026-11-13
 * @brief     USART1 测试日志串口(115200-8-N-1, PA9/PA10)
 *
 * @note      板载 CH340C 已交叉连接(TXD→PA10, RXD→PA9), 直出 USB。
 *           GCC newlib通过_write重定向printf, 测试仅在步骤切换时发送。
 * @history   V1.1.0 增加printf重定向, 改为裸机测试日志        ---2026-11-13
 *            V1.0.0 首版: RTOS日志串口                       ---2026-11-12
 ******************************************************************************/
#include "usart.h"

UART_HandleTypeDef huart1;

/*************************************
 * 函数名称 ： _write
 * 描述     ： GCC newlib标准输出重定向到USART1, 供printf步骤日志使用
 * 输入     ： file - 文件描述符(未用); ptr - 数据指针; len - 字节数
 * 输出     ： 无
 * 返回     ： 成功返回len, 失败返回-1
 **************************************/
int _write(int file, char *ptr, int len)
{
    (void)file;
    if (HAL_UART_Transmit(&huart1, (uint8_t *)ptr, (uint16_t)len,
                          HAL_MAX_DELAY) != HAL_OK)
    {
        return -1;
    }
    return len;
}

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
