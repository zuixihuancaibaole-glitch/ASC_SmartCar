#ifndef ASC_SERIAL_H      // 01 检查串口头文件是否已经被包含。
#define ASC_SERIAL_H      // 02 记下已读状态，避免重复展开。

#include "config.h"       // 04 读取实验号，串口只给实验 0 使用。
#if LAB==0                // 05 仅观察模式对外提供下面两个函数。
void Serial_Init(void);   // 06 声明初始化函数，上电后配置一次串口。
void Serial_Task(void);   // 07 声明周期任务，之后每个控制节拍调用一次。
#endif                    // 08 结束观察模式的接口选择。

#endif                    // 10 结束串口头文件保护。
