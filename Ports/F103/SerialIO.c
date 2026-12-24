#include "SerialIO.h"
#include "stm32f10x.h"
#include "Delay.h"

#define SERIAL_RX_MASK (SERIAL_IO_RX_SIZE - 1U)

static volatile uint8_t  rx_head, rx_tail;
static volatile uint8_t  rx_bytes[SERIAL_IO_RX_SIZE];
static volatile uint32_t rx_times[SERIAL_IO_RX_SIZE];
static volatile uint32_t rx_errors;

void SerialIO_Init(void)
{
    GPIO_InitTypeDef gpio;
    USART_InitTypeDef uart;
    NVIC_InitTypeDef nvic;

    /* 驱动不修改全局 NVIC 分组，由 main()/板级初始化统一调用一次 NVIC_PriorityGroupConfig */
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_USART1, ENABLE);

    /* PA9 = USART1_TX 复用推挽输出 */
    gpio.GPIO_Pin = GPIO_Pin_9;
    gpio.GPIO_Mode = GPIO_Mode_AF_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &gpio);

    /* PA10 = USART1_RX 上拉输入 */
    gpio.GPIO_Pin = GPIO_Pin_10;
    gpio.GPIO_Mode = GPIO_Mode_IPU;
    gpio.GPIO_Speed = GPIO_Speed_2MHz;
    GPIO_Init(GPIOA, &gpio);

    USART_StructInit(&uart);
    uart.USART_BaudRate = SERIAL_IO_BAUDRATE;
    uart.USART_Mode = USART_Mode_Rx | USART_Mode_Tx;
    USART_Init(USART1, &uart);

    rx_head = rx_tail = 0U;
    rx_errors = 0UL;

    USART_ITConfig(USART1, USART_IT_RXNE, ENABLE);
    nvic.NVIC_IRQChannel = USART1_IRQn;
    nvic.NVIC_IRQChannelPreemptionPriority = SERIAL_IO_PREEMPT_PRIO;
    nvic.NVIC_IRQChannelSubPriority = 0;
    nvic.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&nvic);

    USART_Cmd(USART1, ENABLE);
}

void USART1_IRQHandler(void)
{
    uint32_t status = USART1->SR;
    uint8_t next, byte;
    if(!(status & (USART_SR_RXNE | USART_SR_ORE | USART_SR_NE | USART_SR_FE | USART_SR_PE))) return;
    byte = (uint8_t)USART1->DR;
    next = (uint8_t)((rx_head + 1U) & SERIAL_RX_MASK);
    if((status & (USART_SR_ORE | USART_SR_NE | USART_SR_FE | USART_SR_PE)) || next == rx_tail)
    {
        rx_errors++;
        return;
    }
    rx_times[rx_head] = Delay_GetTick();
    rx_bytes[rx_head] = byte;
    rx_head = next;
}

uint8_t SerialIO_Pop(uint8_t *byte, uint32_t *tick)
{
    if(rx_tail == rx_head || !byte || !tick) return 0U;
    *byte = rx_bytes[rx_tail];
    *tick = rx_times[rx_tail];
    rx_tail = (uint8_t)((rx_tail + 1U) & SERIAL_RX_MASK);
    return 1U;
}

uint8_t SerialIO_TrySendByte(uint8_t byte)
{
    if(USART_GetFlagStatus(USART1, USART_FLAG_TXE) == RESET) return 0U;
    USART_SendData(USART1, byte);
    return 1U;
}

uint8_t SerialIO_SendBytes(const uint8_t *data, uint16_t len)
{
    uint16_t i;
    if(!data || !len) return 0U;
    for(i = 0U; i < len; i++)
    {
        uint32_t guard = 50000UL;
        while(USART_GetFlagStatus(USART1, USART_FLAG_TXE) == RESET)
        {
            if(!guard--) return 0U;
        }
        USART_SendData(USART1, data[i]);
    }
    return 1U;
}

uint8_t SerialIO_SendText(const char *text)
{
    uint16_t len = 0U;
    if(!text) return 0U;
    while(text[len] && len < 256U) len++;
    return SerialIO_SendBytes((const uint8_t *)text, len);
}

uint32_t SerialIO_Errors(void)
{
    return rx_errors;
}
