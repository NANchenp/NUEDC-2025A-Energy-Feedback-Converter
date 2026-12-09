/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : 2025 全国大学生电子设计竞赛 A 题 - 能量回馈的变流器负载试验装置
  *                   主控程序 (变流器 1: DC-AC 三相逆变 + 变流器 2: AC-DC 能量回馈整流)
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2025 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "adc.h"
#include "cordic.h"
#include "dma.h"
#include "hrtim.h"
#include "i2c.h"
#include "tim.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <math.h>
#ifndef __FPU_PRESENT
#define __FPU_PRESENT 1U
#endif
#include "arm_math.h"
#include "arm_const_structs.h"

#include "OLED.h"
#include "OLED_Data.h"
#include "My_Cordic.h"
#include "SPWM.h"
#include "Key.h"
#include "PID.h"
#include "PR.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/**
 * @brief 两级变流器实时采样值与周期有效值 (RMS) 数据结构体
 */
typedef struct
{
    /* 瞬时采样物理量 */
    float u_ab_inst;            /* 交流母线线电压 u_AB 瞬时值 (V) */
    float u_bc_inst;            /* 交流母线线电压 u_BC 瞬时值 (V) */
    float u_a_inst;             /* 经 2/3Trans 折算的 A 相相电压瞬时值 (V) */
    float u_c_inst;             /* 经 2/3Trans 折算的 C 相相电压瞬时值 (V) */
    float i_conv1_a_inst;       /* 变流器 1 输出 A 相线电流瞬时值 (A) */
    float i_conv2_a_inst;       /* 变流器 2 回馈 A 相线电流瞬时值 (A) */
    float i_conv2_c_inst;       /* 变流器 2 回馈 C 相线电流瞬时值 (A) */

    /* 周期均方累加器 (400 点/周期) */
    float u_ab_sq_sum;
    float u_bc_sq_sum;
    float i_conv1_a_sq_sum;

    /* 周期均方根有效值 (对应赛题交流有效值定义 U1, I1) */
    float u_ab_rms;             /* 变流器 1 输出线电压 U_AB 有效值 (额定 32.0 V) */
    float u_bc_rms;             /* 变流器 1 输出线电压 U_BC 有效值 (额定 32.0 V) */
    float i_conv1_a_rms;        /* 变流器 1 输出线电流 I_1 有效值 (额定 2.0 A) */

    /* 差分线电压标定比例系数 (含闭环分段线性度补偿) */
    float scale_uab;
    float scale_ubc;
} Converter_Sample_t;

/**
 * @brief 双级变流器闭环控制状态与给定参数结构体
 */
typedef struct
{
    uint8_t  pid_enable;        /* 变流器 1 (DC-AC) 线电压有效值闭环使能标志 */
    uint8_t  pr_enable;         /* 变流器 2 (AC-DC) 准 PR 能量回馈电流环使能标志 */
    float    freq_hz;           /* 变流器 1 输出频率 f1 (范围 20Hz ~ 100Hz, 步进 1Hz) */
    float    ref_curr_rms;      /* 变流器 2 回馈电流有效值给定 I_ref (额定 2.0A, 步进 0.1A) */
    float    mod_index_a;       /* 变流器 1 调制度 M_a */
    float    mod_index_c;       /* 变流器 1 调制度 M_c */
    uint16_t rms_sample_cnt;    /* RMS 周期采样计数器 (0 ~ 399) */
    int      phase_idx;         /* 当前正弦调制相位步进索引 (0 ~ g_cycle_points-1) */
} Converter_CtrlState_t;

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* ---------------- 系统控制时序与 PWM 载波常量 ---------------- */
#define CTRL_ISR_FREQ_HZ            20000       /* TIM2 控制中断频率: 20 kHz (Ts = 50 us) */
#define CTRL_SAMPLE_PERIOD_S        0.00005f    /* 控制周期 Ts = 50 us */
#define RMS_WINDOW_SAMPLES          400U        /* 50Hz 额定基波单周期采样点数 (20ms / 50us) */
#define HRTIM_HALF_PERIOD_CNT       32400.0f    /* HRTIM1 20kHz 周期 64800 的半周期中点值 */
#define TIM1_HALF_PERIOD_CNT        2025.0f     /* TIM1 中心对齐 20kHz (ARR=4049) 半周期基准值 */
#define MATH_PI_F                   3.14159265358979f

/* ---------------- 赛题与 Simulink (DC_AC_DC.slx) 额定参数 ---------------- */
#define CONV1_TARGET_VOLT_RMS       32.0f       /* 赛题要求变流器 1 额定输出线电压 U1 = 32.0V */
#define CONV1_FREQ_MIN_HZ           20.0f       /* 赛题要求最低输出频率 20 Hz */
#define CONV1_FREQ_MAX_HZ           100.0f      /* 赛题要求最高输出频率 100 Hz */
#define CONV1_FREQ_NOM_HZ           50.0f       /* 赛题额定工频 50 Hz */
#define DC_BUS_VOLT_NOM             60.0f       /* 直流母线额定电压 Ud = 60V (对应仿真 DC Voltage Source) */

/* ---------------- 电压/电流硬件调理电路标定系数 ---------------- */
#define CALIB_UAB_DEFAULT           35.86487f
#define CALIB_UBC_DEFAULT           31.743783f
#define CALIB_UAB_CLOSED_LOOP       36.06f
#define CALIB_UBC_CLOSED_LOOP       32.291966875f
#define CALIB_UAB_LIGHT_LOAD        36.19948626899f
#define CALIB_UBC_LIGHT_LOAD        32.330165f

#define CALIB_I_CONV1_A_SCALE       14.23324f   /* 变流器 1 A 相电流传感器比例系数 */
#define CALIB_I_CONV1_A_OFFSET      1.30f       /* 变流器 1 A 相电流调理直流偏置 (V) */

#define CALIB_I_CONV2_A_SCALE       4.9462f     /* 变流器 2 A 相回馈电流传感器比例系数 */
#define CALIB_I_CONV2_A_OFFSET      2.49111328f /* 变流器 2 A 相回馈电流调理直流偏置 (V) */
#define CALIB_I_CONV2_C_SCALE       3.54f       /* 变流器 2 C 相回馈电流传感器比例系数 */
#define CALIB_I_CONV2_C_OFFSET      1.6765869f  /* 变流器 2 C 相回馈电流调理直流偏置 (V) */

/* ---------------- 闭环控制器整定参数 ---------------- */
#define CONV1_VOLT_PI_KP            0.02f       /* 变流器 1 电压外环比例系数 */
#define CONV1_VOLT_PI_KI            0.00002f    /* 变流器 1 电压外环积分系数 */
#define CONV1_OPEN_MOD_TRIM_D       0.005f      /* 开环模式下 D 通道幅值微调偏置 */

#define CONV2_PR_KP                 0.09f       /* 变流器 2 准 PR 电流内环比例增益 */
#define CONV2_PR_KR                 50.0f       /* 变流器 2 准 PR 电流内环谐振增益 */
#define CONV2_PR_WC_RAD             6.28f       /* 准 PR 截止带宽 wc = 2*pi*1 rad/s */
#define CONV2_PR_WO_50HZ_RAD        314.15926f  /* 50Hz 额定谐振角频率 wo = 2*pi*50 rad/s */
#define CONV2_CURR_REF_GAIN_K3      1.155f      /* 回馈参考电流幅值校准系数 */
#define CONV2_CURR_REF_GAIN_KI      1.2969149f  /* 回馈电流环给定幅值折算系数 */
#define CONV2_PHASE_C_OFFSET_PTS    267         /* 400 点表中滞后 240° 对应的索引偏移 (400 * 2/3 ≈ 267) */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

static Converter_Sample_t s_sample = {
    .scale_uab = CALIB_UAB_DEFAULT,
    .scale_ubc = CALIB_UBC_DEFAULT
};

static Converter_CtrlState_t s_ctrl = {
    .pid_enable    = 0U,
    .pr_enable     = 0U,
    .freq_hz       = CONV1_FREQ_NOM_HZ,
    .ref_curr_rms  = 2.0f,
    .mod_index_a   = 0.878f,
    .mod_index_c   = 0.800f,
    .rms_sample_cnt = 0U,
    .phase_idx     = 0
};

/* 变流器 2 (能量回馈整流侧) A、C 两相准 PR 电流控制器实例 */
static PR_Controller_t s_pr_curr_a;
static PR_Controller_t s_pr_curr_c;

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */
static void UI_InitOLED(void);
static void UI_RefreshOLED(void);
static void UI_ProcessKeys(void);
static void Sampling_UpdateCalibGain(void);
static void Sampling_AcquireAndCalcRMS(void);
static void Conv1_InverterUpdatePWM(void);
static void Conv2_RectifierFeedbackControl(void);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/**
 * @brief 初始化 OLED 状态显示面板静态标签
 */
static void UI_InitOLED(void)
{
    OLED_Init();
    OLED_ShowString(0, 0,  "UAB :000.00V", OLED_8X16);
    OLED_ShowString(0, 16, "UBC :000.00A", OLED_8X16);
    OLED_ShowString(0, 32, "IA1:000.00A",  OLED_8X16);
    OLED_Update();
}

/**
 * @brief 刷新 OLED 实时运行参数 (有效值、频率、调制度、设定电流与闭环状态位)
 */
static void UI_RefreshOLED(void)
{
    OLED_ShowFloatNum(32, 0,  s_sample.u_ab_rms,      2, 2, OLED_8X16);
    OLED_ShowFloatNum(32, 16, s_sample.u_ab_rms,      2, 2, OLED_8X16);
    OLED_ShowFloatNum(32, 32, s_sample.i_conv1_a_rms, 2, 2, OLED_8X16);

    OLED_ShowNum(107, 0,  s_ctrl.pid_enable,          1, OLED_8X16);
    OLED_ShowNum(117, 0,  s_ctrl.pr_enable,           1, OLED_8X16);
    OLED_ShowNum(97,  16, (uint32_t)g_cycle_points,   4, OLED_8X16);
    OLED_ShowNum(90,  48, (uint32_t)s_ctrl.freq_hz,   3, OLED_8X16);

    OLED_ShowFloatNum(40, 48, s_ctrl.mod_index_a,     1, 3, OLED_8X16);
    OLED_ShowFloatNum(0,  48, s_ctrl.ref_curr_rms,    1, 2, OLED_8X16);

    OLED_Update();
}

/**
 * @brief 处理按键交互：支持 1Hz 步进调频 (20~100Hz)、0.1A 步进调流及双闭环投切
 */
static void UI_ProcessKeys(void)
{
    Key_ID_t key = (Key_ID_t)Key_Scan();

    switch (key)
    {
        case KEY_CURR_INC:
            s_ctrl.ref_curr_rms += 0.1f;
            break;

        case KEY_CURR_DEC:
            s_ctrl.ref_curr_rms -= 0.1f;
            break;

        case KEY_FREQ_INC:
            s_ctrl.freq_hz += 1.0f;
            if (s_ctrl.freq_hz > CONV1_FREQ_MAX_HZ)
            {
                s_ctrl.freq_hz = CONV1_FREQ_MAX_HZ;
            }
            g_cycle_points = CTRL_ISR_FREQ_HZ / (int)s_ctrl.freq_hz;
            break;

        case KEY_FREQ_DEC:
            s_ctrl.freq_hz -= 1.0f;
            if (s_ctrl.freq_hz < CONV1_FREQ_MIN_HZ)
            {
                s_ctrl.freq_hz = CONV1_FREQ_MIN_HZ;
            }
            g_cycle_points = CTRL_ISR_FREQ_HZ / (int)s_ctrl.freq_hz;
            break;

        case KEY_PID_TOGGLE:
            s_ctrl.pid_enable  = (uint8_t)((s_ctrl.pid_enable + 1U) % 2U);
            s_ctrl.mod_index_a = 0.901f;
            break;

        case KEY_MOD_INC:
            s_ctrl.mod_index_a += 0.001f;
            break;

        case KEY_MOD_DEC:
            s_ctrl.mod_index_a -= 0.001f;
            break;

        case KEY_PR_TOGGLE:
            s_ctrl.pr_enable = (uint8_t)((s_ctrl.pr_enable + 1U) % 2U);
            break;

        case KEY_NONE:
        default:
            break;
    }
}

/**
 * @brief 电压采样通道分段线性度增益补偿 (提升 0A~2A 全负载区间负载调整率精度)
 */
static void Sampling_UpdateCalibGain(void)
{
    if (s_ctrl.pid_enable == 1U)
    {
        s_sample.scale_uab = CALIB_UAB_CLOSED_LOOP;
        s_sample.scale_ubc = CALIB_UBC_CLOSED_LOOP;

        if (s_sample.i_conv1_a_rms < 0.9f)
        {
            s_sample.scale_uab = CALIB_UAB_LIGHT_LOAD;
            s_sample.scale_ubc = CALIB_UBC_LIGHT_LOAD;
        }
    }
}

/**
 * @brief 20kHz 采样解算：获取瞬时线电压/相电流、执行 2/3 线相坐标变换及 400 点周期 RMS 计算
 */
static void Sampling_AcquireAndCalcRMS(void)
{
    /* 1. 差分线电压采样还原 */
    s_sample.u_ab_inst = (ADC_GetVolt_UAB_Pos() - ADC_GetVolt_UAB_Neg()) * 0.5f * s_sample.scale_uab;
    s_sample.u_bc_inst = (ADC_GetVolt_UBC_Pos() - ADC_GetVolt_UBC_Neg()) * 0.5f * s_sample.scale_ubc;

    s_sample.u_ab_sq_sum += s_sample.u_ab_inst * s_sample.u_ab_inst;
    s_sample.u_bc_sq_sum += s_sample.u_bc_inst * s_sample.u_bc_inst;

    /* 2. 线电压 -> 相电压变换 (对应 Simulink DC_AC_DC.slx 中的 "2/3Trans" 模块) */
    s_sample.u_a_inst = (2.0f * s_sample.u_ab_inst + s_sample.u_bc_inst) / 3.0f;
    s_sample.u_c_inst = (-1.0f * s_sample.u_ab_inst - 2.0f * s_sample.u_bc_inst) / 3.0f;

    /* 3. 变流器 1 与变流器 2 相电流采样还原 */
    s_sample.i_conv1_a_inst = (ADC_GetVolt_Conv1CurrA() - CALIB_I_CONV1_A_OFFSET) * CALIB_I_CONV1_A_SCALE;
    s_sample.i_conv1_a_sq_sum += s_sample.i_conv1_a_inst * s_sample.i_conv1_a_inst;

    s_sample.i_conv2_a_inst = (ADC_GetVolt_Conv2CurrA() - CALIB_I_CONV2_A_OFFSET) * CALIB_I_CONV2_A_SCALE;
    s_sample.i_conv2_c_inst = (ADC_GetVolt_Conv2CurrC() - CALIB_I_CONV2_C_OFFSET) * CALIB_I_CONV2_C_SCALE;

    /* 4. 每满 400 个采样点 (20ms) 解算一次有效值并更新变流器 1 电压有效值外环 */
    s_ctrl.rms_sample_cnt++;
    if (s_ctrl.rms_sample_cnt >= RMS_WINDOW_SAMPLES)
    {
        s_ctrl.rms_sample_cnt = 0U;

        s_sample.u_ab_rms = sqrtf(s_sample.u_ab_sq_sum / (float)RMS_WINDOW_SAMPLES);
        s_sample.u_bc_rms = sqrtf(s_sample.u_bc_sq_sum / (float)RMS_WINDOW_SAMPLES);
        s_sample.i_conv1_a_rms = sqrtf(s_sample.i_conv1_a_sq_sum / (float)RMS_WINDOW_SAMPLES);

        s_sample.u_ab_sq_sum = 0.0f;
        s_sample.u_bc_sq_sum = 0.0f;
        s_sample.i_conv1_a_sq_sum = 0.0f;

        if (s_ctrl.pid_enable == 1U)
        {
            float step_a = PID_CalcVoltageStep(s_sample.u_ab_rms, CONV1_TARGET_VOLT_RMS,
                                               CONV1_VOLT_PI_KP, CONV1_VOLT_PI_KI);
            float step_c = PID_CalcVoltageStep(s_sample.u_bc_rms, CONV1_TARGET_VOLT_RMS,
                                               CONV1_VOLT_PI_KP, CONV1_VOLT_PI_KI);
            s_ctrl.mod_index_a += step_a;
            s_ctrl.mod_index_c += step_c;
        }
    }
}

/**
 * @brief 变流器 1 (DC-AC 三相逆变侧)：实时计算三相正弦调制波并更新 HRTIM1 比较寄存器
 */
static void Conv1_InverterUpdatePWM(void)
{
    /* 当前采样时刻相位角: theta = 2*pi * f1 * (phase_idx / 20000) = pi * f1 / 10000 * phase_idx */
    float theta = (MATH_PI_F * s_ctrl.freq_hz / 10000.0f) * (float)s_ctrl.phase_idx;

    if (s_ctrl.pid_enable == 1U)
    {
        HRTIM1->sTimerxRegs[HRTIM_TIMERINDEX_TIMER_D].CMP1xR =
            (uint32_t)(HRTIM_HALF_PERIOD_CNT + HRTIM_HALF_PERIOD_CNT * s_ctrl.mod_index_c * arm_sin_f32(theta));
        HRTIM1->sTimerxRegs[HRTIM_TIMERINDEX_TIMER_E].CMP1xR =
            (uint32_t)(HRTIM_HALF_PERIOD_CNT + HRTIM_HALF_PERIOD_CNT * s_ctrl.mod_index_a * arm_sin_f32(theta + 2.0f * MATH_PI_F / 3.0f));
        HRTIM1->sTimerxRegs[HRTIM_TIMERINDEX_TIMER_F].CMP1xR =
            (uint32_t)(HRTIM_HALF_PERIOD_CNT + HRTIM_HALF_PERIOD_CNT * s_ctrl.mod_index_a * arm_sin_f32(theta + 4.0f * MATH_PI_F / 3.0f));
    }
    else
    {
        float mod_d = s_ctrl.mod_index_a + CONV1_OPEN_MOD_TRIM_D;
        HRTIM1->sTimerxRegs[HRTIM_TIMERINDEX_TIMER_D].CMP1xR =
            (uint32_t)(HRTIM_HALF_PERIOD_CNT + HRTIM_HALF_PERIOD_CNT * mod_d * arm_sin_f32(theta));
        HRTIM1->sTimerxRegs[HRTIM_TIMERINDEX_TIMER_E].CMP1xR =
            (uint32_t)(HRTIM_HALF_PERIOD_CNT + HRTIM_HALF_PERIOD_CNT * s_ctrl.mod_index_a * arm_sin_f32(theta + 2.0f * MATH_PI_F / 3.0f));
        HRTIM1->sTimerxRegs[HRTIM_TIMERINDEX_TIMER_F].CMP1xR =
            (uint32_t)(HRTIM_HALF_PERIOD_CNT + HRTIM_HALF_PERIOD_CNT * s_ctrl.mod_index_a * arm_sin_f32(theta + 4.0f * MATH_PI_F / 3.0f));
    }
}

/**
 * @brief 变流器 2 (AC-DC 能量回馈侧)：准 PR 电流内环跟踪 + 相电压前馈调制 (对应仿真 "PR电流内环")
 */
static void Conv2_RectifierFeedbackControl(void)
{
    if (s_ctrl.pr_enable == 1U)
    {
        float curr_amp_scale = CONV2_CURR_REF_GAIN_K3 * 0.5f * s_ctrl.ref_curr_rms * CONV2_CURR_REF_GAIN_KI;
        int   idx_a          = s_ctrl.phase_idx;
        int   idx_c          = (s_ctrl.phase_idx + CONV2_PHASE_C_OFFSET_PTS) % BASE_CYCLE_POINTS;

        /* 1. 生成与变流器 1 同步同相的三相电流基准并计算准 PR 输出 */
        float i_ref_a = g_curr_ref_lut[idx_a] * curr_amp_scale;
        float i_ref_c = g_curr_ref_lut[idx_c] * curr_amp_scale;

        s_pr_curr_a.vi = i_ref_a - s_sample.i_conv2_a_inst;
        PR_Calc(&s_pr_curr_a);

        s_pr_curr_c.vi = i_ref_c - s_sample.i_conv2_c_inst;
        PR_Calc(&s_pr_curr_c);

        /* 2. 相电压前馈与母线电压 Ud (60V) 归一化调制，B 相由三相对称无中线约束导出 */
        float mod_a = (s_sample.u_a_inst - s_pr_curr_a.vo) / DC_BUS_VOLT_NOM;
        float mod_c = (s_sample.u_c_inst - s_pr_curr_c.vo) / DC_BUS_VOLT_NOM;
        float mod_b = -mod_a - mod_c;

        /* 3. 偏移至 [0, 2] 并映射写入 TIM1 三通道比较寄存器 */
        TIM1->CCR1 = (uint32_t)(TIM1_HALF_PERIOD_CNT * (mod_a + 1.0f));
        TIM1->CCR2 = (uint32_t)(TIM1_HALF_PERIOD_CNT * (mod_b + 1.0f));
        TIM1->CCR3 = (uint32_t)(TIM1_HALF_PERIOD_CNT * (mod_c + 1.0f));
    }
}

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */
  HAL_Delay(100);
  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_CORDIC_Init();
  MX_I2C1_Init();
  MX_ADC1_Init();
  MX_TIM3_Init();
  MX_TIM2_Init();
  MX_TIM1_Init();
  MX_ADC2_Init();
  MX_HRTIM1_Init();
  /* USER CODE BEGIN 2 */

  /* 1. 初始化正弦基准表与准 PR 电流控制器 (fs = 20kHz, f0 = 50Hz) */
  SPWM_InitCarrierTable50Hz(HRTIM_HALF_PERIOD_CNT, (float)BASE_CYCLE_POINTS);
  SPWM_InitVoltageRefTable();
  SPWM_InitCurrentRefTable();

  PR_Init(&s_pr_curr_a, CONV2_PR_KP, CONV2_PR_KR, CTRL_SAMPLE_PERIOD_S,
          CONV2_PR_WC_RAD, CONV2_PR_WO_50HZ_RAD);
  PR_Init(&s_pr_curr_c, CONV2_PR_KP, CONV2_PR_KR, CTRL_SAMPLE_PERIOD_S,
          CONV2_PR_WC_RAD, CONV2_PR_WO_50HZ_RAD);

  /* 2. 初始化 OLED 显示屏 */
  UI_InitOLED();

  /* 3. 启动变流器 1 (HRTIM1) 与变流器 2 (TIM1) PWM 输出，并开启 TIM2 20kHz 主控中断 */
  HAL_HRTIM_WaveformCounterStart(&hhrtim1,
                                 HRTIM_TIMERID_TIMER_D | HRTIM_TIMERID_TIMER_E |
                                 HRTIM_TIMERID_TIMER_F | HRTIM_TIMERID_MASTER);
  HAL_HRTIM_WaveformOutputStart(&hhrtim1, HRTIM_OUTPUT_TD1);
  HAL_HRTIM_WaveformOutputStart(&hhrtim1, HRTIM_OUTPUT_TE1);
  HAL_HRTIM_WaveformOutputStart(&hhrtim1, HRTIM_OUTPUT_TF1);

  HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1);
  HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_2);
  HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_3);

  HAL_TIM_Base_Start_IT(&htim2);

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    UI_ProcessKeys();
    Sampling_UpdateCalibGain();
    UI_RefreshOLED();
    HAL_Delay(300);
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1_BOOST);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = RCC_PLLM_DIV4;
  RCC_OscInitStruct.PLL.PLLN = 81;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = RCC_PLLQ_DIV2;
  RCC_OscInitStruct.PLL.PLLR = RCC_PLLR_DIV2;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_4) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

/**
 * @brief 定时器周期溢出中断回调：TIM2 构成 20kHz (Ts = 50us) 确定性闭环控制链路
 */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    if (htim->Instance == TIM2)
    {
        /* 1. 数据采集、2/3 线相坐标变换与周期 RMS 解算 */
        Sampling_AcquireAndCalcRMS();

        /* 2. 变流器 1 (DC-AC) 逆变输出稳压与调频发波 */
        Conv1_InverterUpdatePWM();

        /* 3. 变流器 2 (AC-DC) 准 PR 电流跟踪与能量回馈发波 */
        Conv2_RectifierFeedbackControl();

        /* 4. 推进基波相位索引 */
        s_ctrl.phase_idx++;
        if (s_ctrl.phase_idx >= g_cycle_points)
        {
            s_ctrl.phase_idx = 0;
        }
    }
}

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}

#ifdef  USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
