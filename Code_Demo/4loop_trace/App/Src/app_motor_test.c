/*******************************************************************************
 * @file      app_motor_test.c
 * @author    Sunbinyuan（EEE2409036@xmu.edu.my）
 * @version   V1.2.1
 * @date      2026-11-13
 * @brief     四轮同向差速转向, 再进行短距离前进和后退测试
 *
 * @note      上电等待1s; 左转0.8s、停0.5s、右转0.8s、停0.5s;
 *           前进1s、停0.5s、后退1s, 只执行一次。
 *           转向时四轮均正转, 内侧40%/外侧60%, 不让一侧反转。
 *           流程结束后四路PWM清零且两个STBY拉低, 不自动重复。
 *
 * @history   V1.2.1 转向改为四轮同向差速, 取消一侧反转     ---2026-11-13
 *            V1.2.0 改为短距离转向与前后移动测试             ---2026-11-13
 *            V1.0.0 首版: 四路独立与同步非阻塞测试状态机     ---2026-11-13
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
#define DUTY_INNER     (MOTOR_TEST_INNER_DUTY_PERMILLE)
#define DUTY_OUTER     (MOTOR_TEST_OUTER_DUTY_PERMILLE)
#define MOVE_MS        (MOTOR_TEST_MOVE_MS)
#define TURN_MS        (MOTOR_TEST_TURN_MS)
#define STOP_MS        (MOTOR_TEST_STOP_MS)

static const MotorTestStep_t s_steps[] =
{
    {{0, 0, 0, 0}, MOTOR_TEST_INITIAL_STOP_MS, 0U, "SAFE WAIT"},
    /* 四驱左转: 四轮均正转, 左轮40%, 右轮60% */
    {{DUTY_INNER, DUTY_INNER, DUTY_OUTER, DUTY_OUTER},
     TURN_MS, 1U, "4WD TURN LEFT"},
    {{0, 0, 0, 0}, STOP_MS, 1U, "STOP"},
    /* 四驱右转: 四轮均正转, 左轮60%, 右轮40% */
    {{DUTY_OUTER, DUTY_OUTER, DUTY_INNER, DUTY_INNER},
     TURN_MS, 1U, "4WD TURN RIGHT"},
    {{0, 0, 0, 0}, STOP_MS, 1U, "STOP"},
    {{DUTY_FWD, DUTY_FWD, DUTY_FWD, DUTY_FWD},
     MOVE_MS, 1U, "SHORT FORWARD"},
    {{0, 0, 0, 0}, STOP_MS, 1U, "STOP"},
    {{DUTY_REV, DUTY_REV, DUTY_REV, DUTY_REV},
     MOVE_MS, 1U, "SHORT REVERSE"},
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
    printf("\r\n4WD DIFFERENTIAL TURN TEST, inner=40%% outer=60%%\r\n");
    printf("LEFT 0.8s, RIGHT 0.8s, FORWARD 1s, REVERSE 1s, once\r\n");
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
