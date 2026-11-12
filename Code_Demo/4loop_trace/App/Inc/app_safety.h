/*****************************************************************************
 * @file      app_safety.h
 * @author    Sunbinyuan（EEE2409036@xmu.edu.my）
 * @version   V1.0.0
 * @date      2026-11-12
 * @brief     安全条件判定与电机安全任务接口
 *
 * @history   V1.0.0 首版                                            ---2026-11-12
 ******************************************************************************/
#ifndef APP_SAFETY_H
#define APP_SAFETY_H

#include "app_types.h"

/*************************************
 * 函数名称 ： app_safety_init
 * 描述     ： 创建 motor_cmd_queue 与 sensor_queue(静态, 长度1)
 * 输入     ： 无
 * 输出     ： 无
 * 返回     ： 1=成功 0=RTOS对象失败
 **************************************/
uint8_t app_safety_init(void);

/*************************************
 * 函数名称 ： app_safety_sensor_push
 * 描述     ： 传感器任务发布最新帧(覆盖语义)
 * 输入     ： sample - 待发布帧
 * 输出     ： 无
 * 返回     ： 无
 **************************************/
void app_safety_sensor_push(const TraceSample_t *sample);

/*************************************
 * 函数名称 ： app_safety_sensor_pop
 * 描述     ： 控制任务取最新传感器帧
 * 输入     ： sample - 输出帧
 * 输出     ： 无
 * 返回     ： 1=取到帧 0=无数据
 **************************************/
uint8_t app_safety_sensor_pop(TraceSample_t *sample);

/*************************************
 * 函数名称 ： app_safety_cmd_push
 * 描述     ： 控制任务提交电机命令(覆盖语义, 只保留最新)
 * 输入     ： cmd - 命令
 * 输出     ： 无
 * 返回     ： 无
 **************************************/
void app_safety_cmd_push(const MotorCmd_t *cmd);

/*************************************
 * 函数名称 ： app_safety_cmd_pop
 * 描述     ： 电机任务取最新命令(带超时检测)
 * 输入     ： cmd - 输出命令
 * 输出     ： 无
 * 返回     ： 1=有命令且未超时 0=无命令/超30ms(停车)
 **************************************/
uint8_t app_safety_cmd_pop(MotorCmd_t *cmd);

/*************************************
 * 函数名称 ： app_safety_motor_task
 * 描述     ： 电机安全任务(最高业务优先级, 唯一写电机)
 * 输入     ： argument - 未用
 * 输出     ： 无
 * 返回     ： 无
 **************************************/
void app_safety_motor_task(void *argument);

/*************************************
 * 函数名称 ： app_safety_motor_task_create
 * 描述     ： 静态创建电机安全任务(osPriorityRealtime)
 * 输入     ： 无
 * 输出     ： 无
 * 返回     ： 1=成功 0=创建失败(调用方锁存FAULT)
 **************************************/
uint8_t app_safety_motor_task_create(void);

#endif /* APP_SAFETY_H */
