/*******************************************************************************
 * @file      app_types.h
 * @author    Sunbinyuan（EEE2409036@xmu.edu.my）
 * @version   V1.1.0
 * @date      2026-11-13
 * @brief     四电机驱动公共类型定义
 *
 * @history   V1.1.0 删除循迹数据契约, 保留电机公共类型       ---2026-11-13
 *            V1.0.0 首版: 循迹工程公共类型                   ---2026-11-12
 ******************************************************************************/
#ifndef APP_TYPES_H
#define APP_TYPES_H

#include <stdint.h>

typedef enum
{
    MOTOR_ID_LF = 0,    /* 左前, 驱动板1 A路 */
    MOTOR_ID_LR,        /* 左后, 驱动板1 B路 */
    MOTOR_ID_RF,        /* 右前, 驱动板2 A路 */
    MOTOR_ID_RR,        /* 右后, 驱动板2 B路 */
    MOTOR_ID_COUNT
} MotorId_t;

typedef enum
{
    MOTOR_OK = 0,
    MOTOR_ERR_PARAM,        /* 参数非法(编号/占空比越界) */
    MOTOR_ERR_NOT_READY,    /* PWM启动失败或驱动未就绪 */
} MotorErr_t;

#endif /* APP_TYPES_H */
