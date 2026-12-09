#include "PID.h"

/* 稳态死区微调阈值：在 32.0V ± 0.02V 邻域内限制单步修正幅度，抑制稳态抖动 */
#define VOLT_FINE_BAND_TARGET   32.0f
#define VOLT_FINE_BAND_HALF     0.02f
#define STEP_FINE_CLAMP         0.0001f

static float s_integral_err = 0.0f;
static float s_prev_err     = 0.0f;

float PID_CalcVoltageStep(float actual_rms, float target_rms, float kp, float ki)
{
    const float kd = 0.0f;
    float err      = target_rms - actual_rms;
    float output   = 0.0f;

    s_integral_err += err;
    output = kp * err + ki * s_integral_err + kd * (err - s_prev_err);
    s_prev_err = err;

    /* 当输出线电压进入额定 32V 稳态邻域时，对单次调制度修正步长做精细限幅 */
    if ((actual_rms < (VOLT_FINE_BAND_TARGET + VOLT_FINE_BAND_HALF)) &&
        (actual_rms > (VOLT_FINE_BAND_TARGET - VOLT_FINE_BAND_HALF)))
    {
        if (output < -STEP_FINE_CLAMP)
        {
            output = -STEP_FINE_CLAMP;
        }
        if (output > STEP_FINE_CLAMP)
        {
            output = STEP_FINE_CLAMP;
        }
    }

    return output;
}
