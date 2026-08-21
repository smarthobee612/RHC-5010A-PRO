#ifndef __PWM_H
#define __PWM_H
#include "stm32f0xx.h"   

#define PWM_Limit_Max(a,b)		a=(a>b)?(b):(a+0)
#define PWM_Limit_Min(a,b)		a=(a<b)?(b):(a+0)

//PWM
#define PWM_COUNT_FRE			48000000	//PWM时钟
#define PWM_FREQUENCY			68000		//PWM频率默认100kHZ->68KHZ25.08.02
#define PWM_PERIOD_VAL			(PWM_COUNT_FRE / PWM_FREQUENCY - 1) //PWM重载值
#define PWM_DEAD_TIME			(0x00)  //死区时间=0

#define PWM_PULSE				TIM1->CCR1 //占空比设置,[0~100%]=[0~479]

typedef struct  
{
	uint16_t halfPeriod;    //50%占空比值
	uint16_t period;        //100%占空比值
	int16_t limitMin;       //PID控制允许最小占空比
	int16_t limitMax;       //PID控制允许最大占空比
	uint8_t stop;           //停止PWM标记
}_uPWM_Type;
extern _uPWM_Type	pwm;


void PWM_Config(void);
uint8_t PWM_Update(const float duty);
void PWM_Stop(void);
void PWM_Start(void);


#endif
















