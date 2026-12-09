#include "gpio.h"
#include "Key.h"

#define KEY_DEBOUNCE_MS     30U

typedef struct
{
    GPIO_TypeDef *port;
    uint16_t      pin;
    Key_ID_t      id;
} Key_PinMap_t;

static const Key_PinMap_t s_key_map[] = {
    {GPIOC, GPIO_PIN_4,  KEY_CURR_INC  },
    {GPIOC, GPIO_PIN_5,  KEY_CURR_DEC  },
    {GPIOB, GPIO_PIN_15, KEY_FREQ_INC  },
    {GPIOA, GPIO_PIN_7,  KEY_FREQ_DEC  },
    {GPIOC, GPIO_PIN_12, KEY_PID_TOGGLE},
    {GPIOC, GPIO_PIN_13, KEY_MOD_INC   },
    {GPIOC, GPIO_PIN_9,  KEY_MOD_DEC   },
    {GPIOC, GPIO_PIN_7,  KEY_PR_TOGGLE }
};

/**
 * @brief 扫描 8 路低电平有效按键（含 30ms 软件消抖）
 */
uint8_t Key_Scan(void)
{
    uint8_t key_val = KEY_NONE;
    uint32_t idx    = 0U;

    for (idx = 0U; idx < (sizeof(s_key_map) / sizeof(s_key_map[0])); idx++)
    {
        if (HAL_GPIO_ReadPin(s_key_map[idx].port, s_key_map[idx].pin) == GPIO_PIN_RESET)
        {
            HAL_Delay(KEY_DEBOUNCE_MS);
            if (HAL_GPIO_ReadPin(s_key_map[idx].port, s_key_map[idx].pin) == GPIO_PIN_RESET)
            {
                key_val = (uint8_t)s_key_map[idx].id;
            }
            HAL_Delay(KEY_DEBOUNCE_MS);
        }
    }

    return key_val;
}
