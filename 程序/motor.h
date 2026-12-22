#ifndef ASC_MOTOR_H       // 01 检查电机接口是否已经读过。
#define ASC_MOTOR_H       // 02 设置已读标记，避免其他模块再次展开它。

#include "config.h"       // 04 取得 LAB 和 u8，便于按模式声明接口。
void Motor_Init(void);    // 05 声明上电初始化，让驱动先处在待机状态。
void Motor_StartTimer(void); // 06 声明启动函数，等准备好再开计时。
u8 Motor_TakeTick(void);  // 07 声明取节拍函数，返回 1 才做一次新任务。
#if LAB!=0                // 08 以下两项只让运动实验调用。
void Motor_Stop(void);    // 09 声明停车函数，统一让驱动进入待机。
void Motor_Drive(int a,int b); // 10 传左右格数，int 能先接住负数。
#endif                    // 11 结束运动专用部分，计时接口在所有实验可用。
#endif                    // 12 结束电机头文件保护。
