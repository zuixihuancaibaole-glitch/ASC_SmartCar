#ifndef ASC_CONFIG_H      // 01 第一次读到配置才展开下面的内容。
#define ASC_CONFIG_H      // 02 留下已读标记，防止重复定义。

// 04 先标定硬件，再切换实验。改完保存、全部重编、重新下载。
#define LAB 0             // 05 0 观察，1 试轮，2 直行，3 短跑，4 连续循迹。
#define FOSC 11059200UL   // 06 按实物晶振改，定时器按 12T 计算。
#define INV 0             // 07 白底原始三位换算成十进制，左4、中2、右1。
#define REV_L 0           // 08 左轮方向反了才在 0 和 1 间切换。
#define REV_R 0           // 09 右轮独立校正，两个电机可能镜像安装。
#define BASE 8            // 10 直线占空比以 16 格计，8 格为一半。
#define TRIM 0            // 11 右轮补偿，右边快就先试减一格。
#define TURN 2            // 12 轻弯的差速幅度，左轮加多少右轮就减多少。

// 14 一拍约 5 毫秒。只有两个总时长参数用秒，均不用于猜终点。
#define LIMIT_S 5         // 15 实验 3 的短跑上限，方便第一次落地。
#define RUN_LIMIT_S 300   // 16 实验 4 的保护上限，可按场地缩短。
#define START_OK 4        // 17 起步要连续几拍只有中间见黑。
#define MEMORY 6          // 18 回正几拍后忘掉上次偏向，避免直道乱拐。
#define TIGHT_AFTER 4     // 19 已确认的单侧大弯持续几拍后再加大转向。
#define EDGE_MAX 200      // 20 单侧连续大弯过久也要停，防止一直绕单轮打转。
#define GAP_MAX 10        // 21 没方向或刚过路口，全白只慢直行这么多拍。
#define SEEK_MAX 24       // 22 记得方向时允许向那边找线的总拍数。
#define SPLIT_MAX 16      // 23 连续两侧黑但中间白的容忍上限。
#define BLIND_MAX 60      // 24 混合异常或方向持续跳变的总上限。
#define BRAKE_TICKS 20    // 25 循迹结束先短时制动，再进入待机。

#if LAB < 0 || LAB > 4 || INV < 0 || INV > 7 // 27 拒绝不存在的模式或掩码。
#error Invalid_LAB_or_INV // 28 编译报错时先检查前两项选择。
#endif                    // 29 结束实验号和极性检查。
#if (REV_L != 0 && REV_L != 1) || (REV_R != 0 && REV_R != 1) // 30 方向只有两种。
#error Invalid_motor_polarity // 31 方向开关不能用负号表示反转。
#endif                    // 32 两个轮子都检查过了。
#if BASE < 3 || BASE > 16 || BASE+TRIM < 3 || BASE+TRIM > 16 // 33 慢行会再减一格。
#error Invalid_BASE_or_TRIM // 34 直线时不能靠限幅掩盖配置错误。
#endif                    // 35 结束直行范围检查。
#if TURN < 1 || TURN > 7 || TRIM >= 2*TURN || TRIM <= -2*TURN // 36 保证轻转方向正确。
#error Check_TURN_and_TRIM // 37 补偿过大会抵消差速。
#endif                    // 38 结束转向检查。
#if FOSC != 11059200UL && FOSC != 12000000UL // 39 只放行本工程核过的两种晶振。
#error Check_crystal_and_timer_reload // 40 其他频率需重算定时器和串口。
#endif                    // 41 时钟配置仍要和实物一致。
#if LIMIT_S < 1 || LIMIT_S > 327 || RUN_LIMIT_S < 1 || RUN_LIMIT_S > 327 // 42 防止总拍数绕回。
#error Invalid_run_time   // 43 16 位计数最多存 65535 拍。
#endif                    // 44 327 秒乘 200 仍在范围内。
#if START_OK < 1 || START_OK > 255 || MEMORY < 1 || MEMORY > 255 // 45 两项都存进字节。
#error Invalid_start_or_memory // 46 超过单字节会让判断失效。
#endif                    // 47 启动和方向记忆参数已检查。
#if TIGHT_AFTER < 1 || TIGHT_AFTER >= EDGE_MAX || EDGE_MAX > 254 // 48 留出超限判断的一拍。
#error Invalid_persistent_turn // 49 收弯时间必须早于单侧保护上限。
#endif                    // 50 计数器到 255 之前就能发现超时。
#if GAP_MAX < 1 || SEEK_MAX < GAP_MAX || SEEK_MAX > BLIND_MAX // 51 找线不能越过总上限。
#error Invalid_gap_or_seek // 52 先检查直行、找线、总保护三项的顺序。
#endif                    // 53 结束丢线时间检查。
#if SPLIT_MAX < 1 || SPLIT_MAX > BLIND_MAX || BLIND_MAX > 254 // 54 留一拍用于判超时。
#error Invalid_split_or_blind // 55 避免异常计数到 255 后回到零。
#endif                    // 56 结束路口时间检查。
#if BRAKE_TICKS < 1 || BRAKE_TICKS > 255 // 57 制动时长要能放进一字节。
#error Invalid_braking_time // 58 防止制动时间被截断。
#endif                    // 59 结束停车参数检查。

typedef unsigned char u8; // 61 8 位无符号数，保存 0 到 255。
typedef unsigned int u16; // 62 Keil C51 的 16 位无符号数，用于累计拍数。

#endif                    // 64 配置文件结束。
