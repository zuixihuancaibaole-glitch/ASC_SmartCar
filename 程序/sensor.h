#ifndef ASC_SENSOR_H      // 01 检查这份头文件有没有读过。
#define ASC_SENSOR_H      // 02 留下已包含的标记。

#include "config.h"       // 04 按 LAB 选择接口，用 u8 返回三位读数。
#if LAB == 0 || LAB >= 3  // 05 观察和两种循迹模式共用一个读法。
u8 Sensor_Raw(void);      // 06 返回原始电平，左4、中2、右1。
#endif                    // 07 试轮与直行不需要这个函数。

#endif                    // 09 结束传感器头文件。
