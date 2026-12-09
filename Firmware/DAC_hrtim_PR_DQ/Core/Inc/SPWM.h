#ifndef __SPWM_H__
#define __SPWM_H__

#ifdef __cplusplus
extern "C" {
#endif

/* 50Hz 额定基波在 20kHz 控制中断下每周期的采样/查表点数 (20000 / 50 = 400) */
#define BASE_CYCLE_POINTS       400
#define SPWM_LUT_MAX_LEN        1600

extern int   g_cycle_points;
extern float g_spwm_lut_50hz[1500];
extern float g_spwm_lut_var[SPWM_LUT_MAX_LEN];
extern float g_volt_ref_lut[BASE_CYCLE_POINTS];
extern float g_curr_ref_lut[BASE_CYCLE_POINTS];

void SPWM_InitCarrierTable50Hz(float amplitude, float points);
void SPWM_InitCarrierTableVar(float amplitude, float points);
void SPWM_InitVoltageRefTable(void);
void SPWM_InitCurrentRefTable(void);

#ifdef __cplusplus
}
#endif

#endif /* __SPWM_H__ */
