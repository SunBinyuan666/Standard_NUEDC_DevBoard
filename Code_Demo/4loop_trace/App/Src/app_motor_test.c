/*******************************************************************************
 * @file      app_motor_test.c
 * @author    Sunbinyuan（EEE2409036@xmu.edu.my）
 * @version   V1.0.0
 * @date      2026-11-13
 * @brief     依次测试四个电机独立正反转, 再测试四轮同步正反转
 *
 * @note      测试前必须架空四个车轮。上电等待1s, 每个动作运行2s,
 *           换向之间停止0.5s, 全流程25.5s且只执行一次。
 *           测试占空比40%, 避开有刷电机低占空比起动死区。
 *           流程结束后四路PWM清零且两个STBY拉低, 不自动重复。
 *
 * @history   V1.0.0 首版: 四路独立与同步非阻塞测试状态机     ---2026-11-13
 ******************************************************************************/
#include <stdio.h>
#include "app_motor_test.h"
#include "app_config.h"
#include "bsp_motor.h"

/* 测试步骤表: 每步直接给出四个电机的有符号千分比占空比 */
typedef struct
{
    int16_t      duty[MOTOR_ID_COUNT]; /* LF/LR/RF/RR */
    uint32_t     duration_ms;          /* 本步骤持续时间 */
    uint8_t      driver_enabled;       /* 0=PWM清零且STBY拉低 */
    const char  *name;                 /* 串口步骤名 */
} MotorTestStep_t;

#define DUTY_FWD       (MOTOR_TEST_DUTY_PERMILLE)
#define DUTY_REV       (-MOTOR_TEST_DUTY_PERMILLE)
#define RUN_MS         (MOTOR_TEST_RUN_MS)
#define STOP_MS        (MOTOR_TEST_STOP_MS)

static const MotorTestStep_t s_steps[] =
{
    {{0, 0, 0, 0}, MOTOR_TEST_INITIAL_STOP_MS, 0U, "SAFE WAIT"},
    {{DUTY_FWD, 0, 0, 0}, RUN_MS, 1U, "LF FORWARD"},
    {{0, 0, 0, 0}, STOP_MS, 1U, "LF STOP"},
    {{DUTY_REV, 0, 0, 0}, RUN_MS, 1U, "LF REVERSE"},
    {{0, 0, 0, 0}, STOP_MS, 1U, "LF STOP"},
    {{0, DUTY_FWD, 0, 0}, RUN_MS, 1U, "LR FORWARD"},
    {{0, 0, 0, 0}, STOP_MS, 1U, "LR STOP"},
    {{0, DUTY_REV, 0, 0}, RUN_MS, 1U, "LR REVERSE"},
    {{0, 0, 0, 0}, STOP_MS, 1U, "LR STOP"},
    {{0, 0, DUTY_FWD, 0}, RUN_MS, 1U, "RF FORWARD"},
    {{0, 0, 0, 0}, STOP_MS, 1U, "RF STOP"},
    {{0, 0, DUTY_REV, 0}, RUN_MS, 1U, "RF REVERSE"},
    {{0, 0, 0, 0}, STOP_MS, 1U, "RF STOP"},
    {{0, 0, 0, DUTY_FWD}, RUN_MS, 1U, "RR FORWARD"},
    {{0, 0, 0, 0}, STOP_MS, 1U, "RR STOP"},
    {{0, 0, 0, DUTY_REV}, RUN_MS, 1U, "RR REVERSE"},
    {{0, 0, 0, 0}, STOP_MS, 1U, "RR STOP"},
    {{DUTY_FWD, DUTY_FWD, DUTY_FWD, DUTY_FWD},
     RUN_MS, 1U, "ALL FORWARD"},
    {{0, 0, 0, 0}, STOP_MS, 1U, "ALL STOP"},
    {{DUTY_REV, DUTY_REV, DUTY_REV, DUTY_REV},
     RUN_MS, 1U, "ALL REVERSE"},
    {{0, 0, 0, 0}, 0U, 0U, "TEST DONE"},
};

#define TEST_STEP_COUNT \
    ((uint8_t)(sizeof(s_steps) / sizeof(s_steps[0])))

static uint8_t  s_step_index;
static uint32_t s_step_start_ms;
static uint8_t  s_finished;

/*************************************
 * 函数名称 ： motor_test_enter_step
 * 描述     ： 应用一个测试步骤, 所有电机输出只经过bsp_motor驱动
 * 输入     ： step_index - 步骤表索引
 * 输出     ： 无
 * 返回     ： 无
 **************************************/
static void motor_test_enter_step(uint8_t step_index)
{
    const MotorTestStep_t *step = &s_steps[step_index];
    uint8_t i;

    if (step->driver_enabled == 0U)
    {
        bsp_motor_emergency_stop();
    }
    else
    {
        bsp_motor_set_stby(1U);
        for (i = 0U; i < (uint8_t)MOTOR_ID_COUNT; i++)
        {
            if (bsp_motor_set((MotorId_t)i, step->duty[i]) != MOTOR_OK)
            {
                bsp_motor_emergency_stop();
                s_finished = 1U;
                printf("[MOTOR] ERROR: invalid command, outputs disabled\r\n");
                return;
            }
        }
    }

    printf("[MOTOR] %s: LF=%d LR=%d RF=%d RR=%d\r\n",
           step->name,
           step->duty[MOTOR_ID_LF], step->duty[MOTOR_ID_LR],
           step->duty[MOTOR_ID_RF], step->duty[MOTOR_ID_RR]);

    if (step_index == (TEST_STEP_COUNT - 1U))
    {
        s_finished = 1U;
    }
}

/*************************************
 * 函数名称 ： app_motor_test_init
 * 描述     ： 初始化单次测试状态机并建立1s安全等待段
 * 输入     ： now_ms - 当前HAL毫秒时间戳
 * 输出     ： 无
 * 返回     ： 无
 **************************************/
void app_motor_test_init(uint32_t now_ms)
{
    s_step_index = 0U;
    s_step_start_ms = now_ms;
    s_finished = 0U;
    printf("\r\n4-MOTOR DRIVER TEST, duty=40%%, wheels must be lifted\r\n");
    printf("Sequence: LF/LR/RF/RR FWD-REV, then ALL FWD-REV, once\r\n");
    motor_test_enter_step(s_step_index);
}

/*************************************
 * 函数名称 ： app_motor_test_process
 * 描述     ： 按HAL时间戳非阻塞推进测试, 时间差支持计数器回绕
 * 输入     ： now_ms - 当前HAL毫秒时间戳
 * 输出     ： 无
 * 返回     ： 无
 **************************************/
void app_motor_test_process(uint32_t now_ms)
{
    const MotorTestStep_t *step;

    if (s_finished != 0U)
    {
        return;
    }

    step = &s_steps[s_step_index];
    if ((uint32_t)(now_ms - s_step_start_ms) < step->duration_ms)
    {
        return;
    }

    s_step_index++;
    if (s_step_index >= TEST_STEP_COUNT)
    {
        bsp_motor_emergency_stop();
        s_finished = 1U;
        return;
    }

    s_step_start_ms = now_ms;
    motor_test_enter_step(s_step_index);
}
