/*******************************************************************************
 * @file      app_motor_test.h
 * @author    Sunbinyuan（EEE2409036@xmu.edu.my）
 * @version   V1.0.0
 * @date      2026-11-13
 * @brief     四电机单次正反转功能测试状态机接口
 *
 * @history   V1.0.0 首版: 定义四电机测试流程接口             ---2026-11-13
 ******************************************************************************/
#ifndef APP_MOTOR_TEST_H
#define APP_MOTOR_TEST_H

#include <stdint.h>

void app_motor_test_init(uint32_t now_ms);
void app_motor_test_process(uint32_t now_ms);

#endif /* APP_MOTOR_TEST_H */
