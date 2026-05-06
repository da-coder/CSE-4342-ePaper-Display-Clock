#ifndef _SHELL_H_
#define _SHELL_H_

// includes
#include <Arduino.h>

// defines
#define UART_BAUDRATE 115200
#define UART_STX 0x02				// 0x02 is default, 0x2E = .
#define UART_ETX 0x03				// 0x03 is default, 0x27 = '
#define UART_RX_BUFFER_MAX 64
#define UART_TIMEOUT_MS 2500
#define UART_CORE_CLOCK_MHz 80

#define UART_STATE_AWAIT_STX	0
#define UART_STATE_AWAIT_CMD	1
#define UART_STATE_AWAIT_ARG	2

#define UART_ARG_NONE 0
#define UART_ARG_BOOL 1
#define UART_ARG_CHAR 2
#define UART_ARG_INT 3
#define UART_ARG_STRING 4

#define UART_RESP_NONE 0
#define UART_RESP_HELP 1
#define UART_RESP_BOOL 2
#define UART_RESP_INT 3
#define UART_RESP_STRING 4

#define CMD_NUM 27
#define CMD_RESP_LEN 64

// structs
typedef void* (*_fn)(int[4]);
typedef struct {			// commands from UART
	char cmd;						// command char
	uint8_t arg_n;			// number of arguments
	uint8_t arg_t[4];		// type of arguments
	uint8_t resp_type;	// response type
	_fn fn;							// function pointer
} command;

// functions
// HELPER FUNCTIONS
int strCopy(char* to, char* from, int max);
int findEndOfString(char* start_index, int max_chars);

// COMMAND FUNCTIONS
void* executeCMD(int index, int args[4]);
void handleRESP(int index, void* return_val);

// MINI-FUNCS
void* CMDNoOp(int args[4]);							  // 1
void* CMDPrintHelp(int args[4]);
void* CMDFullRefresh(int args[4]);
void* CMDFastRefresh(int args[4]);
void* CMDPartRefresh(int args[4]);        // 5
void* CMDClearScreen(int args[4]);
void* CMDUpdateTime(int args[4]);
void* CMDUpdateTimezone(int args[4]);
void* CMDUpdateWeather(int args[4]);
void* CMDGetWiFiStatus(int args[4]);      // 10
void* CMDSetWiFiSSID(int args[4]);
void* CMDSetWiFiPassword(int args[4]);
void* CMDSetClockPosition(int args[4]);
void* CMDSetDatePosition(int args[4]);
void* CMDSetWeatherPosition(int args[4]); // 15
void* CMDSetClockSize(int args[4]);
void* CMDSetDateSize(int args[4]);
void* CMDSetWeatherSize(int args[4]);
void* CMDSetBackground(int args[4]);
void* CMDSetClockType(int args[4]);       // 20
void* CMDSetTimeFormat(int args[4]);
void* CMDSetDateFormat(int args[4]);
void* CMDSetWeatherType(int args[4]);
void* CMDEDClock(int args[4]);
void* CMDEDDate(int args[4]);             // 25
void* CMDEDWeather(int args[4]);
void* CMDTestScreen(int args[4]);					// 27

// BACKUP FUNCTIONS
void blinkLED(int ms);
void displayError(int err_code);

// UART FUNCTIONS
void initUART();
bool checkCommand(char c, int* index);
bool checkNArguments(int index);
bool checkEachArgument(int index, int args[4]);
void printBuffer();
char processUART();
void UARTSend(int data);
void UARTSendString(const char data[0]);
void UARTSendBool(bool t_f);
void UARTPrintHelp();

#endif
