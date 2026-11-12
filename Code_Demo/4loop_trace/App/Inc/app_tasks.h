/*****************************************************************************
 * @file      app_tasks.h
 * @author    Sunbinyuan（EEE2409036@xmu.edu.my）
 * @version   V1.0.0
 * @date      2026-11-12
 * @brief     传感器/控制/UI 任务入口与创建接口（app_safety 放电机任务）
 *
 * @history   V1.0.0 首版                                            ---2026-11-12
 ******************************************************************************/
#ifndef APP_TASKS_H
#define APP_TASKS_H

#include <stdint.h>

/*************************************
 * 函数名称 ： app_tasks_create_all
 * 描述     ： 创建除电机任务外的全部任务(传感器/控制/UI/日志)
 * 输入     ： 无
 * 输出     ： 无
 * 返回     ： 1=全部成功 0=任一失败(调用方置FAULT锁存)
 **************************************/
uint8_t app_tasks_create_all(void);

#endif /* APP_TASKS_H */
