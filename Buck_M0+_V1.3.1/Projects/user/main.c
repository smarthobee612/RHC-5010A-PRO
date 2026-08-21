/**
  ******************************************************************************
  * @file    ADC/ADC_BasicExample/main.c 
  * @author  MCD Application Team
  * @version V1.4.0
  * @date    24-July-2014
  * @brief   Main program body
  ******************************************************************************
  * @attention
  *
  * <h2><center>&copy; COPYRIGHT 2014 STMicroelectronics</center></h2>
  *
  * Licensed under MCD-ST Liberty SW License Agreement V2, (the "License");
  * You may not use this file except in compliance with the License.
  * You may obtain a copy of the License at:
  *
  *        http://www.st.com/software_license_agreement_liberty_v2
  *
  * Unless required by applicable law or agreed to in writing, software 
  * distributed under the License is distributed on an "AS IS" BASIS, 
  * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
  * See the License for the specific language governing permissions and
  * limitations under the License.
  *
  ******************************************************************************
  */

/* Includes ------------------------------------------------------------------*/
#include "stm32f0xx.h"                  // Device header
#include "led.h"
#include "adc.h"
#include "timer.h"
#include "pwm.h"
#include "delay.h"
#include "oled.h"
#include "key.h"

#include "control.h"
#include "calibration.h"

#include "freeRTOS_task.h"

/* Private typedef -----------------------------------------------------------*/
/* Private define ------------------------------------------------------------*/

/* Private macro -------------------------------------------------------------*/
/* Private variables ---------------------------------------------------------*/

/* Private function prototypes -----------------------------------------------*/
static void SetSystemCLK_Config(void);
#if USE_USART_PRINTF
static void USART_Config(void);
#endif
/* Private functions ---------------------------------------------------------*/

/**
  * @brief  Main program.
  * @param  None
  * @retval None
  */
int main(void)
{
	SetSystemCLK_Config();    //滴答时钟配置
	#if USE_USART_PRINTF
	USART_Config();			  //串口初始化
	#endif 
	PWM_Config();             //PWM初始化
	PID_Config();			  //PID初始化
	ADC_Config();             //ADC初始化
	LED_Config();			  //LED初始化
	OLED_Config();            //OLED初始化
	Key_Config();             //按键初始化
	TIM3_Config();			  //定时器3初始化
	Read_CalibKey();		  //读校准模式按键
	Read_CalibData();		  //读校准数据
	TIM14_Config();			  //定时器14初始化
	
	FreeRTOS_Task_Config();   //系统任务分配
	
	for(;;) { ; }

}


/**
  * @brief  GPIO configuration
  * @param  None
  * @retval None
  */
static void SetSystemCLK_Config(void)
{
	if(SysTick_Config(48000000u / 1000)) //滴答时钟4.8MHz
	{
		while(1) {;}
	}
	NVIC_SetPriority(SysTick_IRQn, 0); //滴答时钟中断优先级0
	
}


#if USE_USART_PRINTF
/**
  * @brief Configure the USART Device
  * @param  None
  * @retval None
  */
static void USART_Config(void)
{ 
	USART_InitTypeDef	USART_InitStructure;
	NVIC_InitTypeDef	NVIC_InitStructure;
	GPIO_InitTypeDef	GPIO_InitStructure;
	
	//使能GPIOA外设时钟
	RCC_AHBPeriphClockCmd(RCC_AHBPeriph_GPIOA, ENABLE);
	//使能USART1外设时钟
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_USART1, ENABLE);
	
	//配置PA9,PA10为上拉复用
	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_9|GPIO_Pin_10;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF; //复用模式
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz; //GPIO速度
	GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_UP; //上拉模式
	GPIO_Init(GPIOA, &GPIO_InitStructure);

	GPIO_PinAFConfig(GPIOA, GPIO_PinSource9, GPIO_AF_1); //设置PA9复用USART1_Tx
	GPIO_PinAFConfig(GPIOA, GPIO_PinSource10, GPIO_AF_1); //设置PA10复用USART1_Rx
	
	/* USARTx configured as follow:
	- BaudRate = 9600 baud  
	- Word Length = 8 Bits
	- Stop Bit = 1 Stop Bit
	- Parity = No Parity
	- Hardware flow control disabled (RTS and CTS signals)
	- Receive and transmit enabled
	*/
	USART_InitStructure.USART_BaudRate = 9600; //波特率9600
	USART_InitStructure.USART_WordLength = USART_WordLength_8b; //8位
	USART_InitStructure.USART_StopBits = USART_StopBits_1; //停止位1
	USART_InitStructure.USART_Parity = USART_Parity_No; //不校验
	USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
	USART_InitStructure.USART_Mode = USART_Mode_Rx | USART_Mode_Tx; //允许Tx和Rx模式
	USART_Init(USART1, &USART_InitStructure);
	
	/* Enable the USART Interrupt */
	NVIC_InitStructure.NVIC_IRQChannel = USART1_IRQn;
	NVIC_InitStructure.NVIC_IRQChannelPriority = 3; //USART1中断优先级3
	NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
	NVIC_Init(&NVIC_InitStructure);
	
	USART_ITConfig(USART1, USART_IT_RXNE, ENABLE); //使能USART1接收中断
	USART_Cmd(USART1, ENABLE); //使能USART1
}
#endif

#ifdef  USE_FULL_ASSERT

/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t* file, uint32_t line)
{ 
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */

  /* Infinite loop */
  while (1)
  {
  }
}
#endif

/**
  * @}
  */

/**
  * @}
  */

/************************ (C) COPYRIGHT STMicroelectronics *****END OF FILE****/
