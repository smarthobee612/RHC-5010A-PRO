#ifndef __KEY_H
#define __KEY_H
#include "stm32f0xx.h"   
#include "stdbool.h"

#define KEY_VI_FLAG			0x01 //电压电流切换按键标记
#define KEY_OUT_FLAG		0x02 //输出按键
#define KEY_RANGE_FLAG		0x03 //设置按键

//按键
#define VI_KEY				(GPIOA->IDR & GPIO_Pin_11) //电压电流切换按键
#define OUT_KEY				(GPIOA->IDR & GPIO_Pin_12) //输出开关

//EC11编码器引脚定义
#define A_EC11				(GPIOA->IDR & GPIO_Pin_5)
#define B_EC11				(GPIOA->IDR & GPIO_Pin_6)
#define D_EC11				(GPIOB->IDR & GPIO_Pin_0) 

//蜂鸣器引脚定义
#define BUZZER_SOUND_TIME	30	//ms
#define BUZZER_ON			GPIOA->BSRR=GPIO_Pin_4
#define BUZZER_OFF			GPIOA->BRR=GPIO_Pin_4
#define BUZZER_TOGGLE		GPIOA->ODR^=GPIO_Pin_4
#define READ_BUZZER_STA		(GPIOA->ODR & GPIO_Pin_4)

typedef struct  
{
	
	bool trigDis;   //触发更新显示
	bool active;    //标记编码器在旋转
	uint8_t set_vi; //编码器用于设置电压或电流
	float step;     //步进范围0.1或1.0
	float set_v;    //设置电压参数
	float set_i;    //设置电流参数
	
}_uEncoder_Type;


extern _uEncoder_Type	ec11;

uint8_t EC11Code_Scan(void); //编码器扫描
uint8_t Key_Scan(void);      //按键扫描
void Key_Config(void);       //按键初始化
void Read_CalibKey(void);    //读校准按键

#endif
















