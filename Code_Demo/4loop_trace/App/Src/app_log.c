/*****************************************************************************
 * @file      app_log.c
 * @author    Sunbinyuan（EEE2409036@xmu.edu.my）
 * @version   V1.0.0
 * @date      2026-11-12
 * @brief     非阻塞日志实现（log_queue 有界队列 + 唯一 UART 消费者）
 *
 * @note      队列契约(§6.2 第4条): 生产者=传感器/控制/电机/UI任务,
 *            消费者=status_log_task, 长度 LOG_QUEUE_LENGTH=8,
 *            满时丢最旧(osMessageQueuePut 覆盖语义用 tryPut+丢计数),
 *            生产侧永不阻塞。
 * @history   V1.0.0 首版                                            ---2026-11-12
 ******************************************************************************/
#include <stdio.h>
#include <string.h>
#include "cmsis_os2.h"
#include "FreeRTOS.h"
#include "queue.h"
#include "usart.h"
#include "app_config.h"
#include "app_log.h"
#include "app_vehicle.h"

/* 静态队列资源(§4.3: 运行期禁止动态创建) */
static osMessageQueueId_t g_log_queue;
static uint8_t g_log_pool[LOG_QUEUE_LENGTH * sizeof(LogMsg_t)];
static StaticQueue_t g_log_cb;      /* 控制块与 mq_mem 成对提供 */
static osMessageQueueAttr_t g_log_attr;
static uint32_t g_log_dropped;    /* 丢弃计数, 日志自诊断 */

/*************************************
 * 函数名称 ： app_log_init
 * 描述     ： 创建日志消息队列(静态内存)
 **************************************/
uint8_t app_log_init(void)
{
    memset(&g_log_attr, 0, sizeof(g_log_attr));
    g_log_attr.name = "log_q";
    g_log_attr.cb_mem = &g_log_cb;
    g_log_attr.cb_size = sizeof(g_log_cb);
    g_log_attr.mq_mem = g_log_pool;
    g_log_attr.mq_size = sizeof(g_log_pool);

    g_log_queue = osMessageQueueNew(LOG_QUEUE_LENGTH, sizeof(LogMsg_t),
                                    &g_log_attr);
    return ( g_log_queue != NULL ) ? 1U : 0U;
}

/*************************************
 * 函数名称 ： app_log_submit
 * 描述     ： 非阻塞投递日志(满则丢弃+计数)
 * 输入     ： msg
 * 输出     ： 无
 * 返回     ： 无
 **************************************/
void app_log_submit(const LogMsg_t *msg)
{
    osStatus_t st;

    if ( ( g_log_queue == NULL ) || ( msg == NULL ) )
    {
        return;
    }
    /* 0 超时 = 永不等待; 满时丢弃并计数, 不阻塞控制链 */
    st = osMessageQueuePut(g_log_queue, msg, 0U, 0U);
    if ( st != osOK )
    {
        g_log_dropped++;
    }
}

/*************************************
 * 函数名称 ： app_log_task
 * 描述     ： 日志任务: 排空队列取最新+周期摘要输出
 * 输入     ： argument - 未用
 * 输出     ： 无
 * 返回     ： 无
 * 注意     ： snprintf+HAL_UART_Transmit 阻塞只发生在本低优先级任务
 **************************************/
void app_log_task(void *argument)
{
    (void)argument;
    LogMsg_t latest;
    char line[96];
    static const char *state_name[] =
    {
        "BOOT", "IDLE", "RUN", "LOST", "FAULT",
    };
    static const char *fault_name[] =
    {
        "NONE", "INIT", "CMDTO", "RTOSOBJ", "STKOVF", "HEAP", "STALE",
    };

    for ( ; ; )
    {
        /* 排空队列只留最新一帧(旧帧对观察无价值) */
        uint8_t have = 0U;
        while ( osMessageQueueGet(g_log_queue, &latest, NULL, 0U ) == osOK )
        {
            have = 1U;
        }
        if ( have != 0U )
        {
            (void)snprintf(line, sizeof(line),
                           "st=%s mask=0x%X pos=%d L=%d R=%d "
                           "flt=%s drop=%lu\r\n",
                           state_name[latest.state % 5U],
                           latest.mask,
                           latest.position,
                           latest.left_duty,
                           latest.right_duty,
                           fault_name[latest.fault % 7U],
                           ( unsigned long )g_log_dropped);
            (void)HAL_UART_Transmit(&huart1, ( uint8_t * )line,
                                    ( uint16_t )strlen(line), 20U);
        }
        /* 100ms 周期(§5.7: 100~200ms 最多一次) */
        osDelay(LOG_TASK_PERIOD_MS);
    }
}
