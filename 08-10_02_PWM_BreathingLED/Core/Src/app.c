/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    app.c
  * @brief   EXTI records candidate edge, TIM6 gives 1 ms tick,
  *          main loop does debouncing / mode switch / brightness update,
  *          TIM10 hardware generates the PWM waveform.
  ******************************************************************************
  */
/* USER CODE END Header */

#include "app.h"
#include "tim.h"

#ifdef APP_BREATH_4S
#define BREATH_UPDATE_MS    5u
#define BREATH_STEP         2
#else
#define BREATH_UPDATE_MS    5u
#define BREATH_STEP         4
#endif

#define KEY_DEBOUNCE_MS     20u
#define BLINK_HALF_MS       500u
#define LED_CCR_ON          800u
#define LED_CCR_OFF         0u

/* Shared with interrupts: volatile for visibility, 8/32-bit access is atomic on CM4 */
static volatile uint32_t s_app_ms;
static volatile uint8_t  s_key_edge;

/* Main-loop owned state */
static uint8_t  s_mode;          /* 0: on, 1: blink, 2: breathing */
static uint8_t  s_led_on;
static int16_t  s_level;
static int8_t   s_step;
static uint32_t s_effect_ms;
static uint32_t s_key_ms;
static uint8_t  s_armed;         /* allow confirming a new press */
static uint8_t  s_held;          /* press confirmed, waiting for stable release */
static uint8_t  s_press_cnt;
static uint8_t  s_release_cnt;

static void SetLight(uint16_t ccr)
{
  __HAL_TIM_SET_COMPARE(&htim10, TIM_CHANNEL_1, ccr);
}

/* Short critical section: read-and-clear the candidate flag without losing an edge */
static uint8_t TakeKeyEdge(void)
{
  uint8_t edge;
  uint32_t primask = __get_PRIMASK();

  __disable_irq();
  edge = s_key_edge;
  s_key_edge = 0u;
  __set_PRIMASK(primask);

  return edge;
}

static void ApplyModeInitial(void)
{
  s_effect_ms = s_app_ms;
  s_press_cnt = 0u;
  s_release_cnt = 0u;

  switch (s_mode)
  {
    case 0:  /* steady on */
      s_led_on = 1u;
      SetLight(LED_CCR_ON);
      break;
    case 1:  /* blink: start from on */
      s_led_on = 1u;
      SetLight(LED_CCR_ON);
      break;
    default: /* breathing: start from off and brighten */
      s_level = 0;
      s_step = BREATH_STEP;
      SetLight(LED_CCR_OFF);
      break;
  }
}

void APP_Init(void)
{
  s_app_ms = 0u;
  s_key_edge = 0u;
  s_mode = 0u;                   /* power-on default: steady on */
  s_led_on = 1u;
  s_level = 0;
  s_step = BREATH_STEP;
  s_effect_ms = 0u;
  s_key_ms = 0u;
  s_armed = 0u;
  s_held = 0u;
  s_press_cnt = 0u;
  s_release_cnt = 0u;

#ifdef APP_FIXED_CCR_TEST
  SetLight(APP_FIXED_CCR);
#else
  SetLight(LED_CCR_ON);
#endif
}

static void KeyService(void)
{
  /* pressed if either PE0 (K2/K6/K10) or PD13 (K1) is low */
  uint8_t low = ((HAL_GPIO_ReadPin(GPIOE, GPIO_PIN_0) == GPIO_PIN_RESET) ||
                 (HAL_GPIO_ReadPin(GPIOD, GPIO_PIN_13) == GPIO_PIN_RESET)) ? 1u : 0u;

  if (s_held)
  {
    if (low)
    {
      s_release_cnt = 0u;
    }
    else if (++s_release_cnt >= KEY_DEBOUNCE_MS)
    {
      s_held = 0u;
      s_armed = 0u;
      s_release_cnt = 0u;
      s_press_cnt = 0u;
    }
    return;                      /* one press is locked until stable release */
  }

  if (!s_armed)
  {
    return;
  }

  if (low)
  {
    if (++s_press_cnt >= KEY_DEBOUNCE_MS)
    {
      s_mode = (uint8_t)((s_mode + 1u) % 3u);
      s_armed = 0u;
      s_held = 1u;
      ApplyModeInitial();
    }
  }
  else
  {
    s_press_cnt = 0u;            /* bounce / glitch: restart counting */
  }
}

void APP_Loop(void)
{
  uint32_t now = s_app_ms;

  if (TakeKeyEdge() && !s_held)
  {
    s_armed = 1u;
  }

  /* sample PE0 once per 1 ms tick, never busy-wait here */
  if ((uint32_t)(now - s_key_ms) >= 1u)
  {
    s_key_ms = now;
    KeyService();
  }

#ifdef APP_FIXED_CCR_TEST
  /* Fixed-duty test: keep CCR1 unchanged, no effect logic running */
#else
  switch (s_mode)
  {
    case 0:  /* steady on: CCR1 stays 800 */
      break;

    case 1:  /* toggle every 500 ms -> about 1 s full period */
      if ((uint32_t)(now - s_effect_ms) >= BLINK_HALF_MS)
      {
        s_effect_ms = now;
        s_led_on = (uint8_t)!s_led_on;
        SetLight(s_led_on ? LED_CCR_ON : LED_CCR_OFF);
      }
      break;

    default: /* breathing: 0..800 step 4 (or 2), 5 ms per update */
      if ((uint32_t)(now - s_effect_ms) >= BREATH_UPDATE_MS)
      {
        int32_t c;

        s_effect_ms = now;
        c = (int32_t)s_level + (int32_t)s_step;
        if (c >= (int32_t)LED_CCR_ON)
        {
          c = (int32_t)LED_CCR_ON;
          s_step = -BREATH_STEP;
        }
        else if (c <= 0)
        {
          c = 0;
          s_step = BREATH_STEP;
        }
        s_level = (int16_t)c;
        SetLight((uint16_t)c);
      }
      break;
  }
#endif
}

/* The only user callbacks in the whole project */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  if (htim->Instance == TIM6)
  {
    s_app_ms++;
  }
}

void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
  if ((GPIO_Pin == GPIO_PIN_0) || (GPIO_Pin == GPIO_PIN_13))
  {
    s_key_edge = 1u;             /* candidate only, debounced in main loop */
  }
}
