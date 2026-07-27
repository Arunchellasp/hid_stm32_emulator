
#ifndef OS_STM32_CORE_H
#define OS_STM32_CORE_H

//
//~ rsb: GPIO
//

typedef struct OS_Gpio OS_Gpio;
struct OS_Gpio
{
	GPIO_TypeDef *port;
    i32 pin;
};

#define stm32_gpio(name) (u32 *)(name##_GPIO_Port), (i32)(name##_Pin)
internal inline void
os_gpio_init(OS_Gpio *gpio, u32 *port, i32 pin)
{
	Assert(gpio != 0);
	gpio->port = (GPIO_TypeDef *)port;
	gpio->pin = pin;
}

internal inline void
os_gpio_write(OS_Gpio *gpio, b32 val)
{
	HAL_GPIO_WritePin(gpio->port, gpio->pin, (val == 0) ? GPIO_PIN_RESET : GPIO_PIN_SET);
}

internal inline b32
os_gpio_read(OS_Gpio *gpio)
{
	b32 result = HAL_GPIO_ReadPin(gpio->port, gpio->pin);
	return result;
}

internal inline void
os_gpio_toggle(OS_Gpio *gpio)
{
	HAL_GPIO_TogglePin(gpio->port, gpio->pin);
}

//
//~ rsb: Uart
//

typedef struct OS_Uart OS_Uart;
struct OS_Uart
{
	UART_HandleTypeDef *handle;
    u16 timeout;
};

internal inline void 
os_uart_init(OS_Uart *uart, UART_HandleTypeDef *handle, u16 timeout)
{
	Assert(uart != 0);
    uart->handle = handle;
    uart->timeout = timeout;
}

internal inline b32
os_uart_send(OS_Uart *uart, u8 *data, u16 size)
{
	HAL_StatusTypeDef status = HAL_UART_Transmit(uart->handle, data, size, uart->timeout);
	return (status == HAL_OK) ? 1 : 0;
}

internal void 
os_uart_receive(OS_Uart *uart, u8 *data, u16 size)
{
	HAL_UART_Receive(uart->handle, data, size, uart->timeout);
}

internal inline b32
os_uart_send_dma(OS_Uart *uart, u8 *data, u16 size)
{
	HAL_StatusTypeDef status = HAL_UART_Transmit_DMA(uart->handle, data, size);
	return (status == HAL_OK) ? 1 : 0;
}

internal void 
os_uart_receive_to_idle_dma(OS_Uart *uart, u8 *data, u16 size)
{
	HAL_UARTEx_ReceiveToIdle_DMA(uart->handle, data, size);
}

internal inline UART_HandleTypeDef *
os_uart_handle(OS_Uart *uart)
{
    return uart->handle;
}

//
//~ rsb: general
//

#define os_delay_ms(ms) HAL_Delay(ms)

#endif //STM32_H
