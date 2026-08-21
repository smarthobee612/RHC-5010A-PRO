#include "control.h"
#include "pid.h"
#include "pwm.h"
#include "timer.h"


PidObject	vPID; //电压环PID
PidObject	iPID; //电流环PID
_uDeviceFault_Type	device; //设备故障标记


	
/**
  * @brief  vi PID Config Param
  * @param  None
  * @retval None
  */
void PID_Config(void) //电流环快，电压环慢
{
	//电压环PID参数配置
	pidReset(&vPID);
	vPID.dt		= (float)(1.0f/VOLTAGE_CFRE);
	vPID.kp		= 6.0f; //默认8.0f
	vPID.ki		= 0.01f;//默认0.01f
	vPID.kd		= 0.0f;
	vPID.desired = 5.0f; //V.默认稳压输出5V
	vPID.iLimitLow = (float)pwm.limitMin; //限制PWM最小值
	vPID.iLimitHigh = (float)pwm.limitMax; //限制PWM最大值
	pidInit(&vPID);
	
	//电流
	pidReset(&iPID);
	iPID.dt		= (float)(1.0f/CURRENT_CFRE);
	iPID.kp		= 10.0f; //默认10.0f
	iPID.ki		= 0.0015f; //0.00035f默认0.0015
	iPID.kd		= 0.0f;
	iPID.desired = 2.0f; //A.默认恒流输出3A
	iPID.iLimitLow = (float)pwm.limitMin; //限制PWM最小值
	iPID.iLimitHigh = (float)pwm.limitMax; //限制PWM最大值
	pidInit(&iPID);
	
	//保护参数初始化
	ProtectReset();
	
}

/**
  * @brief  Protect Reset
  * @param  None
  * @retval None
  */
void ProtectReset(void) //保护重置
{
	device.controlMode = CV_MODE;         //默认CV模式
	device.controlPWM = 0;                //不允许PWM控制
	device.iocp = 0;                      //输入过流保护
	device.iovp = 0;                      //输入过压保护
	device.iuvp = 0;                      //输入欠压保护
	device.oocp = 0;                      //输出过流保护
	device.oovp = 0;                      //输出过压保护
	device.faultTime = RESET_FAULT_TIME;  //故障重启时间
	device.recoveryCnt = 0;               //恢复计数时间
	device.outputState = 0;               //不允许输出
}






