#ifndef __MY_CORDIC_H__
#define __MY_CORDIC_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32g4xx_hal.h"
#include "cordic.h"

void CORDIC_FloatToQ31(float *angle_norm, int32_t *q31_out, uint8_t length);
void CORDIC_Q31ToFloat(const int32_t *q31_in, float *float_out, uint8_t length);
void CORDIC_CalcSinCosBatch(CORDIC_HandleTypeDef *hcordic,
                            const int32_t *input_q31,
                            int32_t *output_q31,
                            uint8_t length);

#ifdef __cplusplus
}
#endif

#endif /* __MY_CORDIC_H__ */
