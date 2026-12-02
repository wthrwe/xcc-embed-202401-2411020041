#ifndef __APP_H__
#define __APP_H__

#include "main.h"

/* 呼吸速度：默认基础 2 s 版本；取消下一行注释切换为 4 s 验证版本 */
/* #define APP_BREATH_4S */

/* 固定占空比测试：取消注释后 CCR1 固定为 APP_FIXED_CCR，灯效逻辑暂停 */
/* #define APP_FIXED_CCR_TEST */
#define APP_FIXED_CCR    200u    /* 测试时可选 0 / 200 / 400 / 800 */

void APP_Init(void);
void APP_Loop(void);

#endif /* __APP_H__ */
