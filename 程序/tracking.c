#include "tracking.h"     // 01 声明循迹函数，读入各时间和速度参数。
#include "motor.h"        // 02 借用限幅与电机输出，不直接改排针。

#if LAB >= 3              // 04 两种循迹模式共用下面的判断。
#define UNKNOWN 2         // 05 方向只用 -1、0、1，另用 2 表示上一拍没看清。
static signed char pending,side; // 06 上拍候选方向、最近可信转向。左负右正。
static u8 centered;       // 07 连续居中的拍数，决定旧方向什么时候失效。
static u8 edge;           // 08 只有同一侧独自见黑才累计，用来分辨持续急弯。
static u8 white,split,blind; // 09 全白、两边黑、未确认的总时长分别数。

void Tracking_Reset(void) // 11 每一趟只在发车时清一次，途中要能记事。
{                         // 12 控制层已经检查过连续居中。
    pending=0;            // 13 第一拍可立即认定直行，不用再等一拍。
    side=0;               // 14 新的一趟没有历史左转或右转。
    centered=0;           // 15 重新累计回正时间。
    edge=0;               // 16 上一次的急弯不带到这次发车。
    white=split=blind=0;  // 17 不继承上一次停车前的异常次数。
}                         // 18 复位结束，尚未给电机命令。

static void steer(int speed,int delta) // 20 把前进速度和转向幅度合成左右格数。
{                         // 21 负差速会让左轮变慢，车头向左。
    Motor_Drive(speed+delta,speed+TRIM-delta); // 22 右轮单独叠加直线补偿。
}                         // 23 电机模块保证送到引脚的格数在范围内。

static u8 unclear(u8 v)   // 25 处理 000、101、111，三者都缺少可靠方向。
{                         // 26 进入这里时总保护已经开始计时。
    pending=UNKNOWN;      // 27 重新看见线后要有相邻两拍支持同一方向。
    centered=0;           // 28 这拍没有居中证据。
    if(v!=0) {            // 29 两侧都见黑，可能是横线或十字的边缘。
        side=0;           // 30 不把进路口之前的弯带到出口。
        if(split>SPLIT_MAX) return 0; // 31 101 持续过久就交给控制层停车。
        steer(BASE-1,0);  // 32 低一格直穿，仍保留右轮补偿。
    } else if(!side) {    // 33 全白，又没有可靠的左或右可参考。
        if(white>GAP_MAX) return 0; // 34 只给短间隙机会，不能盲目前冲。
        steer(BASE-1,0);  // 35 直道反光或路口出口的小空隙先慢行。
    } else {              // 36 最近确认过一边，暂时沿那一边找线。
        if(white>SEEK_MAX) return 0; // 37 超时仍看不见，停止寻找。
        if(white<=3) steer(BASE-1,side*(2*TURN+1)); // 38 先沿原方向继续转。
        else if(side<0) Motor_Drive(0,BASE+TRIM+TURN+1); // 39 左侧丢线，左轮制动。
        else Motor_Drive(BASE+TURN+1,0); // 40 右侧丢线，右轮制动。
    }                     // 41 三种情况均已发命令或提前返回。
    return 1;             // 42 尚在允许范围，下拍继续看探头。
}                         // 43 没有延时等待，不影响下一拍的按键。

u8 Tracking_Step(u8 v)    // 45 每约 5 毫秒处理一个校正后的三位图样。
{                         // 46 一拍内只根据同一份输入判断。
    signed char dir;      // 47 当前希望转向哪里，-1 左、0 中、1 右。
    if(v>7) return 0;     // 48 防御无效输入，不把越界值当成居中。
    if(v!=1 && v!=4) edge=0; // 49 中间见黑、全白或宽线都打断连续大弯。
    if(v==0) ++white; else white=0; // 50 只数连续全白，宽线不占用这笔时间。
    if(v==5) ++split; else split=0; // 51 只数连续 101，111 之后从一开始。
    if(v==0 || v==5 || v==7) { // 52 三种缺方向的图样先单独处理。
        if(++blind>BLIND_MAX) return 0; // 53 交替出现也不能绕开总上限。
        return unclear(v); // 54 把慢行、找线或停车结果传回控制层。
    }                     // 55 后面只剩 5 种能指示位置的图样。

    if(v==4 || v==6) dir=-1; // 57 100 或 110 都在左，力度可以不同。
    else if(v==1 || v==3) dir=1; // 58 001 或 011 都在右。
    else dir=0;           // 59 唯一剩下的 010 表示居中。
    if(dir==0) {          // 60 回正后让旧方向短暂保留，抵抗一个瞬间的抖动。
        if(centered<MEMORY) ++centered; // 61 数到上限就停，避免长直道溢出。
        if(centered>=MEMORY) side=0; // 62 走直足够久，旧方向已不可信。
    } else centered=0;    // 63 一离开中线，重新开始算回正时间。

    if(dir!=pending) {    // 65 新方向刚出现，先不给大幅转向。
        edge=0;           // 66 左右翻边时不要继承前一边的急弯时间。
        pending=dir;      // 67 下一拍拿它和新的候选方向比较。
        if(dir && dir!=side) side=0; // 68 转向翻边时立刻废弃相反的旧记忆。
        if(++blind>BLIND_MAX) return 0; // 69 一直左右跳也算长期不可靠。
        steer(BASE-1,0);  // 70 只放慢一拍，过滤孤立误读。
        return 1;         // 71 等下一次定时任务，期间仍能响应停车。
    }                     // 72 两拍同向才会到达这里，110 后接 100 也算同向。

    blind=0;              // 74 已稳定找回方向，下一次看不清时重新计数。
    if(dir==0) steer(BASE,0); // 75 直线恢复基准速度。
    else {                // 76 已有可靠的左或右转向。
        side=dir;         // 77 保存最新方向，供短暂全白时寻找。
        if(v==6 || v==3) steer(BASE,dir*TURN); // 78 中间也见黑，轻修正。
        else if(++edge>EDGE_MAX) return 0; // 79 单侧卡住太久，不能一直绕一边转。
        else if(edge<=TIGHT_AFTER) steer(BASE-1,dir*(2*TURN+1)); // 80 先降速转弯。
        else steer(BASE-2,dir*(2*TURN+2)); // 81 持续偏离时再减内轮，争取在丢线前转回。
    }                     // 82 本拍只选中一对轮速。
    return 1;             // 83 命令已下发，下一拍重新观察，允许连续弯和十字。
}                         // 84 不记录经过第几个路口，也不依靠整圈用时。

#endif                    // 86 循迹实现结束。
