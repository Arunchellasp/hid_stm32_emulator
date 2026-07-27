#ifndef HID_EMULATOR_H
#define HID_EMULATOR_H

typedef struct OS_State OS_State;
struct OS_State
{
    OS_Gpio *led;
    OS_Uart *app_serial;
};

typedef enum {
    PARSE_SYNC1,
    PARSE_SYNC2,
    PARSE_REPORT_ID,
    PARSE_LENGTH,
    PARSE_PAYLOAD
} ParserState;

typedef struct {
    u8 length;
    u8 data[17];
} HID_Report_Queue_Item;

typedef struct UART_Rx_Data UART_Rx_Data;
struct UART_Rx_Data
{
    ParserState state;
    u8 report_id;
    u8 length;
    u8 payload[16];
    u8 payload_idx;
    u32 valid_packets;
    
    HID_Report_Queue_Item queue[32];
    volatile u32 head;
    volatile u32 tail;
};

typedef struct HID_App_State HID_App_State;
struct HID_App_State
{
    Arena *arena;
    OS_State os;
    UART_Rx_Data rx_data;
    u8 current_rx_byte;
};

global_variable HID_App_State *app = {0};
global_variable Arena *thread_arena[2] = {0};

#endif //HID_EMULATOR_H
