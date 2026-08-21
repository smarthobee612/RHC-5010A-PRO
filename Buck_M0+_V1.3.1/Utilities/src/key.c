#include "key.h"
#include "pid.h"
#include "adc.h"
#include "delay.h"

#include "control.h"
#include "calibration.h"
#include <math.h>


_uEncoder_Type	ec11;

// 将数值对齐到步进并限制在[minv, maxv]
static float snap_clamp(float val, float step, float minv, float maxv)
{
	if(step <= 0.0f) return val;
	val = roundf(val / step) * step;
	if(val < minv) val = minv;
	if(val > maxv) val = maxv;
	return val;
}


/**
  * @brief  Key configuration
  * @param  None
  * @retval None
  */
void Key_Config(void)
{
	GPIO_InitTypeDef	GPIO_InitStructure;

	/* GPIOA、B Periph clock enable */
	RCC_AHBPeriphClockCmd(RCC_AHBPeriph_GPIOA, ENABLE);
	RCC_AHBPeriphClockCmd(RCC_AHBPeriph_GPIOB, ENABLE);
	
	/* Key */
	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_5|GPIO_Pin_6|GPIO_Pin_11|GPIO_Pin_12;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN; //输入模式
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_UP; //上拉模式
	GPIO_Init(GPIOA, &GPIO_InitStructure);
	
	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_0;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN;
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_UP;
	GPIO_Init(GPIOB, &GPIO_InitStructure);
	
	//蜂鸣器配置
	GPIO_ResetBits(GPIOA, GPIO_Pin_4);
	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_4;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_OUT;
	GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_NOPULL;
	GPIO_Init(GPIOA, &GPIO_InitStructure);
	
	//编码器初始化
	ec11.active = false; //标记编码器不动作
	ec11.set_vi = 1;	//默认调节电压
	ec11.step = 0.1f;	//默认步进0.1
	ec11.trigDis = false; 
	ec11.set_i = iPID.desired;
	ec11.set_v = vPID.desired;
	
	delay_us(20000); //20280802 kj 50000->20000
}

/**
  * @brief  Key scan
  * @param  None
  * @retval None
  */
uint8_t Key_Scan(void)
{
	static uint8_t keyUpState=0x00;
	uint8_t keyNum=0;
	
	//设置按键
	if(VI_KEY==Bit_RESET)
	{
		keyNum = KEY_VI_FLAG;
	}
	//输出按键
	else if(OUT_KEY==Bit_RESET)
	{
		keyNum = KEY_OUT_FLAG;
	}
	//设置范围按键
	else if(D_EC11==Bit_RESET)
	{
		keyNum = KEY_RANGE_FLAG;
	}

	//按键标记有效
	if(keyUpState&&keyNum)
	{
		keyUpState = 0;
		return keyNum;
	}
	//按键已经释放
	else if(keyNum==0)
	{
		keyUpState = 0xFF;
	}
	
	return 0;
}


/**
  * @brief  This function ...
  * @param  None
  * @retval None
  */
uint8_t EC11Code_Scan(void)
{
	static uint8_t isEC11StartActive=0;
	
	//编码器开始旋转标记
	if(A_EC11==Bit_RESET && B_EC11==Bit_RESET)
	{
		isEC11StartActive = 1;
		return 0;
	}

	//顺时针旋转编码器
	if(A_EC11==Bit_RESET && B_EC11!=Bit_RESET && isEC11StartActive)//20220911修复转动不改变设定值bug。kj
	{
		BUZZER_ON;
		ec11.active = true;
		ec11.trigDis = true;
		if(ec11.set_vi!=0)
		{ 	//设置电压
			ec11.set_v += ec11.step;
			ec11.set_v = snap_clamp(ec11.set_v, ec11.step, 0.0f, PW_VOLTAGV_OUT_MAX);
			vPID.desired = ec11.set_v;
		}
		else
		{ 	//设置电流
			ec11.set_i += ec11.step;
			ec11.set_i = snap_clamp(ec11.set_i, ec11.step, 0.0f, PW_CURRENT_OUT_MAX);
			iPID.desired = ec11.set_i;
		}
	}
	
	//逆时针旋转编码器
	if(A_EC11!=Bit_RESET && B_EC11==Bit_RESET && isEC11StartActive)
	{
		BUZZER_ON;
		ec11.active = true;
		ec11.trigDis = true;
		if(ec11.set_vi!=0)
		{ 	//设置电压
			ec11.set_v -= ec11.step;
			ec11.set_v = snap_clamp(ec11.set_v, ec11.step, 0.0f, PW_VOLTAGV_OUT_MAX);
			vPID.desired = ec11.set_v;
		}
		else
		{ 	//设置电流
			ec11.set_i -= ec11.step;
			ec11.set_i = snap_clamp(ec11.set_i, ec11.step, 0.0f, PW_CURRENT_OUT_MAX);
			iPID.desired = ec11.set_i;
		}
	}
	
	isEC11StartActive = 0;
	
	return 0;
}


/**
  * @brief  read calibration key
  * @param  None
  * @retval None
  */
void Read_CalibKey(void)
{
	//同时按下编码器和输出按键进入校准模式
	if(VI_KEY!=Bit_RESET && OUT_KEY==Bit_RESET && D_EC11==Bit_RESET)
	{
		delay_us(1000000);
		BUZZER_ON;
		delay_us(100000);
		BUZZER_ON;
		if(VI_KEY!=Bit_RESET && OUT_KEY==Bit_RESET && D_EC11==Bit_RESET)
		{
			CalibrationOutput();
		}
	}
	
}




