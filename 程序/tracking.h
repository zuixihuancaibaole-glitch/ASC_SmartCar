#ifndef ASC_TRACKING_H    // 01 只读一次循迹接口。
#define ASC_TRACKING_H    // 02 标记已经包含。

#include "config.h"       // 04 需要实验号和无符号字节类型。
#if LAB >= 3              // 05 短跑和连续跑使用同一个算法。
void Tracking_Reset(void); // 06 每次成功发车时清掉旧记忆。
u8 Tracking_Step(u8 v);   // 07 输入校正后三位，返回 0 时请控制层停车。
#endif                    // 08 试轮、直行和观察不用循迹。

#endif                    // 10 循迹接口到此结束。
