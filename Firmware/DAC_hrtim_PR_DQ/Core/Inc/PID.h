#ifndef __PID_H__
#define __PID_H__

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief  变流器 1 (DC-AC 逆变侧) 线电压有效值闭环 PI 调节器
 * @param  actual_rms  当前实测线电压有效值 (V)
 * @param  target_rms  目标线电压有效值 (额定 32.0 V)
 * @param  kp          比例增益
 * @param  ki          积分增益
 * @return 调制度修正步长
 */
float PID_CalcVoltageStep(float actual_rms, float target_rms, float kp, float ki);

#ifdef __cplusplus
}
#endif

#endif /* __PID_H__ */
