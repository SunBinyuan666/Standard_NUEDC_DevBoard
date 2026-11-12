/*******************************************************************************
 * @file      app_config.h
 * @author    Sunbinyuan（EEE2409036@xmu.edu.my）
 * @version   V1.1.0
 * @date      2026-11-13
 * @brief     四电机驱动测试集中参数配置
 *
 * @history   V1.1.0 删除循迹参数, 增加四电机测试参数         ---2026-11-13
 *            V1.0.0 首版: 循迹控制参数                       ---2026-11-12
 ******************************************************************************/
#ifndef APP_CONFIG_H
#define APP_CONFIG_H

/* 电机换向保护: 清PWM后等待5ms再恢复输出 */
#define MOTOR_DIR_CHANGE_DELAY_MS       5U

/* 40%占空比避开起动死区; 单次运行2s, 换向间停止0.5s */
#define MOTOR_TEST_DUTY_PERMILLE        400
#define MOTOR_TEST_RUN_MS               2000U
#define MOTOR_TEST_STOP_MS              500U
#define MOTOR_TEST_INITIAL_STOP_MS      1000U

#endif /* APP_CONFIG_H */
