#include "PR.h"

/**
 * @brief 初始化准 PR 控制器并基于双线性变换 (Tustin) 预计算离散差分系数
 *        连续传递函数: G_PR(s) = Kp + (2 * Kr * wc * s) / (s^2 + 2 * wc * s + wo^2)
 *        离散差分方程: y[n] + A1*y[n-1] + A2*y[n-2] = B0*x[n] + B1*x[n-1] + B2*x[n-2]
 */
void PR_Init(PR_Controller_t *p, float kp, float kr, float ts, float wc, float wo)
{
    float denom = 0.0f;

    p->Ts = ts;
    p->Kp = kp;
    p->Kr = kr;
    p->wc = wc;
    p->wo = wo;

    /* 计算双线性变换 s = (2/Ts)*(z-1)/(z+1) 后的公共分母项 */
    denom = 4.0f / (p->Ts * p->Ts) + 4.0f * p->wc / p->Ts + p->wo * p->wo;

    /* 分子与分母归一化差分系数 */
    p->B0 = (4.0f * p->Kp / (p->Ts * p->Ts) + 4.0f * p->wc * (p->Kp + p->Kr) / p->Ts
             + p->Kp * p->wo * p->wo) / denom;
    p->B1 = (-8.0f * p->Kp / (p->Ts * p->Ts) + 2.0f * p->Kp * p->wo * p->wo) / denom;
    p->B2 = (4.0f * p->Kp / (p->Ts * p->Ts) - 4.0f * p->wc * (p->Kp + p->Kr) / p->Ts
             + p->Kp * p->wo * p->wo) / denom;

    p->A1 = (-8.0f / (p->Ts * p->Ts) + 2.0f * p->wo * p->wo) / denom;
    p->A2 = (4.0f / (p->Ts * p->Ts) - 4.0f * p->wc / p->Ts + p->wo * p->wo) / denom;

    /* 初始化历史状态变量 */
    p->vi = p->vi_1 = p->vi_2 = 0.0f;
    p->vo = p->vo_1 = p->vo_2 = 0.5f;
}

/**
 * @brief 单步执行二阶准 PR 差分方程运算 (在 20kHz 控制中断中调用)
 */
void PR_Calc(PR_Controller_t *p)
{
    p->vo = -p->A1 * p->vo_1 - p->A2 * p->vo_2
            + p->B0 * p->vi + p->B1 * p->vi_1 + p->B2 * p->vi_2;

    p->vo_2 = p->vo_1;
    p->vo_1 = p->vo;
    p->vi_2 = p->vi_1;
    p->vi_1 = p->vi;
}
