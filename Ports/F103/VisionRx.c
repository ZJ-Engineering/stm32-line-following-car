#include "VisionRx.h"
#include "stm32f10x.h"
#include "Delay.h"

/* Single producer (IRQ), single consumer (foreground). Timestamp each byte
 * on arrival so a delayed main loop cannot label an old frame as fresh. */
#define RX_MASK 63U
static volatile uint8_t rx_head, rx_tail, rx_bytes[RX_MASK + 1U];
static volatile uint32_t rx_times[RX_MASK + 1U], rx_errors;

void VisionRx_Init(void)
{
    GPIO_InitTypeDef gpio;
    USART_InitTypeDef uart;
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_USART1, ENABLE);
    gpio.GPIO_Pin = GPIO_Pin_10;
    gpio.GPIO_Mode = GPIO_Mode_IPU;
    gpio.GPIO_Speed = GPIO_Speed_2MHz;
    GPIO_Init(GPIOA, &gpio);
    USART_StructInit(&uart);
    uart.USART_BaudRate = VISION_RX_BAUDRATE;
    uart.USART_Mode = USART_Mode_Rx;
    USART_Init(USART1, &uart);
    rx_head = rx_tail = 0;
    rx_errors = 0;
    USART_ITConfig(USART1, USART_IT_RXNE, ENABLE);
    {
        NVIC_InitTypeDef nvic;
        nvic.NVIC_IRQChannel = USART1_IRQn;
        nvic.NVIC_IRQChannelPreemptionPriority = 2;
        nvic.NVIC_IRQChannelSubPriority = 0;
        nvic.NVIC_IRQChannelCmd = ENABLE;
        NVIC_Init(&nvic);
    }
    USART_Cmd(USART1, ENABLE);
}

void USART1_IRQHandler(void)
{
    uint32_t status = USART1->SR;
    uint8_t next, byte;
    if(!(status & (USART_SR_RXNE | USART_SR_ORE | USART_SR_NE | USART_SR_FE | USART_SR_PE))) return;
    byte = (uint8_t)USART1->DR;
    next = (uint8_t)((rx_head + 1U) & RX_MASK);
    if((status & (USART_SR_ORE | USART_SR_NE | USART_SR_FE | USART_SR_PE)) || next == rx_tail)
    {
        rx_errors++;
        return;
    }
    rx_times[rx_head] = Delay_GetTick();
    rx_bytes[rx_head] = byte;
    rx_head = next;
}

uint8_t VisionRx_Pop(uint8_t *byte, uint32_t *tick)
{
    if(rx_tail == rx_head || !byte || !tick) return 0;
    *byte = rx_bytes[rx_tail];
    *tick = rx_times[rx_tail];
    rx_tail = (uint8_t)((rx_tail + 1U) & RX_MASK);
    return 1;
}

uint32_t VisionRx_Errors(void) { return rx_errors; }
