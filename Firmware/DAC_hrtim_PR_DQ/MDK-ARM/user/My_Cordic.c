#include "My_Cordic.h"

/**
 * @brief 将归一化角度 [0.0, 1.0] (对应 [0, 2*pi]) 映射到 CORDIC Q1.31 格式 [-0.5, 0.5]
 */
void CORDIC_FloatToQ31(float *angle_norm, int32_t *q31_out, uint8_t length)
{
    uint8_t i = 0U;

    for (i = 0U; i < length; i++)
    {
        if (angle_norm[i] > 0.5f)
        {
            angle_norm[i] -= 1.0f;
        }
        q31_out[i] = (int32_t)(angle_norm[i] * (float)0x100000000ULL);
    }
}

/**
 * @brief 将 CORDIC Q1.31 定点输出还原为 [-1.0, 1.0] 浮点数
 */
void CORDIC_Q31ToFloat(const int32_t *q31_in, float *float_out, uint8_t length)
{
    uint8_t i = 0U;

    for (i = 0U; i < length; i++)
    {
        float_out[i] = (float)q31_in[i] / (float)0x80000000UL;
    }
}

/**
 * @brief 批量调用 STM32G4 硬件 CORDIC 协处理器计算正余弦值
 */
void CORDIC_CalcSinCosBatch(CORDIC_HandleTypeDef *hcordic,
                            const int32_t *input_q31,
                            int32_t *output_q31,
                            uint8_t length)
{
    uint8_t i   = 0U;
    uint8_t out = 0U;

    for (i = 0U; i < length; i++)
    {
        hcordic->Instance->WDATA = (uint32_t)input_q31[i];
        output_q31[out++] = (int32_t)hcordic->Instance->RDATA;
        output_q31[out++] = (int32_t)hcordic->Instance->RDATA;
    }
}
