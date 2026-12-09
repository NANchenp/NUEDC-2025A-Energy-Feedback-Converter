#ifndef __KEY_H__
#define __KEY_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

/**
 * @brief 板载 8 路独立按键功能枚举定义
 */
typedef enum
{
    KEY_NONE        = 0,
    KEY_CURR_INC    = 1,    /* PC4  : 回馈给定电流 +0.1 A */
    KEY_CURR_DEC    = 2,    /* PC5  : 回馈给定电流 -0.1 A */
    KEY_FREQ_INC    = 3,    /* PB15 : 变流器 1 输出频率 +1 Hz (上限 100 Hz) */
    KEY_FREQ_DEC    = 4,    /* PA7  : 变流器 1 输出频率 -1 Hz (下限 20 Hz) */
    KEY_PID_TOGGLE  = 5,    /* PC12 : 变流器 1 电压闭环 PID 使能/关闭切换 */
    KEY_MOD_INC     = 6,    /* PC13 : 调制度手动微调 +0.001 */
    KEY_MOD_DEC     = 7,    /* PC9  : 调制度手动微调 -0.001 */
    KEY_PR_TOGGLE   = 8     /* PC7  : 变流器 2 准 PR 能量回馈电流环使能/关闭切换 */
} Key_ID_t;

uint8_t Key_Scan(void);

#ifdef __cplusplus
}
#endif

#endif /* __KEY_H__ */
