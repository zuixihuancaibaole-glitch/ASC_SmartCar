#include "control.h"      // 01 主循环按这里的声明调用控制任务。
#include "key.h"          // 02 需要一次有效的按键事件，不能按住就一直启动。
#include "motor.h"        // 03 试轮、直行、制动、待机都经这个接口。
#include "sensor.h"       // 04 循迹时每拍只取一份三路读数。
#include "tracking.h"     // 05 具体看线和转向交给循迹模块。

#if LAB != 0              // 07 实验 0 只观察，不会调用运动逻辑。
static u8 running;        // 08 0 等待按键，1 正在试车或循迹。
static u16 age;           // 09 从这次发车开始已经发出了几拍命令。
#if LAB >= 3              // 10 以下变量只给循迹模式用。
static u8 aligned,braking; // 11 起步连续居中次数与剩余制动拍数。
#if LAB == 3              // 12 第一次试跑用较短的上限。
#define MAX_TICKS (LIMIT_S*200U) // 13 每秒约 200 拍，使用无符号乘法。
#else                     // 14 连续训练用另一套保护时间。
#define MAX_TICKS (RUN_LIMIT_S*200U) // 15 不按路口数量或预计圈速停车。
#endif                    // 16 只保留当前模式的上限。
#endif                    // 17 两个简单电机实验不需要这些变量。

static void halt(void)    // 19 把各种停车原因集中到一处处理。
{                         // 20 一旦请求停，后面就不能再发正常行驶命令。
    running=0;            // 21 清掉运行许可，找回黑线也不能自己重启。
#if LAB >= 3              // 22 循迹时先短时制动，再待机。
    aligned=0;            // 23 下一次起步仍要重新对中。
    braking=BRAKE_TICKS;  // 24 用拍数计时，停车不靠死等。
    Motor_Drive(0,0);     // 25 方向互补、使能为高、PWM 为低，驱动内部制动。
#else                     // 26 保留原来的试轮和直行实验行为。
    Motor_Stop();         // 27 直接待机，车轮可能还有惯性。
#endif                    // 28 结束停车方式选择。
}                         // 29 调用者随后结束本拍。

void Control_Task(void)   // 31 实验 1 到 4 每拍执行一次。
{                         // 32 按键、起步、动作、停车都按这个顺序判断。
    u8 click=Key_Pressed(); // 33 每拍只读一次消抖结果，长按不重复触发。
#if LAB >= 3              // 34 循迹模式在发车前也要检查探头。
    u8 v=Sensor_Raw()^INV; // 35 同一份校正读数用于起步检查和循迹。
    if(braking) {         // 36 制动期间不接受新发车，仍会消费按键事件。
        if(--braking==0) Motor_Stop(); // 37 数完最后一拍后让 STBY 进入待机。
        return;           // 38 制动期间不再写速度，也不累计居中次数。
    }                     // 39 现在只有待机或运行两种情况。
    if(!running) {        // 40 启动前检查黑线在车头中间。
        if(v!=2) aligned=0; // 41 任何一拍偏离都要重新数。
        else if(aligned<START_OK) ++aligned; // 42 连续对中，满额后不再增加。
    }                     // 43 行驶中无需维持居中才能转弯。
#endif                    // 44 简单试轮无需黑线。

    if(click) {           // 46 只响应本拍刚刚确认的按下。
        if(running) { halt(); return; } // 47 再按一次立即请求停车，优先于循迹。
#if LAB >= 3              // 48 试轮和直行直接跳过以下检查。
        if(aligned<START_OK) return; // 49 本次按下作废，对好后要松开重按。
        Tracking_Reset(); // 50 清掉上一次驾驶留下的转向和丢线计数。
#endif                    // 51 循迹启动条件已满足。
        age=0;            // 52 每次正式开始才重置总时间。
        running=1;        // 53 唯一取得运行许可的地方，必须经过按键。
    }                     // 54 未触发按键就保持原来的许可状态。
    if(!running) return;  // 55 等待状态不发送驱动命令。

#if LAB == 1              // 57 先让车轮离地，分清 A 和 B 通道。
    if(age<100) Motor_Drive(BASE,0); // 58 前半秒仅左轮转。
    else if(age<200) Motor_Drive(0,0); // 59 中间半秒两轮制动。
    else if(age<300) Motor_Drive(0,BASE+TRIM); // 60 最后半秒仅右轮转。
    else { halt(); return; } // 61 试完立即待机，不循环试轮。
#elif LAB == 2            // 62 在有足够空地的位置试直行。
    if(age<200) Motor_Drive(BASE,BASE+TRIM); // 63 约一秒检查两轮是否跑偏。
    else { halt(); return; } // 64 时间到即待机。
#else                     // 65 实验 3 和 4 的控制动作完全相同。
    if(age>=MAX_TICKS || !Tracking_Step(v)) { // 66 超时就跳过计算，失线超限也停。
        halt();           // 67 制动和待机都走统一出口。
        return;           // 68 防止本拍继续累加或再次驱动。
    }                     // 69 没有停车请求时，循迹函数已发出命令。
#endif                    // 70 结束不同实验的分支。
    ++age;                // 71 只给实际执行过的行驶任务计数。
}                         // 72 本拍工作完成，回主循环等下一拍。

#endif                    // 74 运动控制代码结束。
