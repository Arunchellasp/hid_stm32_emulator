#include "hid_emulator_inc.h"
#include "usbd_hid.h"

extern USBD_HandleTypeDef hUsbDeviceFS;
extern uint8_t USBD_HID_SendReport(USBD_HandleTypeDef *pdev, uint8_t *report, uint16_t len);

extern UART_HandleTypeDef huart1;

internal void
hid_app_init()
{
	//- rsb: sub-system boot time
	os_delay_ms(100);
	
	//- rsb: thread arena init
	for(u32 it = 0; it < ArrayCount(thread_arena); it += 1)
	{
		thread_arena[it] = arena_alloc(KB(1));
	}
	
	//- rsb: arena init
	Arena *arena = arena_alloc(KB(10));
	app = push_array(arena, HID_App_State, 1);
	app->arena = arena;
	
	//- rsb: LED init
	app->os.led = push_array(arena, OS_Gpio, 1);
	os_gpio_init(app->os.led, (u32 *)GPIOC, GPIO_PIN_13);
	
	//- rsb: app serial init
	app->os.app_serial = push_array(arena, OS_Uart, 1);
	os_uart_init(app->os.app_serial, &huart1, 50);
	
	//- rsb: start receiving UART data via IT byte-by-byte
	HAL_NVIC_SetPriority(USART1_IRQn, 0, 0);
	HAL_NVIC_EnableIRQ(USART1_IRQn);
	HAL_UART_Receive_IT(app->os.app_serial->handle, &app->current_rx_byte, 1);
}

internal void
hid_app_frame()
{
	// Process USB report queue
	UART_Rx_Data *rx = &app->rx_data;
	
	if (rx->head != rx->tail) {
	    USBD_HID_HandleTypeDef *hhid = (USBD_HID_HandleTypeDef *)hUsbDeviceFS.pClassData;
	    if (hhid != NULL && hUsbDeviceFS.dev_state == USBD_STATE_CONFIGURED) {
	        if (hhid->state == USBD_HID_IDLE) {
	            HID_Report_Queue_Item *item = &rx->queue[rx->tail];
	            USBD_HID_SendReport(&hUsbDeviceFS, item->data, item->length);
	            rx->tail = (rx->tail + 1) % 32;
	        }
	    } else {
	        // Device not ready, drop packets so we don't overflow
	        rx->tail = (rx->tail + 1) % 32;
	    }
	}
	
	static u32 last_blink = 0;
	if (HAL_GetTick() - last_blink >= 500) {
		os_gpio_toggle(app->os.led);
		last_blink = HAL_GetTick();
	}
}

//
//~ rsb: UART Callbacks
//

void 
HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
	if(huart == os_uart_handle(app->os.app_serial))
	{
		u8 b = app->current_rx_byte;
		UART_Rx_Data *rx = &app->rx_data;
		
		switch(rx->state)
		{
			case PARSE_SYNC1:
				if(b == 0xAA) rx->state = PARSE_SYNC2;
				break;
			case PARSE_SYNC2:
				if(b == 0x55) rx->state = PARSE_REPORT_ID;
				else rx->state = PARSE_SYNC1;
				break;
			case PARSE_REPORT_ID:
				rx->report_id = b;
				rx->state = PARSE_LENGTH;
				break;
			case PARSE_LENGTH:
				rx->length = b;
				if(rx->length == 0 || rx->length > 16) rx->state = PARSE_SYNC1;
				else {
					rx->payload_idx = 0;
					rx->state = PARSE_PAYLOAD;
				}
				break;
			case PARSE_PAYLOAD:
				rx->payload[rx->payload_idx++] = b;
				if(rx->payload_idx >= rx->length)
				{
					// Packet complete!
					rx->valid_packets++;
					
					// Queue for USB HID
					u32 next_head = (rx->head + 1) % 32;
					if (next_head != rx->tail) {
					    rx->queue[rx->head].length = rx->length + 1;
					    rx->queue[rx->head].data[0] = rx->report_id;
					    memcpy(&rx->queue[rx->head].data[1], rx->payload, rx->length);
					    rx->head = next_head;
					}
					
					rx->state = PARSE_SYNC1;
				}
				break;
		}
		
		// Reissue byte read
		HAL_UART_Receive_IT(huart, &app->current_rx_byte, 1);
	}
}

void
HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
	if(huart == os_uart_handle(app->os.app_serial))
	{
		HAL_UART_AbortReceive(huart);
		HAL_UART_Receive_IT(huart, &app->current_rx_byte, 1);
	}
}