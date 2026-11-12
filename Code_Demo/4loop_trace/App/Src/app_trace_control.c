/*****************************************************************************
 * @file      app_trace_control.c
 * @author    Sunbinyuan（EEE2409036@xmu.edu.my）
 * @version   V1.0.0
 * @date      2026-11-12
 * @brief     线位置滤波/权重计算/PD差速控制实现
 *
 * @note      权重与误差符号约定(§5.3):
 *           S1=-3(最左) S2=-1 S3=+1 S4=+3(最右)。
 *           黑线在左 → 更多左侧探头压线 → position<0 → error<0
 *           → correction=kp*error<0 → left=base+correction 减小
 *           右侧=base-coraction 增大 → 车辆向左修正, 闭合回路正确。
 *
 *           PD 离散化(§5.3): 控制周期 T=10ms 固定,
 *           derivative=(error-prev_error)/T; 为免浮点, 微分在
 *           整数域实现: kd 项 = kd_x100 * (err-prev) / (T_ms*100)
 *           即 CTRL_KD_X100*(err-prev)/1000 —— 全程 int32 无浮点。
 *           积分项默认关闭: 无速度反馈时积分易饱和无效累漂。
 * @history   V1.0.0 首版                                        ---2026-11-12
 ******************************************************************************/
#include <stddef.h>
#include "cmsis_os2.h"
#include "app_config.h"
#include "app_trace_control.h"
#include "bsp_trace_sensor.h"

/*==========================================================================
 *  滤波器静态状态(仅传感器任务上下文访问, 无并发)
 *========================================================================*/
typedef struct
{
    uint8_t  candidate;         /* 候选值 */
    uint8_t  candidate_count;   /* 连续出现次数 */
    uint8_t  stable;            /* 当前稳定输出 */
} TraceFilter_t;

static TraceFilter_t g_filter;

/*==========================================================================
 *  PD 控制静态状态(仅控制任务上下文访问)
 *========================================================================*/
static int8_t  g_prev_error;             /* 上一周期误差(微分用) */
static int16_t g_last_left_duty;         /* 上一周期左命令(斜坡) */
static int16_t g_last_right_duty;        /* 上一周期右命令(斜坡) */

/*************************************
 * 函数名称 ： app_trace_filter_update
 * 描述     ： 连续N次一致才更新滤波输出
 * 输入     ： raw_mask - 原始掩码
 * 输出     ： out - 传感器帧
 * 返回     ： 1=有更新
 **************************************/
uint8_t app_trace_filter_update(uint8_t raw_mask, TraceSample_t *out)
{
    uint8_t changed;

    if ( out == NULL )
    {
        return 0U;
    }

    raw_mask &= 0x0FU;   /* 只用低4位 */

    if ( raw_mask == g_filter.candidate )
    {
        if ( g_filter.candidate_count < 0xFFU )
        {
            g_filter.candidate_count++;
        }
    }
    else
    {
        g_filter.candidate = raw_mask;
        g_filter.candidate_count = 1U;
    }

    /* 连续 TRACE_FILTER_CONSECUTIVE 次一致 → 采纳为新稳定值 */
    changed = 0U;
    if ( ( g_filter.candidate_count >= TRACE_FILTER_CONSECUTIVE ) &&
         ( g_filter.candidate != g_filter.stable ) )
    {
        g_filter.stable = g_filter.candidate;
        changed = 1U;
    }

    out->mask = g_filter.stable;
    out->sample_tick = osKernelGetTickCount();
    out->is_valid = 1U;
    out->is_line_lost = ( g_filter.stable == 0x00U ) ? 1U : 0U;
    out->is_all_black = ( g_filter.stable == 0x0FU ) ? 1U : 0U;
    return changed;
}

/*************************************
 * 函数名称 ： app_trace_calc_position
 * 描述     ： 权重法线位置
 * 输入     ： mask - 掩码
 * 输出     ： valid - 1=有探头压线
 * 返回     ： -3~+3 位置
 **************************************/
int8_t app_trace_calc_position(uint8_t mask, uint8_t *valid)
{
    int16_t sum = 0;
    int16_t count = 0;

    if ( valid != NULL )
    {
        *valid = 0U;
    }

    /* 每个探头独立判定, 所有多探头组合自动覆盖, 不为每个掩码写分支 */
    if ( ( mask & TRACE_S1_MASK ) != 0U )
    {
        sum += TRACE_WEIGHT_S1; count++;
    }
    if ( ( mask & TRACE_S2_MASK ) != 0U )
    {
        sum += TRACE_WEIGHT_S2; count++;
    }
    if ( ( mask & TRACE_S3_MASK ) != 0U )
    {
        sum += TRACE_WEIGHT_S3; count++;
    }
    if ( ( mask & TRACE_S4_MASK ) != 0U )
    {
        sum += TRACE_WEIGHT_S4; count++;
    }

    if ( ( count == 0 ) || ( valid == NULL ) )
    {
        return 0;   /* 全白无有效位置(丢线交上层处理) */
    }
    if ( count == 4 )
    {
        /* 全黑: 位置无意义(可能十字/终点), 上层按全黑事件处理 */
        if ( valid != NULL )
        {
            *valid = 0U;
        }
        return 0;
    }

    /* 四舍五入: (sum*2+count)/(count*2) 等价 round(sum/count) */
    {
        int16_t pos = ( int16_t )( ( sum * 2 + ( count > 0 ? count : 1 ) ) /
                                   ( count * 2 ) );
        if ( valid != NULL )
        {
            *valid = 1U;
        }
        return ( int8_t )pos;
    }
}

/*************************************
 * 函数名称 ： clamp_i32
 * 描述     ： 有符号饱和限幅(内部函数)
 **************************************/
static int32_t clamp_i32(int32_t v, int32_t lo, int32_t hi)
{
    if ( v < lo ) { return lo; }
    if ( v > hi ) { return hi; }
    return v;
}

/*************************************
 * 函数名称 ： ramp_i32
 * 描述     ： 斜坡逼近目标值(内部函数), 限制每周期变化量
 **************************************/
static int32_t ramp_i32(int32_t target, int32_t current, int32_t max_step)
{
    if ( target > current + max_step ) { return current + max_step; }
    if ( target < current - max_step ) { return current - max_step; }
    return target;
}

/*************************************
 * 函数名称 ： app_trace_control_step
 * 描述     ： 位置PD→左右差速→限幅斜坡→四电机命令
 * 输入     ： sample/state
 * 输出     ： cmd
 * 返回     ： 无
 * 注意     ： 丢线30ms内保留最后方向低速补偿, 全黑按直行短时处理,
 *            其余非RUNNING状态输出全零 —— 这些策略由 vehicle 状态机
 *            的 state 参数与 sample 标志共同表达, 本函数只管单步计算
 **************************************/
void app_trace_control_step(const TraceSample_t *sample,
                            VehicleState_t state, MotorCmd_t *cmd)
{
    int32_t error, deriv, correction;
    int32_t left_target, right_target, left_cmd, right_cmd;
    uint8_t valid = 0U;
    int8_t  position = 0;

    if ( ( cmd == NULL ) || ( sample == NULL ) )
    {
        return;
    }

    cmd->timestamp = osKernelGetTickCount();

    /* 非 RUNNING 一律输出零(含换向安全: 电机任务侧还有斜坡保护) */
    if ( state != VEHICLE_RUNNING )
    {
        cmd->duty_permille[MOTOR_ID_LF] = 0;
        cmd->duty_permille[MOTOR_ID_LR] = 0;
        cmd->duty_permille[MOTOR_ID_RF] = 0;
        cmd->duty_permille[MOTOR_ID_RR] = 0;
        g_prev_error = 0;
        g_last_left_duty = 0;
        g_last_right_duty = 0;
        return;
    }

    /* 丢线: 30ms 内保留最后修正方向低速补偿(方向用上一误差符号) */
    if ( sample->is_line_lost != 0U )
    {
        int32_t half = CTRL_CORRECTION_LIMIT_PERMILLE / 2;
        int32_t lost_corr = ( g_prev_error < 0 ) ? -half
                          : ( g_prev_error > 0 ) ? half : 0;
        left_target = LINE_LOST_HOLD_DUTY + lost_corr;
        right_target = LINE_LOST_HOLD_DUTY - lost_corr;
        /* 微分历史保持, 重新捕获线时不产生虚假大微分 */
        g_prev_error = 0;
    }
    else if ( sample->is_all_black != 0U )
    {
        /* 全黑短时按直行(十字线跨越), 超时由状态机停车 */
        left_target = CTRL_BASE_DUTY_PERMILLE;
        right_target = CTRL_BASE_DUTY_PERMILLE;
        g_prev_error = 0;
    }
    else
    {
        /* 正常循迹: 位置PD */
        position = app_trace_calc_position(sample->mask, &valid);
        if ( valid == 0U )
        {
            /* 理论不可达(mask非0非F必有位置), 防御性按直行 */
            left_target = CTRL_BASE_DUTY_PERMILLE;
            right_target = CTRL_BASE_DUTY_PERMILLE;
        }
        else
        {
            error = position;

            /* 微分项整数域: kd_x100*(err-prev)/1000, 限幅防噪声 */
            deriv = clamp_i32( error - g_prev_error,
                               -CTRL_D_DERIV_LIMIT, CTRL_D_DERIV_LIMIT );
            g_prev_error = ( int8_t )error;

            /* correction = kp*error + kd*deriv, kp/kd 均放大100倍存整型 */
            correction = ( CTRL_KP_X100 * error + CTRL_KD_X100 * deriv ) / 100;
            correction = clamp_i32( correction,
                                    -CTRL_CORRECTION_LIMIT_PERMILLE,
                                    CTRL_CORRECTION_LIMIT_PERMILLE );

            /* 符号约定: 线左(error<0)→correction<0→left减 right增 → 左修 */
            left_target = CTRL_BASE_DUTY_PERMILLE + correction;
            right_target = CTRL_BASE_DUTY_PERMILLE - correction;
        }
    }

    /* 分别限幅(先限幅后输出, 不允许溢出; 最低0 不给反向) */
    left_target = clamp_i32( left_target,
                             CTRL_MIN_DUTY_PERMILLE, CTRL_MAX_DUTY_PERMILLE );
    right_target = clamp_i32( right_target,
                              CTRL_MIN_DUTY_PERMILLE, CTRL_MAX_DUTY_PERMILLE );

    /* 斜坡: 本周期命令与上周期差值受限, 防换向/突变大电流 */
    left_cmd = ramp_i32( left_target, g_last_left_duty,
                         MOTOR_RAMP_STEP_PERMILLE * TRACE_CONTROL_PERIOD_MS
                         / MOTOR_SAFETY_PERIOD_MS );
    right_cmd = ramp_i32( right_target, g_last_right_duty,
                          MOTOR_RAMP_STEP_PERMILLE * TRACE_CONTROL_PERIOD_MS
                          / MOTOR_SAFETY_PERIOD_MS );
    g_last_left_duty = ( int16_t )left_cmd;
    g_last_right_duty = ( int16_t )right_cmd;

    /* 差速映射: 左前/左后同命令, 右前/右后同命令(四路保留独立字段) */
    cmd->duty_permille[MOTOR_ID_LF] = ( int16_t )left_cmd;
    cmd->duty_permille[MOTOR_ID_LR] = ( int16_t )left_cmd;
    cmd->duty_permille[MOTOR_ID_RF] = ( int16_t )right_cmd;
    cmd->duty_permille[MOTOR_ID_RR] = ( int16_t )right_cmd;
}
