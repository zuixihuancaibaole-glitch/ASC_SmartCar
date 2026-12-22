#ifndef ASC_CONTROL_H     // 01 检查运动控制的接口是否已经读过。
#define ASC_CONTROL_H     // 02 做已读标记，避免同一声明重复出现。

#include "config.h"       // 04 读取 LAB，决定是否向主函数提供控制任务。
#if LAB!=0                // 05 实验 0 只发串口数据，用不到这个任务。
void Control_Task(void);  // 06 每拍调用，按状态更新电机命令。
#endif                    // 07 结束对实验模式的判断。

#endif                    // 09 结束这个头文件的重复包含保护。
