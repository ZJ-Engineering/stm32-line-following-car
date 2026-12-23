#include "stm32f10x.h"                  // Device header
#include "Timer.h"						//本文件的函数声明（Timer_Init中没有前向声明时也能编译）
#include "Key.h"						//定时中断里需要调用Key_Tick()做按键消抖

/*私有宏定义*/
#define TIMER_PSC			(7200 - 1)	//预分频器，72MHz / 7200 = 10kHz，即每毫秒计数10次
#define TIMER_COUNT_HZ		10000		//预分频后的计数频率，单位Hz

/*私有变量*/
static uint16_t Timer_Period = 1000;			//当前定时中断周期，单位ms
static volatile uint32_t Timer_Tick_ms = 0;		//系统运行的毫秒计数，由定时中断累加

/**
  * 函    数：定时中断初始化（周期1s，保持原有的使用方式）
  * 参    数：无
  * 返 回 值：无
  */
void Timer_Init(void)
{
	Timer_Init_ms(1000);			//定时周期配置为1000ms，即1s
}

/**
  * 函    数：定时中断初始化（可指定定时周期）
  * 参    数：xms 定时中断周期，单位ms，范围：1~6553
  * 返 回 值：无
  * 注意事项：按键消抖需要1ms的节拍，所以配合Key_Tick()使用时，请传入1
  */
void Timer_Init_ms(uint16_t xms)
{
	Timer_Period = xms;				//记录定时周期，中断里用它累加毫秒计数
	
	/*开启时钟*/
	RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM2, ENABLE);			//开启TIM2的时钟
	
	/*配置时钟源*/
	TIM_InternalClockConfig(TIM2);		//选择TIM2为内部时钟，若不调用此函数，TIM默认也为内部时钟
	
	/*时基单元初始化*/
	TIM_TimeBaseInitTypeDef TIM_TimeBaseInitStructure;				//定义结构体变量
	TIM_TimeBaseInitStructure.TIM_ClockDivision = TIM_CKD_DIV1;		//时钟分频，选择不分频，此参数用于配置滤波器时钟，不影响时基单元功能
	TIM_TimeBaseInitStructure.TIM_CounterMode = TIM_CounterMode_Up;	//计数器模式，选择向上计数
	TIM_TimeBaseInitStructure.TIM_Period = TIMER_COUNT_HZ / 1000 * xms - 1;
																//计数周期，即ARR的值，10kHz计数下xms毫秒需要计数10*xms次
	TIM_TimeBaseInitStructure.TIM_Prescaler = TIMER_PSC;			//预分频器，即PSC的值
	TIM_TimeBaseInitStructure.TIM_RepetitionCounter = 0;			//重复计数器，高级定时器才会用到
	TIM_TimeBaseInit(TIM2, &TIM_TimeBaseInitStructure);				//将结构体变量交给TIM_TimeBaseInit，配置TIM2的时基单元	
	
	/*中断输出配置*/
	TIM_ClearFlag(TIM2, TIM_FLAG_Update);						//清除定时器更新标志位
																//TIM_TimeBaseInit函数末尾，手动产生了更新事件
																//若不清除此标志位，则开启中断后，会立刻进入一次中断
																//如果不介意此问题，则不清除此标志位也可
	
	TIM_ITConfig(TIM2, TIM_IT_Update, ENABLE);					//开启TIM2的更新中断
	
	/*NVIC中断分组*/
	NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);				//配置NVIC为分组2
																//即抢占优先级范围：0~3，响应优先级范围：0~3
																//此分组配置在整个工程中仅需调用一次
																//若有多个中断，可以把此代码放在main函数内，while循环之前
																//若调用多次配置分组的代码，则后执行的配置会覆盖先执行的配置
	
	/*NVIC配置*/
	NVIC_InitTypeDef NVIC_InitStructure;						//定义结构体变量
	NVIC_InitStructure.NVIC_IRQChannel = TIM2_IRQn;				//选择配置NVIC的TIM2线
	NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;				//指定NVIC线路使能
	NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 2;	//指定NVIC线路的抢占优先级为2
	NVIC_InitStructure.NVIC_IRQChannelSubPriority = 1;			//指定NVIC线路的响应优先级为1
	NVIC_Init(&NVIC_InitStructure);								//将结构体变量交给NVIC_Init，配置NVIC外设
	
	/*TIM使能*/
	TIM_Cmd(TIM2, ENABLE);			//使能TIM2，定时器开始运行
}

/**
  * 函    数：获取系统运行的毫秒计数
  * 参    数：无
  * 返 回 值：从定时中断开始运行时起，累加出来的毫秒数
  * 注意事项：配合定时中断可以实现非阻塞延时
  *           例如：if (Timer_GetTick_ms() - LastTime >= 500) { LastTime += 500; ... }
  */
uint32_t Timer_GetTick_ms(void)
{
	return Timer_Tick_ms;			//读取毫秒计数，变量由volatile修饰，读到的是中断更新后的最新值
}

/**
  * 函    数：TIM2中断函数
  * 参    数：无
  * 返 回 值：无
  * 注意事项：函数名必须与启动文件startup_stm32f10x_md.s里的中断向量名完全一致
  *           否则中断函数不会被调用
  *           中断函数不需要在Timer.h中声明，也不要被其他文件调用
  */
void TIM2_IRQHandler(void)
{
	if (TIM_GetITStatus(TIM2, TIM_IT_Update) == SET)		//判断是否是TIM2的更新中断
	{
		/*1. 累加毫秒计数，主循环里可用Timer_GetTick_ms()读取*/
		Timer_Tick_ms += Timer_Period;
		
		/*2. 按键消抖扫描，要求定时中断周期为1ms（即Timer_Init_ms(1)）*/
		Key_Tick();
		
		/*3. 清除中断标志位，否则退出中断后会立刻再次进入中断*/
		TIM_ClearITPendingBit(TIM2, TIM_IT_Update);
	}
}
