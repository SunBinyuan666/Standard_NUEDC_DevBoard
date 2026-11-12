/*******************************************************************************
 * @file      app_config.h
 * @author    Sunbinyuan（EEE2409036@xmu.edu.my）
 * @version   V1.2.1
 * @date      2026-11-13
 * @brief     四电机四驱差速转向与短距离前后移动测试参数
 *
 * @history   V1.2.1 转向改为四轮同向40%/60%差速             ---2026-11-13
 *            V1.2.0 增加转向参数, 前后移动缩短至1s         ---2026-11-13
 *            V1.1.0 删除循迹参数, 增加四电机测试参数         ---2026-11-13
 *            V1.0.0 首版: 循迹控制参数                       ---2026-11-12
 ******************************************************************************/
#ifndef APP_CONFIG_H
#define APP_CONFIG_H

/* 电机换向保护: 清PWM后等待5ms再恢复输出 */
#define MOTOR_DIR_CHANGE_DELAY_MS       5U

/* 前后移动40%; 转向四轮同向, 内侧40%/外侧60% */
#define MOTOR_TEST_DUTY_PERMILLE        400
#define MOTOR_TEST_INNER_DUTY_PERMILLE  400
#define MOTOR_TEST_OUTER_DUTY_PERMILLE  600
#define MOTOR_TEST_TURN_MS              800U
#define MOTOR_TEST_MOVE_MS              1000U
#define MOTOR_TEST_STOP_MS              500U
#define MOTOR_TEST_INITIAL_STOP_MS      1000U

#endif /* APP_CONFIG_H */
