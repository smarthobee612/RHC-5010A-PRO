
// ...existing code...
#include "freeRTOS_task.h"
#include "adc.h"
#include "led.h"
#include "key.h"
#include "oled.h"
#include "pwm.h"
#include "pid.h"

#include "control.h"
#include "calibration.h"

#include "FreeRTOS.h"
#include "task.h"

// cursor helpers implemented in oled.c
extern void OLED_DrawCursorAtChar(uint8_t x, uint8_t y, uint8_t charPos);
extern void OLED_ClearCursorAtChar(uint8_t x, uint8_t y, uint8_t charPos);

static float displayThreshold(void)
{
    float th = ec11.step * 0.5f;
    if(th < 0.001f) th = 0.001f;
    return th;
}


/* Private variables ---------------------------------------------------------*/
uint8_t set_step_flag='>';
/* Private function prototypes -----------------------------------------------*/
/* Private functions ---------------------------------------------------------*/


/**
  * @brief  This function is 显示任务
  * @param  None
  * @retval None
  */
void myDisplayTask(void * pvParameters)
{
    //初始化显示值
    float t_v=0.0f;
    float t_i=0.0f;
    uint8_t ec_cnt=0;

    // 上次显示值，避免无谓刷新
    static float prev_v = -1.0f;
    static float prev_i = -1.0f;
    static uint8_t prev_trigDis = 0;
    static int prev_cursor_pos = -1;
    static int prev_cursor_vi = -1;

    const TickType_t delay50 = pdMS_TO_TICKS(50);

    for(;;)
    {
        // 缓存只读全局以减少多次内存访问
        float curVo = power.Vo;
        float curIo = power.Io;
        uint8_t curTrig = ec11.trigDis;
        uint8_t curActive = ec11.active;
        uint8_t curSetVI = ec11.set_vi;

        t_v = curVo;
        t_i = curIo;

        // 立即显示触发，仅在触发位变化时更新指示符,存在bug
        if(curTrig != 0 && curTrig != prev_trigDis)
        {
            // 只在触发发生变化时更新单位指示，避免频繁绘制
            if(curSetVI != 0)
            {	//设置电压
                OLED_ShowChar(X_UNIT+8, Y_VO, set_step_flag, 16);
                OLED_ShowChar(X_UNIT+8, Y_IO, ' ', 16);
								curTrig = 0;
            }
            else
            {	//设置电流
                OLED_ShowChar(X_UNIT+8, Y_VO, ' ', 16);
                OLED_ShowChar(X_UNIT+8, Y_IO, set_step_flag, 16);
								curTrig = 0;
            }
						
        }
        prev_trigDis = curTrig;

        // 编码器旋转期间显示设置值，计数并自动清除 active 标志
        if(curActive != 0)
        {
            if(curSetVI != 0)
            {	//设置电压
                t_v = ec11.set_v;
            }
            else
            {	//设置电流
                t_i = ec11.set_i;
            }

            ec_cnt++;
            if(ec_cnt > 5) //约5*50ms显示一次设置值
            {
                ec_cnt = 0;
                ec11.active = false;
            }
        }

        // 不输出时显示设置值
        if(device.outputState == 0)
        {
            t_v = ec11.set_v;
            t_i = ec11.set_i;
        }

        // 只有在显示值明显变化时才刷新 OLED，减少绘制开销
        float th = displayThreshold();
        if( ( (t_v - prev_v) > th ) || ( (prev_v - t_v) > th ) ||
            ( (t_i - prev_i) > th ) || ( (prev_i - t_i) > th ) )
        {
            OLED_ShowVI(t_v, t_i); //刷新电压电流值
            prev_v = t_v;
            prev_i = t_i;

            // 清除上一次绘制的光标（如果有）
            if(prev_cursor_pos >= 0)
            {
                if(prev_cursor_vi)
                    OLED_ClearCursorAtChar(X_VO, Y_VO, prev_cursor_pos);
                else
                    OLED_ClearCursorAtChar(X_IO, Y_IO, prev_cursor_pos);
                prev_cursor_pos = -1;
                prev_cursor_vi = -1;
            }

            // 在当前设置项下方绘制光标，便于提示正在调整的位
            if(ec11.trigDis || ec11.active)
            {
                int pos = 0;
                if(ec11.step >= 1.0f) pos = 0;
                else if(ec11.step >= 0.1f) pos = 1;
                else if(ec11.step >= 0.01f) pos = 2;
                else pos = 3;

                if(ec11.set_vi)
                {
                    OLED_DrawCursorAtChar(X_VO, Y_VO, pos);
                    prev_cursor_vi = 1;
                }
                else
                {
                    OLED_DrawCursorAtChar(X_IO, Y_IO, pos);
                    prev_cursor_vi = 0;
                }
                prev_cursor_pos = pos;
            }
        }

        vTaskDelay(delay50); //延时50ms
    }
}

/**
  * @brief  This function is 按键输入任务
  * @param  None
  * @retval None
  */
void myInputTask(void * pvParameters)
{
    uint8_t keyCode=0;
    const TickType_t delay5 = pdMS_TO_TICKS(5);

    for(;;)
    {
        ADC_GetNewSample(); //ADC显示滤波
        keyCode = Key_Scan(); //按键扫描
        if(keyCode!=0) //按键输入有效,打开蜂鸣器
        {
            BUZZER_ON;
        }

        // 使用明确分支结构，保留原逻辑
        if(keyCode == KEY_OUT_FLAG)
        {
            device.outputState = 1 - device.outputState; //切换输出状态
            if(device.outputState) //打开输出
            {
                LED_OUT_ON;
                device.recoveryCnt = 0;
            }
            else //关闭输出
            {
                PWM_Stop();
                LED_OUT_OFF;
                LED_CV_CC_OFF;
            }
        }
        else if(keyCode == KEY_VI_FLAG)
        {
            ec11.set_vi = 1 - ec11.set_vi; //切换电压/电流设置
            ec11.trigDis = true;
        }
        else if(keyCode == KEY_RANGE_FLAG)
        {
            // 四档步进循环：1.0 -> 0.1 -> 0.01 -> 0.001 -> 1.0
            const float steps[] = {1.0f, 0.1f, 0.01f, 0.001f};
            int idx = 0;
            for(int i=0;i<4;i++) { if(ec11.step == steps[i]) { idx = i; break; } }
            idx = (idx + 1) % 4;
            ec11.step = steps[idx];
            // set_step_flag 显示当前档位索引（1..4），用于快速视觉提示
            set_step_flag = '1' + idx; // '1','2','3','4'
            ec11.trigDis = true;
        }

        vTaskDelay(delay5); //延时5ms
    }
}

/**
  * @brief  This function is PID控制
  * @param  None
  * @retval None
  */
void myControlTask(void)
{

    float fb_io=0.0f;
    float fb_vo=0.0f;
    //float fb_w=0.0f;

    //缓存部分值，减少多次全局访问
    if(device.outputState != 0)
    {
        // 输入/输出保护状态快速判断（用局部变量减少读写）
        device.iovp = (power.Vi > PW_VOLTAGV_IN_MAX) ? 1 : 0;  //输入过压保护
        device.iuvp = (power.Vi < PW_VOLTAGV_IN_MIN) ? 1 : 0;  //输入欠压保护
        device.oocp = (power.Io > PW_CURRENT_OUT_MAX) ? 1 : 0; //输出过流保护；
        device.oovp = (power.Vo > (PW_VOLTAGV_OUT_MAX + 0.5f)) ? 1 : 0; //输出过压保护

        // 故障触发停机保护
        if(device.iovp || device.iuvp || device.oocp || device.oovp)
        {
            PWM_Stop();
            device.recoveryCnt = 0;
            LED_OUT_OFF;
            LED_CV_CC_OFF;
            return; // 立即返回，减少后续计算
        }
        else
        {
            // 故障倒计时恢复（用三元操作保持原逻辑）
            device.recoveryCnt = (device.recoveryCnt > device.faultTime) ? device.recoveryCnt : device.recoveryCnt + 1;
        }

        // 读取并计算实际电流/电压到局部变量（减少结构成员多次访问）
        fb_io = ((float)power.channel[1] - calib.ioZero) * calib.ioRatio;
        fb_vo = power.channel[2] * calib.voRatio;

        // 限制边界，避免负值带来后续计算异常
				// 电流补偿2026.1.2
				//fb_io -= (fb_vo * 0.025f); //输出线损补偿，默认0.025
        //if(fb_io < 0.0f) fb_io = 0.0f;
				
				//电压补偿
        fb_vo -= (fb_io * 0.025f); //输出线损补偿，默认0.025
        if(fb_vo < 0.0f) fb_vo = 0.0f;

        if(device.recoveryCnt == device.faultTime)
        {
            pidClear(&vPID);
            pidClear(&iPID);
            device.controlPWM = 0;
            PWM_Start();
            PWM_Update(device.controlPWM);
            LED_OUT_ON;
        }

        if(device.recoveryCnt >= device.faultTime)
        {
            // 使用局部变量存储计算结果，最后一次性写回 device.controlPWM
            float newPWM = device.controlPWM;

            if(device.controlMode == CV_MODE)
            {
                newPWM = pidUpdate(&vPID, vPID.desired, fb_vo);
                iPID.outLast1 = newPWM;
                device.controlMode = (fb_io < iPID.desired) ? CV_MODE : CC_MODE;
                LED_CV_ON;
            }
            else
            {
                newPWM = pidUpdate(&iPID, iPID.desired, fb_io);
                vPID.outLast1 = newPWM;
                device.controlMode = (fb_vo > vPID.desired) ? CV_MODE : CC_MODE;
                LED_CC_ON;
            }

            // 更新 PWM
            device.controlPWM = newPWM;
            PWM_Update(device.controlPWM);
        }
    }
}
// ...existing code...
void FreeRTOS_Task_Config(void)
{

    taskENTER_CRITICAL();
    xTaskCreate(myDisplayTask, "MYDISPLAYTASK", 128, NULL, 1, NULL);
    xTaskCreate(myInputTask, "MYINPUTASK", 128, NULL, 2, NULL);
//	pps = xPortGetFreeHeapSize(); //查看剩余堆栈大小
    taskEXIT_CRITICAL();

    /* Start scheduler */
    vTaskStartScheduler();
}

//----------------------1----------------------------------
//-------------------------------------------
//#include "freeRTOS_task.h"
//#include "adc.h"
//#include "led.h"
//#include "key.h"
//#include "oled.h"
//#include "pwm.h"
//#include "pid.h"

//#include "control.h"
//#include "calibration.h"


///* Private variables ---------------------------------------------------------*/
//uint8_t set_step_flag='>';
///* Private function prototypes -----------------------------------------------*/
///* Private functions ---------------------------------------------------------*/


///**
//  * @brief  This function is 显示任务
//  * @param  None
//  * @retval None
//  */
//void myDisplayTask(void * pvParameters)
//{
//	float t_v=0.0f;
//	float t_i=0.0f;
//	uint8_t ec_cnt=0;
//	
//	for(;;)
//	{
//		t_v = power.Vo;
//		t_i = power.Io;
//		if(ec11.trigDis!=false) //立即显示
//		{
//			ec11.trigDis = false;
//			if(ec11.set_vi!=0)
//			{	//设置电压
//				OLED_ShowChar(X_UNIT+8, Y_VO, set_step_flag, 16);
//				OLED_ShowChar(X_UNIT+8, Y_IO, ' ', 16);
//			}
//			else
//			{	//设置电流
//				OLED_ShowChar(X_UNIT+8, Y_VO, ' ', 16);
//				OLED_ShowChar(X_UNIT+8, Y_IO, set_step_flag, 16);
//			}
//		}
//		
//		if(ec11.active!=false) //编码器在旋转
//		{
//			if(ec11.set_vi!=0)
//			{	//设置电压
//				t_v = ec11.set_v;
//			}
//			else
//			{	//设置电流
//				t_i = ec11.set_i;
//			}
//			
//			ec_cnt++;
//			if(ec_cnt>5) //约5*50ms显示一次设置值
//			{
//				ec_cnt = 0;
//				ec11.active = false;
//			}
//		}
//		
//		if(device.outputState==0) //不打开输出时显示设置值
//		{
//			t_v = ec11.set_v;
//			t_i = ec11.set_i;
//		}
//		
//		OLED_ShowVI(t_v, t_i); //更显电压电流值
//		
//		vTaskDelay(50); //延时50ms
//	}
//}

///**
//  * @brief  This function is 按键输入任务
//  * @param  None
//  * @retval None
//  */
//void myInputTask(void * pvParameters)
//{
//	uint8_t keyCode=0;
//	
//	for(;;)
//	{
//		ADC_GetNewSample(); //ADC显示滤波
//		keyCode = Key_Scan(); //按键扫描
//		if(keyCode!=0) //按键输入有效,打开蜂鸣器
//		{
//			BUZZER_ON;
//		}
//		
//		//输出按键有效
//		if(keyCode==KEY_OUT_FLAG)
//		{
//			device.outputState = 1-device.outputState; //设备初始值为0，赋值后状态为1；
//			if(device.outputState) //打开输出
//			{
//				LED_OUT_ON;
//				device.recoveryCnt = 0;
//			}
//			else //关闭输出
//			{
//				PWM_Stop();
//				LED_OUT_OFF;
//				LED_CV_CC_OFF;
//			}
//		}
//		//电压电流切换
//		else if(keyCode==KEY_VI_FLAG)
//		{
//			ec11.set_vi = 1 - ec11.set_vi; //1=电压设置,0=电流设置
//			ec11.trigDis = true;
//		}
//		//设置步进切换
//		else if(keyCode==KEY_RANGE_FLAG)
//		{
//			//标记1.0步进
//			if(ec11.step==0.1f)
//			{
//				ec11.step = 1.0f;
//				set_step_flag = '<';
//			}
//			//标记0.1步进
//			else
//			{
//				ec11.step = 0.1f;
//				set_step_flag = '>';
//			}
//			ec11.trigDis = true;
//		}
//		
//		vTaskDelay(5); //延时5ms
//	}
//}

///**
//  * @brief  This function is PID控制
//  * @param  None
//  * @retval None
//  */
//void myControlTask(void)
//{
//	
//	float fb_io=0.0f;
//	float fb_vo=0.0f;
//	float fb_w=0.0f;
//	
//	//打开输出
//	if(device.outputState!=0)
//	{
//		device.iovp = (power.Vi>PW_VOLTAGV_IN_MAX)?1:0;  //输入过压保护
//		device.iuvp = (power.Vi<PW_VOLTAGV_IN_MIN)?1:0;  //输入欠压保护
//		device.oocp = (power.Io>PW_CURRENT_OUT_MAX)?1:0; //输出过流保护
//		device.oovp = (power.Vo>(PW_VOLTAGV_OUT_MAX+0.5f))?1:0; //输出过压保护
//		
//		//故障触发停机保护
//    if(device.iovp||device.iuvp||device.oocp||device.oovp) //任意项满足就出发保护
//		{
//			PWM_Stop();
//			device.recoveryCnt = 0;
//			LED_OUT_OFF;
//			LED_CV_CC_OFF;
//		}
//		else
//		{	//故障倒计时恢复
//			device.recoveryCnt = (device.recoveryCnt>device.faultTime)?device.recoveryCnt:device.recoveryCnt+1;
//		}
//	
//		//计算实际电流
//		fb_io = ((float)power.channel[1] - calib.ioZero) * calib.ioRatio;
//		//计算实际电压
//		fb_vo = power.channel[2] * calib.voRatio;
//		//电流限制,因为电流有零点校准,避免计算出现负值
//		if(fb_io<0)
//		{
//			fb_io = 0;
//		}
//		//大电流补偿电压,大电流时通过比例法补偿线损电压,避免计算出现负值
//		fb_vo -= (fb_io * 0.025f);
//		
//		if(fb_vo<0)
//		{
//			fb_vo = 0;
//		}
//		
//		#if 1 //过载保护，0默认关闭
//		//过功率保护
//		fb_w = fb_vo*fb_io;
//		if(fb_w>250.0f)
//		{
//			PWM_Stop();
//			device.recoveryCnt = 0;
//			LED_OUT_OFF;
//			LED_CV_CC_OFF;
//		}
//		#endif

//		if(device.recoveryCnt==device.faultTime) //打开/恢复PWM波形输出
//		{
//			pidClear(&vPID); //清除PID运算变量
//			pidClear(&iPID); //清除PID运算变量
//			device.controlPWM = 0; //设置占空比0%
//			PWM_Start(); //允许PWM输出
//			PWM_Update(device.controlPWM); //更新PWM
//			LED_OUT_ON; //点亮输出指示灯
//		}
//	
//		if(device.recoveryCnt>=device.faultTime)
//		{
//			//CV模式
//			if(device.controlMode==CV_MODE)
//			{
//					device.controlPWM = pidUpdate(&vPID, vPID.desired, fb_vo);	//电压环PID计算增量值				
//					iPID.outLast1 = device.controlPWM; //当前PWM给电流环,切换电流环时加快电流环调节,也避免PWM突变引起输出失调
//					device.controlMode = (fb_io<iPID.desired)?CV_MODE:CC_MODE; //输出过流就切换CC模式
//					LED_CV_ON;
//			}
//			//CC模式，存在CC闪动bug待修复
//			else
//			{
//					device.controlPWM = pidUpdate(&iPID, iPID.desired, fb_io);	//电流环PID计算增量值
//					vPID.outLast1 = device.controlPWM; //当前PWM给电压环,切换电压环时加快电压环调节,也避免PWM突变引起输出失调
//					device.controlMode = (fb_vo>vPID.desired+0.05f)?CV_MODE:CC_MODE; //输出过压就切换CV模式，增加0.05A缓冲
//					LED_CC_ON;
//			}
//			
//			//更新PWM
//			PWM_Update(device.controlPWM);
//		}
//	}
//}

///**
//  * @brief  This function is freeRTOS task configuration.
//  * @param  None
//  * @retval None
//  */
////uint32_t pps=0;
//void FreeRTOS_Task_Config(void)
//{

//	taskENTER_CRITICAL();
//	xTaskCreate(myDisplayTask, "MYDISPLAYTASK", 128, NULL, 1, NULL);
//	xTaskCreate(myInputTask, "MYINPUTASK", 128, NULL, 2, NULL);
////	pps = xPortGetFreeHeapSize(); //查看剩余堆栈大小
//	taskEXIT_CRITICAL();
//	
//	/* Start scheduler */
//	vTaskStartScheduler();
//}

