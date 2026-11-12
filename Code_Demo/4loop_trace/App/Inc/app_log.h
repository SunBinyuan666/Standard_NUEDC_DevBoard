/*****************************************************************************
 * @file      app_log.h
 * @author    Sunbinyuan（EEE2409036@xmu.edu.my）
 * @version   V1.0.0
 * @date      2026-11-12
 * @brief     非阻塞日志接口（消息队列+日志任务, 控制链零阻塞）
 *
 * @history   V1.0.0 首版                                            ---2026-11-12
 ******************************************************************************/
#ifndef APP_LOG_H
#define APP_LOG_H

#include <stdint.h>
#include "app_types.h"

/* 日志消息: 定长短行, 避免变长拷贝; ASCII 英文输出(终端直连不乱码) */
typedef struct
{
    VehicleState_t state;       /* 状态快照 */
    uint8_t        mask;        /* 传感器掩码 */
    int8_t         position;    /* 线位置 */
    int16_t        left_duty;   /* 左命令 */
    int16_t        right_duty;  /* 右命令 */
    FaultCode_t    fault;       /* 故障码 */
    uint32_t       tick;        /* 时间戳 */
} LogMsg_t;

/*************************************
 * 函数名称 ： app_log_init
 * 描述     ： 创建日志队列(静态), 失败返回0
 * 输入     ： 无
 * 输出     ： 无
 * 返回     ： 1=成功 0=RTOS对象失败(调用方置故障)
 **************************************/
uint8_t app_log_init(void);

/*************************************
 * 函数名称 ： app_log_submit
 * 描述     ： 非阻塞提交日志快照(队满丢弃并计数, §5.7)
 * 输入     ： msg - 日志内容拷贝
 * 输出     ： 无
 * 返回     ： 无
 * 注意     ： 任意任务可调, 立即返回绝不等待
 **************************************/
void app_log_submit(const LogMsg_t *msg);

/*************************************
 * 函数名称 ： app_log_task
 * 描述     ： 日志任务函数: 100ms 汇总输出串口摘要
 * 输入     ： argument - 未用
 * 输出     ： 无
 * 返回     ： 无
 * 注意     ： 全工程唯一允许阻塞 UART 的任务
 **************************************/
void app_log_task(void *argument);

#endif /* APP_LOG_H */
