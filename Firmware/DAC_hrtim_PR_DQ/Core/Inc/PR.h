#ifndef __PR_H__
#define __PR_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

/**
 * @brief 准比例谐振 (Quasi-PR) 控制器结构体 (双线性变换离散化)
 *        对应 Simulink 仿真模型 DC_AC_DC.slx 中的 "PR电流内环" 模块
 */
typedef struct
{
    float Kp;               /* 比例增益，决定动态响应带宽 */
    float Kr;               /* 谐振增益，消除指定交流频率处的稳态幅相误差 */
    float wo;               /* 谐振角频率 (rad/s)，如 50Hz 对应 2*pi*50 = 314.159 rad/s */
    float wc;               /* 谐振器截止带宽 (rad/s)，兼顾抗频偏能力与频率选择性 */
    float Ts;               /* 采样控制周期 (s)，20kHz 对应 0.00005 s */
    float A0, A1, A2;       /* 离散二阶差分方程分母系数 */
    float B0, B1, B2;       /* 离散二阶差分方程分子系数 */
    float vo, vo_1, vo_2;   /* 当前及前两拍控制器输出 y[n], y[n-1], y[n-2] */
    float vi, vi_1, vi_2;   /* 当前及前两拍误差输入 x[n], x[n-1], x[n-2] */
} PR_Controller_t;

void PR_Init(PR_Controller_t *p, float kp, float kr, float ts, float wc, float wo);
void PR_Calc(PR_Controller_t *p);

#ifdef __cplusplus
}
#endif

#endif /* __PR_H__ */
