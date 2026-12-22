#ifndef ASC_KEY_H         // 01 第一次见到按键接口才处理下面的声明。
#define ASC_KEY_H         // 02 标为已读，避免同一份接口重复展开。

#include "config.h"       // 04 取 LAB 决定是否需要消抖，取 u8 表示返回值。
#if LAB!=0                // 05 运动实验才需要把按住转成一次启动或停止。
u8 Key_Pressed(void);     // 06 声明按键检测函数，返回 1 表示新按了一次。
#endif                    // 07 结束模式限制，实验 0 直接看电平。

#endif                    // 09 结束按键头文件保护。
