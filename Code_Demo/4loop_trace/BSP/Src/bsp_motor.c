/*****************************************************************************
 * @file      bsp_motor.c
 * @author    Sunbinyuan（EEE2409036@xmu.edu.my）
 * @version   V1.1.0
 * @date      2026-11-13
 * @brief     两块 TB6612FNG 四路电机方向/PWM/安全使能驱动实现
 *           唯一允许直接写 PWM/方向脚/STBY 的模块
 *
 * @hardware  STM32F103VET6 @72MHz
 *           TIM3 时钟=APB1定时器时钟=72MHz, PSC=0, ARR=3599
 *           PWM频率 = 72e6/((0+1)*(3599+1)) = 20kHz (人耳听不见, 高于电机
 *           机电时间常数对应频率, 电流纹波小)
 *           占空比千分比 duty_permille 与 CCR 换算:
 *           CCR = (ARR+1) * duty_permille / 1000, 1000‰ → CCR=3600
 *
 *           引脚映射表(与设计要求 §3.1~§3.3 逐线一致):
 *           ┌──────┬────────────┬────────┬──────┬─────────┬────────┐
 *           │ 电机 │ TB6612通道 │ PWM脚  │ 通道 │ 方向脚  │ 排针   │
 *           ├──────┼────────────┼────────┼──────┼─────────┼────────┤
 *           │ LF   │ 板1 A PWMA │ PA6    │ CH1  │ PE2/PE3 │ H2.30  │
 *           │ LR   │ 板1 B PWMB │ PA7    │ CH2  │ PE4/PE5 │ H2.29  │
 *           │ RF   │ 板2 A PWMA │ PB0    │ CH3  │ PE7/PE8 │ H2.34  │
 *           │ RR   │ 板2 B PWMB │ PB1    │ CH4  │ PE9/PE10│ H2.33  │
 *           │ STBY1│ 板1 使能    │ PE11   │  -   │  高有效 │ H2.39  │
 *           │ STBY2│ 板2 使能    │ PE12   │  -   │  高有效 │ H2.42  │
 *           └──────┴────────────┴────────┴──────┴─────────┴────────┘
 *
 * @note      TB6612FNG 真值表: IN1=0,IN2=0 → 滑行停止(coast);
 *           IN1=1,IN2=0 → 正转; IN1=0,IN2=1 → 反转。
 *           普通停止采用滑行(coast), 紧急停止用 CCR=0+STBY低。
 * @history   V1.1.0 测试版: PWM启动增加失败关断与错误返回   ---2026-11-13
 *            V1.0.0 首版: 四路独立输出+换向时序保护         ---2026-11-12
 ******************************************************************************/
#include <stddef.h>
#include "stm32f1xx_hal.h"
#include "tim.h"
#include "main.h"
#include "app_config.h"
#include "bsp_motor.h"

/*==========================================================================
 *  电机通道配置表
 *  polarity: 每电机独立方向极性配置, 兼容左右镜像安装（§5.4 第2条）。
 *  实车测试后若某轮正命令后退, 只改本表 reversed 字段, 不动接线
 *  不动业务代码（TB6612FNG 工程实测教训）。
 *========================================================================*/
typedef struct
{
    TIM_TypeDef   *timer;       /* TIM3 (四通道同一计数器) */
    uint32_t       channel;     /* HAL 通道号 */
    GPIO_TypeDef  *in1_port;    /* IN1 方向脚端口 */
    uint16_t       in1_pin;     /* IN1 引脚 */
    GPIO_TypeDef  *in2_port;    /* IN2 方向脚端口 */
    uint16_t       in2_pin;     /* IN2 引脚 */
    uint8_t        reversed;    /* 1=该电机方向脚逻辑取反(极性校准) */
    int8_t         last_dir;    /* 上次输出方向: +1正/0停/-1负, 换向保护用 */
} MotorChan_t;

/* 全部通道挂 TIM3; 方向脚低电平有效输出由 reversed 决定极性映射 */
static MotorChan_t g_motor_chan[MOTOR_ID_COUNT] =
{
    /* LF 左前: PA6 CH1, AIN1=PE2, AIN2=PE3 */
    { TIM3, TIM_CHANNEL_1, GPIOE, GPIO_PIN_2, GPIOE, GPIO_PIN_3, 0U, 0 },
    /* LR 左后: PA7 CH2, BIN1=PE4, BIN2=PE5 */
    { TIM3, TIM_CHANNEL_2, GPIOE, GPIO_PIN_4, GPIOE, GPIO_PIN_5, 0U, 0 },
    /* RF 右前: PB0 CH3, AIN1=PE7, AIN2=PE8 */
    { TIM3, TIM_CHANNEL_3, GPIOE, GPIO_PIN_7, GPIOE, GPIO_PIN_8, 0U, 0 },
    /* RR 右后: PB1 CH4, BIN1=PE9, BIN2=PE10 */
    { TIM3, TIM_CHANNEL_4, GPIOE, GPIO_PIN_9, GPIOE, GPIO_PIN_10, 0U, 0 },
};

/*==========================================================================
 *  PWM 计时器句柄: tim.c 生成的全局句柄, 用于 HAL 调用
 *========================================================================*/
extern TIM_HandleTypeDef htim3;

/*************************************
 * 函数名称 ： bsp_motor_init
 * 描述     ： 启动 TIM3 四路 PWM(CCR已由CubeMX清零), 确认STBY为低
 * 输入     ： 无
 * 输出     ： 无
 * 返回     ： MOTOR_OK成功 / MOTOR_ERR_NOT_READY任一PWM启动失败
 **************************************/
MotorErr_t bsp_motor_init(void)
{
    /* CCR=0时启动四通道; 任一失败立即关断全部输出并报告未就绪 */
    if (HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_1) != HAL_OK)
    {
        bsp_motor_emergency_stop();
        return MOTOR_ERR_NOT_READY;
    }
    if (HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_2) != HAL_OK)
    {
        bsp_motor_emergency_stop();
        return MOTOR_ERR_NOT_READY;
    }
    if (HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_3) != HAL_OK)
    {
        bsp_motor_emergency_stop();
        return MOTOR_ERR_NOT_READY;
    }
    if (HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_4) != HAL_OK)
    {
        bsp_motor_emergency_stop();
        return MOTOR_ERR_NOT_READY;
    }
    return MOTOR_OK;
}

/*************************************
 * 函数名称 ： motor_apply_pwm
 * 描述     ： 把千分比占空比写入指定通道 CCR (内部函数)
 * 输入     ： chan - 通道配置; abs_permille - 0~1000 绝对占空比
 * 输出     ： 无
 * 返回     ： 无
 * 注意     ： CCR = (ARR+1)*permille/1000, ARR=3599 → 满占空比=3600
 **************************************/
static void motor_apply_pwm(const MotorChan_t *chan, uint16_t abs_permille)
{
    /* 3599+1=3600; 3600*permille/1000 = 3.6*permille, 先乘后除保精度 */
    uint32_t ccr = ( ( htim3.Init.Period + 1U ) * abs_permille ) / 1000U;
    __HAL_TIM_SET_COMPARE(&htim3, chan->channel, ( uint32_t )ccr);
}

/*************************************
 * 函数名称 ： motor_apply_direction
 * 描述     ： 按极性配置写 IN1/IN2 方向脚 (内部函数, 调用前 PWM 必须为0)
 * 输入     ： chan - 通道配置; dir - +1前进/0滑行/-1后退(极性映射后)
 * 输出     ： 无
 * 返回     ： 无
 **************************************/
static void motor_apply_direction(const MotorChan_t *chan, int8_t dir)
{
    uint8_t fwd1;   /* IN1 电平 */
    uint8_t fwd2;   /* IN2 电平 */

    if ( dir > 0 )
    {
        fwd1 = 1U; fwd2 = 0U;   /* 正转: IN1=1 IN2=0 */
    }
    else if ( dir < 0 )
    {
        fwd1 = 0U; fwd2 = 1U;   /* 反转: IN1=0 IN2=1 */
    }
    else
    {
        fwd1 = 0U; fwd2 = 0U;   /* 滑行: IN1=0 IN2=0 */
    }

    /* 镜像安装的电机整体取反方向脚逻辑, PWM 幅值不变 */
    if ( chan->reversed != 0U )
    {
        uint8_t tmp = fwd1; fwd1 = fwd2; fwd2 = tmp;
    }

    /* GPIO_PIN_SET/RESET 显式写出, 避免布尔到枚举的隐式转换 */
    HAL_GPIO_WritePin(chan->in1_port, chan->in1_pin,
                      ( fwd1 != 0U ) ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(chan->in2_port, chan->in2_pin,
                      ( fwd2 != 0U ) ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

/*************************************
 * 函数名称 ： bsp_motor_set
 * 描述     ： 单电机有符号占空比输出(限幅+换向保护时序)
 * 输入     ： motor_id - 电机编号; duty_permille - -1000~+1000
 * 输出     ： 无
 * 返回     ： MOTOR_OK / MOTOR_ERR_PARAM
 * 注意     ： 仅 app_motor_test 调用。
 *            换向时序(§5.4 第4条): 先 PWM→0, 再改方向脚, 短延时后恢复。
 *            延时用忙等(MOTOR_DIR_CHANGE_DELAY_MS=5ms, CM3@72MHz
 *            空转循环近似), 换向期间任务独占电机输出, 不会与其他
 *            通道互相阻塞 —— 该时序保证 H 桥绝不在带载下换向。
 **************************************/
MotorErr_t bsp_motor_set(MotorId_t motor_id, int16_t duty_permille)
{
    MotorChan_t *chan;
    int16_t  dir;
    uint16_t abs_permille;
    volatile uint32_t delay_cnt;

    if ( ( motor_id >= MOTOR_ID_COUNT ) ||
         ( duty_permille > 1000 ) || ( duty_permille < -1000 ) )
    {
        return MOTOR_ERR_PARAM;
    }

    chan = &g_motor_chan[motor_id];

    /* 目标方向与绝对占空比 */
    if ( duty_permille > 0 )
    {
        dir = 1;
        abs_permille = ( uint16_t )duty_permille;
    }
    else if ( duty_permille < 0 )
    {
        dir = -1;
        abs_permille = ( uint16_t )( -duty_permille );
    }
    else
    {
        dir = 0;
        abs_permille = 0U;
    }

    /* 换向保护: 方向符号变化(含停→转)时, 先清 PWM 再动方向脚 */
    if ( dir != chan->last_dir )
    {
        motor_apply_pwm(chan, 0U);
        motor_apply_direction(chan, dir);
        /* 死区延时: 5ms @72MHz, 每循环约5拍(加载/比较/跳转), 72000/5*5 次 */
        uint32_t loops = 72000U * MOTOR_DIR_CHANGE_DELAY_MS / 5U;
        for ( delay_cnt = 0U; delay_cnt < loops; delay_cnt++ )
        {
            __NOP();
        }
    }

    motor_apply_pwm(chan, abs_permille);
    chan->last_dir = dir;
    return MOTOR_OK;
}

/*************************************
 * 函数名称 ： bsp_motor_set_stby
 * 描述     ： 两块驱动板 STBY 总使能控制
 * 输入     ： enable - 1=使能 0=待机
 * 输出     ： 无
 * 返回     ： 无
 **************************************/
void bsp_motor_set_stby(uint8_t enable)
{
    /* STBY 高有效; 低=待机(输出高阻), 是断 PWM 之外的第二道关断 */
    HAL_GPIO_WritePin(GPIOE, GPIO_PIN_11,
                      ( enable != 0U ) ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(GPIOE, GPIO_PIN_12,
                      ( enable != 0U ) ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

/*************************************
 * 函数名称 ： bsp_motor_emergency_stop
 * 描述     ： 紧急停止: 四路 CCR 清零 + 双 STBY 拉低
 * 输入     ： 无
 * 输出     ： 无
 * 返回     ： 无
 * 注意     ： 纯寄存器操作, 可在 HardFault/栈溢出钩子等残废上下文调用;
 *            不依赖 RTOS 与 HAL 高层状态
 **************************************/
void bsp_motor_emergency_stop(void)
{
    /* 直接写 CCR 寄存器, 绕过 HAL 状态机(故障上下文 HAL 可能已不可靠) */
    TIM3->CCR1 = 0U;
    TIM3->CCR2 = 0U;
    TIM3->CCR3 = 0U;
    TIM3->CCR4 = 0U;
    /* 方向脚全部拉低(滑行), STBY 双板待机 */
    GPIOE->BSRR = ( uint32_t )GPIO_PIN_2 | ( uint32_t )GPIO_PIN_3 |
                  ( uint32_t )GPIO_PIN_4 | ( uint32_t )GPIO_PIN_5 |
                  ( uint32_t )GPIO_PIN_7 | ( uint32_t )GPIO_PIN_8 |
                  ( uint32_t )GPIO_PIN_9 | ( uint32_t )GPIO_PIN_10;
    GPIOE->BRR = ( uint32_t )GPIO_PIN_11 | ( uint32_t )GPIO_PIN_12;
    /* 同步内部方向缓存, 防止恢复时误判"未换向" */
    g_motor_chan[0].last_dir = 0;
    g_motor_chan[1].last_dir = 0;
    g_motor_chan[2].last_dir = 0;
    g_motor_chan[3].last_dir = 0;
}
