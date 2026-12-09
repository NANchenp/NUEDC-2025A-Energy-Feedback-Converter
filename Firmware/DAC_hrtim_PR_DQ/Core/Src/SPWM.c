#include "stm32g4xx_hal.h"
#include "SPWM.h"

#ifndef __FPU_PRESENT
#define __FPU_PRESENT 1U
#endif
#include "arm_math.h"
#include "arm_const_structs.h"

/* 当前输出频率下单个基波周期对应的中断点数: g_cycle_points = 20000 / f_out */
int   g_cycle_points = BASE_CYCLE_POINTS;

float g_spwm_lut_50hz[1500];
float g_spwm_lut_var[SPWM_LUT_MAX_LEN];
float g_volt_ref_lut[BASE_CYCLE_POINTS];
float g_curr_ref_lut[BASE_CYCLE_POINTS];

void SPWM_InitCarrierTable50Hz(float amplitude, float points)
{
    int idx = 0;
    float step_rad = (2.0f * PI) / points;

    for (idx = 0; idx < (int)points; idx++)
    {
        g_spwm_lut_50hz[idx] = amplitude * arm_sin_f32(step_rad * (float)idx);
    }
}

void SPWM_InitCarrierTableVar(float amplitude, float points)
{
    int idx = 0;
    float step_rad = (2.0f * PI) / points;

    for (idx = 0; idx < (int)points; idx++)
    {
        g_spwm_lut_var[idx] = amplitude * arm_sin_f32(step_rad * (float)idx);
    }
}

/**
 * @brief 生成额定 32V 线电压参考正弦表 (400 点/周期)
 */
void SPWM_InitVoltageRefTable(void)
{
    int idx = 0;
    float step_rad = (2.0f * PI) / (float)BASE_CYCLE_POINTS;

    for (idx = 0; idx < BASE_CYCLE_POINTS; idx++)
    {
        g_volt_ref_lut[idx] = 32.0f * arm_sin_f32(step_rad * (float)idx);
    }
}

/**
 * @brief 生成变流器 2 (能量回馈侧) 额定基准正弦电流查找表 (400 点/周期)
 */
void SPWM_InitCurrentRefTable(void)
{
    int idx = 0;
    float step_rad = (2.0f * PI) / (float)BASE_CYCLE_POINTS;

    for (idx = 0; idx < BASE_CYCLE_POINTS; idx++)
    {
        g_curr_ref_lut[idx] = 2.0f * arm_sin_f32(step_rad * (float)idx);
    }
}
