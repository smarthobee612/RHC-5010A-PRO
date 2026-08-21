// ...existing code...
#include "adc.h"
#include "delay.h"
#include "calibration.h"

_uADC_Type	power;

/**
  * @brief  ADC1 configuration
  * @param  None
  * @retval None
  */
void ADC_Config(void)
{
    ADC_InitTypeDef     ADC_InitStructure;
    GPIO_InitTypeDef    GPIO_InitStructure;
    DMA_InitTypeDef		DMA_InitStructure;
    
    /* ADC1 DeInit */  
    ADC_DeInit(ADC1);

    /* GPIOA Periph clock enable */
    RCC_AHBPeriphClockCmd(RCC_AHBPeriph_GPIOA, ENABLE);

    /* ADC1 Periph clock enable */
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_ADC1, ENABLE);
    ADC_ClockModeConfig(ADC1, ADC_ClockMode_SynClkDiv4);
    
     /* DMA1 clock enable */
    RCC_AHBPeriphClockCmd(RCC_AHBPeriph_DMA1 , ENABLE);
    
    /* TIM1 Periph clock enable */
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM3 , ENABLE);

    /* Configure ADC channel1、channel2 and channel3 as analog input */
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_1 | GPIO_Pin_2 | GPIO_Pin_3;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AN;
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    /* DMA1 Channel1 Config */
    DMA_DeInit(DMA1_Channel1);
    DMA_InitStructure.DMA_PeripheralBaseAddr	= (uint32_t)ADC1_DR_ADDRESS;
    DMA_InitStructure.DMA_MemoryBaseAddr		= (uint32_t)&power.channel[0];
    DMA_InitStructure.DMA_DIR					= DMA_DIR_PeripheralSRC;
    DMA_InitStructure.DMA_BufferSize			= 3;
    DMA_InitStructure.DMA_PeripheralInc			= DMA_PeripheralInc_Disable;
    DMA_InitStructure.DMA_MemoryInc				= DMA_MemoryInc_Enable;
    DMA_InitStructure.DMA_PeripheralDataSize	= DMA_PeripheralDataSize_HalfWord;
    DMA_InitStructure.DMA_MemoryDataSize		= DMA_MemoryDataSize_HalfWord;
    DMA_InitStructure.DMA_Mode					= DMA_Mode_Circular;
    DMA_InitStructure.DMA_Priority				= DMA_Priority_High;
    DMA_InitStructure.DMA_M2M					= DMA_M2M_Disable;
    DMA_Init(DMA1_Channel1, &DMA_InitStructure);
    DMA_Cmd(DMA1_Channel1, ENABLE);
    
    /* Initialize ADC structure */
    ADC_StructInit(&ADC_InitStructure);
    /* Configure the ADC1 in continuous mode withe a resolution equal to 12 bits  */
    ADC_InitStructure.ADC_Resolution			= ADC_Resolution_12b;
    ADC_InitStructure.ADC_ContinuousConvMode	= ENABLE;
    ADC_InitStructure.ADC_ExternalTrigConvEdge	= ADC_ExternalTrigConvEdge_Falling;
    ADC_InitStructure.ADC_ExternalTrigConv		= ADC_ExternalTrigConv_T1_CC4;
    ADC_InitStructure.ADC_DataAlign				= ADC_DataAlign_Right;
    ADC_InitStructure.ADC_ScanDirection			= ADC_ScanDirection_Upward;
    ADC_Init(ADC1, &ADC_InitStructure); 
    
    ADC_OverrunModeCmd(ADC1, ENABLE); 

    ADC_ChannelConfig(ADC1, ADC_Channel_1, ADC_SampleTime_7_5Cycles);	//输入电压
    ADC_ChannelConfig(ADC1, ADC_Channel_2, ADC_SampleTime_7_5Cycles);	//输出电流
    ADC_ChannelConfig(ADC1, ADC_Channel_3, ADC_SampleTime_7_5Cycles);	//输出电压
    
    /* ADC Calibration */
    ADC_GetCalibrationFactor(ADC1);

    /* ADC DMA request in circular mode */
    ADC_DMARequestModeConfig(ADC1, ADC_DMAMode_Circular);

    /* Enable ADC_DMA */
    ADC_DMACmd(ADC1, ENABLE);  

    /* Enable the ADC peripheral */
    ADC_Cmd(ADC1, ENABLE);     

    /* Wait the ADRDY flag */
    while(!ADC_GetFlagStatus(ADC1, ADC_FLAG_ADRDY)); 

    /* ADC1 regular Software Start Conv */ 
    ADC_StartOfConversion(ADC1);
}

/**
  * @brief  ADC sample aggregation: 使用环形缓冲 + 运行和(running sum)替代数组整体移动，提高性能
  * @param  None
  * @retval None
  */
void ADC_GetNewSample(void)
{
    // 此函数仅用于输入输出的保护和显示

    #if 1
    static uint16_t idx = 0;
    static uint32_t sum[3] = {0,0,0};
    static uint8_t init = 0;
    uint16_t new0, new1, new2;
    uint16_t old0 = 0, old1 = 0, old2 = 0;
    uint8_t i;

    // 从 DMA 缓冲区读取最新值，短暂禁中断以避免竞态（半字被更新）
    __disable_irq();
    new0 = power.channel[0]; //PA1->输入电压
    new1 = power.channel[1]; //PA2->输出电流
    new2 = power.channel[2]; //PA3->输出电压
    __enable_irq();

    if(!init)
    {
        // 首次运行：用第一个样本填充缓冲区并初始化和
        for(i = 0; i < PW_ADC_SAMPLE_LEN; i++)
        {
            power.inV[i]  = new0;
            power.outI[i] = new1;
            power.outV[i] = new2;
            sum[0] += new0;
            sum[1] += new1;
            sum[2] += new2;
        }
        init = 1;
        idx = 0;
    }
    else
    {
        // 环形缓冲：减去旧值，写入新值，更新和
        old0 = power.inV[idx];
        old1 = power.outI[idx];
        old2 = power.outV[idx];

        sum[0] -= old0;
        sum[1] -= old1;
        sum[2] -= old2;

        power.inV[idx]  = new0;
        power.outI[idx] = new1;
        power.outV[idx] = new2;

        sum[0] += new0;
        sum[1] += new1;
        sum[2] += new2;

        idx++;
        if(idx >= PW_ADC_SAMPLE_LEN) idx = 0;
    }

    // 计算平均并应用校准系数（仅此处使用浮点）
    power.Vi = ((float)sum[0] / (float)PW_ADC_SAMPLE_LEN) * calib.viRatio;
    power.Io = (((float)sum[1] / (float)PW_ADC_SAMPLE_LEN) - calib.ioZero) * calib.ioRatio;
    power.Vo = ((float)sum[2] / (float)PW_ADC_SAMPLE_LEN) * calib.voRatio;

    #endif

    // 防止输出负电流显示
    if(power.Io < 0.0f)
    {
        power.Io = 0.0f;
    }

    // 线损耗补偿，补偿显示值
    power.Vo -= power.Io * 0.025f;

    // 防止输出负电压显示
    if(power.Vo < 0.0f)
    {
        power.Vo = 0.0f;
    }
}
// ...existing code...



//#include "adc.h"
//#include "delay.h"
//#include "calibration.h"

//_uADC_Type	power;

///**
//  * @brief  ADC1 configuration
//  * @param  None
//  * @retval None
//  */
//void ADC_Config(void)
//{
//	ADC_InitTypeDef     ADC_InitStructure;
//	GPIO_InitTypeDef    GPIO_InitStructure;
//	DMA_InitTypeDef		DMA_InitStructure;
//	
//	/* ADC1 DeInit */  
//	ADC_DeInit(ADC1);

//	/* GPIOA Periph clock enable */
//	RCC_AHBPeriphClockCmd(RCC_AHBPeriph_GPIOA, ENABLE);

//	/* ADC1 Periph clock enable */
//	RCC_APB2PeriphClockCmd(RCC_APB2Periph_ADC1, ENABLE);
//	ADC_ClockModeConfig(ADC1, ADC_ClockMode_SynClkDiv4);
//	
//	 /* DMA1 clock enable */
//	RCC_AHBPeriphClockCmd(RCC_AHBPeriph_DMA1 , ENABLE);
//	
//	/* TIM1 Periph clock enable */
//	RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM3 , ENABLE);

//	/* Configure ADC channel1、channel2 and channel3 as analog input */
//	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_1 | GPIO_Pin_2 | GPIO_Pin_3;
//	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AN;
//	GPIO_Init(GPIOA, &GPIO_InitStructure);

//	/* DMA1 Channel1 Config */
//	DMA_DeInit(DMA1_Channel1);
//	DMA_InitStructure.DMA_PeripheralBaseAddr	= (uint32_t)ADC1_DR_ADDRESS;
//	DMA_InitStructure.DMA_MemoryBaseAddr		= (uint32_t)&power.channel[0];
//	DMA_InitStructure.DMA_DIR					= DMA_DIR_PeripheralSRC;
//	DMA_InitStructure.DMA_BufferSize			= 3;
//	DMA_InitStructure.DMA_PeripheralInc			= DMA_PeripheralInc_Disable;
//	DMA_InitStructure.DMA_MemoryInc				= DMA_MemoryInc_Enable;
//	DMA_InitStructure.DMA_PeripheralDataSize	= DMA_PeripheralDataSize_HalfWord;
//	DMA_InitStructure.DMA_MemoryDataSize		= DMA_MemoryDataSize_HalfWord;
//	DMA_InitStructure.DMA_Mode					= DMA_Mode_Circular;
//	DMA_InitStructure.DMA_Priority				= DMA_Priority_High;
//	DMA_InitStructure.DMA_M2M					= DMA_M2M_Disable;
//	DMA_Init(DMA1_Channel1, &DMA_InitStructure);
//	DMA_Cmd(DMA1_Channel1, ENABLE);
//	
//	/* Initialize ADC structure */
//	ADC_StructInit(&ADC_InitStructure);
//	/* Configure the ADC1 in continuous mode withe a resolution equal to 12 bits  */
//	ADC_InitStructure.ADC_Resolution			= ADC_Resolution_12b;
//	ADC_InitStructure.ADC_ContinuousConvMode	= ENABLE;
//	ADC_InitStructure.ADC_ExternalTrigConvEdge	= ADC_ExternalTrigConvEdge_Falling;
//	ADC_InitStructure.ADC_ExternalTrigConv		= ADC_ExternalTrigConv_T1_CC4;
//	ADC_InitStructure.ADC_DataAlign				= ADC_DataAlign_Right;
//	ADC_InitStructure.ADC_ScanDirection			= ADC_ScanDirection_Upward;
//	ADC_Init(ADC1, &ADC_InitStructure); 
//	
//	ADC_OverrunModeCmd(ADC1, ENABLE); 

//	ADC_ChannelConfig(ADC1, ADC_Channel_1, ADC_SampleTime_7_5Cycles);	//输入电压
//	ADC_ChannelConfig(ADC1, ADC_Channel_2, ADC_SampleTime_7_5Cycles);	//输出电流
//	ADC_ChannelConfig(ADC1, ADC_Channel_3, ADC_SampleTime_7_5Cycles);	//输出电压
//	
//	/* ADC Calibration */
//	ADC_GetCalibrationFactor(ADC1);

//	/* ADC DMA request in circular mode */
//	ADC_DMARequestModeConfig(ADC1, ADC_DMAMode_Circular);

//	/* Enable ADC_DMA */
//	ADC_DMACmd(ADC1, ENABLE);  

//	/* Enable the ADC peripheral */
//	ADC_Cmd(ADC1, ENABLE);     

//	/* Wait the ADRDY flag */
//	while(!ADC_GetFlagStatus(ADC1, ADC_FLAG_ADRDY)); 

//	/* ADC1 regular Software Start Conv */ 
//	ADC_StartOfConversion(ADC1);
//}

///**
//  * @brief  This function is...
//  * @param  None
//  * @retval None
//  */
//void ADC_GetNewSample(void)
//{
//	//此函数仅用于输入输出的保护和显示,不用于PID控制输出
//	
//	#if 1
//	uint16_t i;
//	float sum[3]={0.0f,0.0f,0.0f};
//	
//	//平均值计算
//	for(i=PW_ADC_SAMPLE_LEN-1; i>0; i--)
//	{
//		power.inV[i]  = power.inV[i-1];
//		power.outI[i] = power.outI[i-1];
//		power.outV[i] = power.outV[i-1];
//		sum[0] += power.inV[i];
//		sum[1] += power.outI[i];
//		sum[2] += power.outV[i];
//	}
//	
//	power.inV[0]  = power.channel[0]; //PA1->输入电压
//	power.outI[0] = power.channel[1]; //PA2->输出电流
//	power.outV[0] = power.channel[2]; //PA3->输出电压
//	sum[0] += power.inV[0];
//	sum[1] += power.outI[0];
//	sum[2] += power.outV[0];
//	
//	power.Vi = (sum[0] / PW_ADC_SAMPLE_LEN) * calib.viRatio;
//	power.Io = (sum[1] / PW_ADC_SAMPLE_LEN - calib.ioZero) * calib.ioRatio;
//	power.Vo = (sum[2] / PW_ADC_SAMPLE_LEN) * calib.voRatio;

//	#endif
//	
//	#if 0
//	float toV[3]={0.0f,0.0f,0.0f};
//	
//	toV[0] = power.channel[0] * calib.viRatio;
//	toV[1] = (power.channel[1] - calib.ioZero) * calib.voRatio;
//	toV[2] = power.channel[2] * calib.voRatio;
//	
//	
//	power.Vi = 0.8f*power.Vi + 0.2f*toV[0];
//	power.Io = 0.8f*power.Io + 0.2f*toV[1];
//	power.Vo = 0.8f*power.Vo + 0.2f*toV[2];
//	#endif
//	
//	//输出电流限制，避免出现负值；
//	if(power.Io<0)
//	{
//		power.Io = 0;
//	}
//	
//	//线损耗显示补偿
//	power.Vo -= power.Io * 0.025f;
//	//power.Io += power.Io + 0.02f;
//	
//	//输出电压，避免出现负值；
//	if(power.Vo<0) power.Vo = 0;
//	if(power.Io<0) power.Io = 0;
//}











