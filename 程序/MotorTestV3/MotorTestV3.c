/* STC89C52RC + TB6612FNG，11.0592 MHz，12T，Keil C51。
   短按松开执行直行、左转、右转。按约 2 秒再松开分轮检查。 */
#include <REG52.H>

sbit KEY  = P3^2;            // 绿色按键，按下为 0
sbit A1   = P2^0;            // A 通道接左电机
sbit A2   = P2^1;
sbit B1   = P2^2;            // B 通道接右电机
sbit B2   = P2^3;
sbit STBY = P2^4;
sbit PWMA = P2^6;
sbit PWMB = P2^7;

/* 实车第一版两轮都倒转。本版沿用原接线，两侧同时翻转方向。 */
#define REV_L 1
#define REV_R 1
#define TEST_PWM  8          // 架空分轮测试保持 50%
#define RUN_PWM   10         // 直行左轮 10/16，右轮基于此值微调
#define RIGHT_TRIM 1         // 仅在直行时给右轮加一格，设为 0 取消补偿
#define INNER_PWM 5          // 弯道内侧轮慢
#define OUTER_PWM 10         // 弯道外侧轮快
#define RUN_TICKS  400U      // 每拍约 5 ms，直行约 2 秒
#define TURN_TICKS 160U      // 每个弯约 0.8 秒

#if RUN_PWM < 1 || RUN_PWM > 16 || (RUN_PWM + RIGHT_TRIM) < 1 || (RUN_PWM + RIGHT_TRIM) > 16
#error Invalid_straight_PWM
#endif

typedef unsigned char u8;
typedef unsigned int u16;

/* 每拍约 5 ms。前四个状态都保持待机。 */
enum { WAIT_UP, IDLE, HELD, DELAYED, LEFT_ONLY, GAP, RIGHT_ONLY,
       STRAIGHT, TURN_LEFT, TURN_RIGHT, BRAKE };
static u8 state, stable, separate;
static u16 heldTicks, count;
static u8 phase, divider, leftPWM, rightPWM;

static void step(void)
{
    switch (state) {
    case WAIT_UP:            // 上电或停车后先确认松手
        if (!KEY) stable = 0;
        else if (++stable >= 4) {
            stable = 0;
            state = IDLE;
        }
        return;

    case IDLE:
        if (KEY) stable = 0;
        else if (++stable >= 4) {
            stable = 0;
            heldTicks = 4;
            state = HELD;
        }
        return;

    case HELD:               // 松手后才选动作，按满 5 秒取消
        if (!KEY) {
            stable = 0;
            if (++heldTicks >= 1000) state = WAIT_UP;
        } else if (++stable >= 4) {
            stable = 0;
            separate = (heldTicks >= 200);
            state = DELAYED;
            count = 100;     // 给手留出半秒时间
        }
        return;

    case BRAKE:
        if (--count == 0) {
            STBY = 0;
            state = WAIT_UP;
        }
        return;
    }

    /* 待发和运动中再次按下直接取消，不等按键松开。 */
    if (!KEY) {
        if (state == DELAYED) {
            state = WAIT_UP;
            return;
        }
    } else {
        if (--count != 0) return;
        switch (state) {
        case DELAYED:
            if (separate) {
                leftPWM = TEST_PWM;
                rightPWM = 0;
                state = LEFT_ONLY;
                count = 100;
            } else {
                leftPWM = RUN_PWM;
                rightPWM = RUN_PWM + RIGHT_TRIM;
                state = STRAIGHT;
                count = RUN_TICKS;
            }
            STBY = 1;
            return;
        case STRAIGHT:       // 直行结束，进入左弯
            leftPWM = INNER_PWM;
            rightPWM = OUTER_PWM;
            state = TURN_LEFT;
            count = TURN_TICKS;
            return;
        case TURN_LEFT:      // 左弯结束，交换轮速进入右弯
            leftPWM = OUTER_PWM;
            rightPWM = INNER_PWM;
            state = TURN_RIGHT;
            count = TURN_TICKS;
            return;
        case LEFT_ONLY:
            leftPWM = 0;
            state = GAP;
            count = 100;
            return;
        case GAP:
            rightPWM = TEST_PWM;
            state = RIGHT_ONLY;
            count = 100;
            return;
        }
    }

    /* 右弯或右轮试完，以及中途停止，都先制动约 100 ms。 */
    leftPWM = rightPWM = 0;
    state = BRAKE;
    count = 20;
}

/* 定时器 0 自动重装，每 230 个机器周期中断一次。
   PWM 和试车倒计时都在中断中更新，主循环不需要做延时。 */
void timer0(void) interrupt 1
{
    phase = (phase + 1) & 15;
    PWMA = (phase < leftPWM);
    PWMB = (phase < rightPWM);
    if (++divider == 20) {
        divider = 0;
        step();
    }
}

void main(void)
{
    STBY = 0;
    EA = 0;
    PWMA = 0;
    PWMB = 0;
    A1 = !REV_L;
    A2 = REV_L;
    B1 = !REV_R;
    B2 = REV_R;
    KEY = 1;
    state = WAIT_UP;
    TMOD = 0x02;
    TH0 = TL0 = 256 - 230;
    TF0 = 0;
    ET0 = 1;
    EA = 1;
    TR0 = 1;
    for (;;) { }
}
