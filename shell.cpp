// includes
#include "shell.h"

// globals
uint8_t state, buffer_bytes, n_arg_counter;
uint32_t n_1000cycles_timeout;
char buffer[UART_RX_BUFFER_MAX];
const command commands[CMD_NUM] = {
	{'0', 0, {0, 0, 0, 0}, 												UART_RESP_NONE,		(_fn)&CMDNoOp},
  {'h', 0, {0, 0, 0, 0}, 												UART_RESP_HELP,		(_fn)&CMDPrintHelp},
	{'F', 0, {0, 0, 0, 0}, 												UART_RESP_BOOL,		(_fn)&CMDFullRefresh},
	{'f', 0, {0, 0, 0, 0}, 												UART_RESP_BOOL,		(_fn)&CMDFastRefresh},
	{'P', 0, {0, 0, 0, 0}, 												UART_RESP_BOOL,		(_fn)&CMDPartRefresh},
	{'C', 0, {0, 0, 0, 0}, 												UART_RESP_BOOL,		(_fn)&CMDClearScreen},
	{'T', 4, {UART_ARG_INT, UART_ARG_INT, 
									UART_ARG_INT, UART_ARG_INT}, 	UART_RESP_BOOL,		(_fn)&CMDUpdateTime},
	{'t', 1, {UART_ARG_INT, 0, 0, 0}, 						UART_RESP_BOOL,		(_fn)&CMDUpdateTimezone},
	{'W', 0, {0, 0, 0, 0}, 												UART_RESP_STRING,	(_fn)&CMDUpdateWeather},
	{'w', 0, {0, 0, 0, 0}, 												UART_RESP_STRING,	(_fn)&CMDGetWiFiStatus},
	{'s', 1, {UART_ARG_STRING, 0, 0, 0}, 					UART_RESP_BOOL,		(_fn)&CMDSetWiFiSSID},
	{'p', 1, {UART_ARG_STRING, 0, 0, 0}, 					UART_RESP_BOOL,		(_fn)&CMDSetWiFiPassword},
	{'c', 2, {UART_ARG_INT, UART_ARG_INT, 0, 0},	UART_RESP_BOOL,		(_fn)&CMDSetClockPosition},
	{'d', 2, {UART_ARG_INT, UART_ARG_INT, 0, 0}, 	UART_RESP_BOOL,		(_fn)&CMDSetDatePosition},
	{'U', 2, {UART_ARG_INT, UART_ARG_INT, 0, 0}, 	UART_RESP_BOOL,		(_fn)&CMDSetWeatherPosition},
	{'i', 1, {UART_ARG_INT, 0, 0, 0}, 						UART_RESP_BOOL,		(_fn)&CMDSetClockSize},
	{'j', 1, {UART_ARG_INT, 0, 0, 0}, 						UART_RESP_BOOL,		(_fn)&CMDSetDateSize},
	{'k', 1, {UART_ARG_INT, 0, 0, 0}, 						UART_RESP_BOOL,		(_fn)&CMDSetWeatherSize},
	{'Y', 1, {UART_ARG_INT, 0, 0, 0}, 						UART_RESP_BOOL,		(_fn)&CMDSetBackground},
	{'q', 1, {UART_ARG_CHAR, 0, 0, 0}, 						UART_RESP_BOOL,		(_fn)&CMDSetClockType},
	{'a', 1, {UART_ARG_STRING, 0, 0, 0}, 					UART_RESP_BOOL,		(_fn)&CMDSetTimeFormat},
	{'b', 1, {UART_ARG_STRING, 0, 0, 0}, 					UART_RESP_BOOL,		(_fn)&CMDSetDateFormat},
	{'c', 1, {UART_ARG_CHAR, 0, 0, 0},	 					UART_RESP_BOOL,		(_fn)&CMDSetWeatherType},
	{'x', 1, {UART_ARG_CHAR, 0, 0, 0}, 						UART_RESP_BOOL,		(_fn)&CMDEDClock},
	{'y', 1, {UART_ARG_CHAR, 0, 0, 0}, 						UART_RESP_BOOL,		(_fn)&CMDEDDate},
	{'z', 1, {UART_ARG_CHAR, 0, 0, 0}, 						UART_RESP_BOOL,		(_fn)&CMDEDWeather},
	{'e', 0, {0, 0, 0, 0}, 												UART_RESP_BOOL,		(_fn)&CMDTestScreen}
};

// HELPER FUNCTIONS
// copy over chars from from to to, max chars of max
int strCopy(char* to, char* from, int max) {
	int i;
	while (true) {
		// check for end of strings
		if (from[i] == '\0') break;
		if (to[i] == '\0') break;

		// copy over char
		to[i] = from[i];

		// increment index
		i++;

		// check for overflow
		if (i >= max) return -1;
	}

	// return how many bytes copied
	return i;
}

// find null terminator, return -1 if none found
int findEndOfString(char* start_index, int max_chars) {
  int index = 0;

  // "t e s t \0"
  while (index < max_chars) {
    if (start_index[index] == '\0') return index;
    index++;
  }

  return -1;
}

// BACKUP FUNCTIONS
// blink LED light to signal status
void blinkLED(int ms) {
  digitalWrite(LED_BUILTIN, LOW);
  delay(ms);
  digitalWrite(LED_BUILTIN, HIGH);
  delay(ms);
}

// irrecoverable error, display to user
void displayError(int err_code) {
	int i;
	while(true) {
		// keep from a watchdog timer reset (temporary, for debug); blink an LED
		ESP.wdtFeed();
		for (i=0; i<err_code; i++) {
			blinkLED(300);
		}
		delay(1000);
	}
}

// UART FUNCTIONS
// initialize UART (runonce)
void initUART() {
	// init UART
	Serial.begin(UART_BAUDRATE);

  // default values
  state = UART_STATE_AWAIT_STX;
  buffer_bytes = 0;
  buffer[0] = '\0';
	n_arg_counter = 0;
	n_1000cycles_timeout = UART_CORE_CLOCK_MHz * UART_TIMEOUT_MS;	// 80e6 * 2500e-3 = 80 * 2500 * e3
}

// check command
bool checkCommand(char c, int* index) {
  int i;

	for (i=0; i<CMD_NUM; i++) {
		if (commands[i].cmd == c) {
			// found it, update index
      *index = i;
      return true;
		}
	}

  return false;
}

// check number of arguments
bool checkNArguments(int index) {
	return (bool)(n_arg_counter == commands[index].arg_n);
}

// process arguments
bool checkEachArgument(int index, int args[4]) {
  int i, j;
  int buffer_index = 1;

  // buffer:  <cmd><arg1><arg2><arg2><arg2><\0><arg3><arg3><arg3><arg3><arg4>
  //      11 Bytes:<char><-------string-------><--------- int---------><bool>

  // iterate over each argument (max of 4)
	for (j=0; j<n_arg_counter; j++) {
		// check each argument based on type
		switch (commands[index].arg_t[j]) {
			case UART_ARG_NONE:
				// do nothing, 0B
			break;
			case UART_ARG_BOOL:
				// can be t or f, 1B
				if (buffer[buffer_index] == 't') {
          // store true
					args[j] = 1;
				} else if (buffer[buffer_index] == 'f') {
          // store false
					args[j] = 0;
				} else {
          // not t or f, return false
          return false;
        }

        // increment buffer_index
        buffer_index++;
			break;
			case UART_ARG_CHAR:
				// can be any char, increment by 1B
				args[j] = buffer[buffer_index++];
			break;
			case UART_ARG_INT:
				args[j] = buffer[buffer_index++];
			break;
			case UART_ARG_STRING:
        // check for null terminator, calculate bytes left in buffer
        i = findEndOfString(&(buffer[buffer_index]), buffer_bytes-buffer_index);
        if (i == -1) {
          // no null terminator found, return failure
          return false;
        } else {
          // return pointer to start of string
				  args[j] = buffer[buffer_index];
        }

        // increment buffer_index by delta to null term
        buffer_index += (i+1);  // +1 for skipping '\0'
			break;
			default:
				displayError(8);
		}

    // check for buffer overrun
    if (buffer_index > buffer_bytes) {
      return false;
    }
	}

  // check that full buffer was traversed
  if (buffer_index != buffer_bytes) {
    return false;
  }

  // if we got here, all arguments were good
  return true;
}

// prints buffer for DEBUG purposes
void printBuffer() {
  int i;

  Serial.printf("_buffer snapshot_\n\ri: ");
  for (i=0; i<buffer_bytes; i++) {
    Serial.printf("%d  ", i);
  }
  Serial.printf("\n\rc: ");
  for (i=0; i<buffer_bytes; i++) {
    Serial.printf("%c  ", buffer[i]);
  }
  Serial.printf("\n\rx: ");
  for (i=0; i<buffer_bytes; i++) {
    Serial.printf("%X ", buffer[i]);
  }
  Serial.printf("\n\r");
}

// process UART RX buffer for commands
char processUART() {
	int i, n_cycles, n_1000cycles;
	char c;
	bool rx_ne, cmd_good;

	// init variables
	rx_ne = true;
	cmd_good = false;
	n_1000cycles = 0;

	// iterate over each byte in RX buffer
	while (rx_ne) {
		// handle timeout
		n_cycles++;
		if (n_cycles > 1000) {
			// reset sub-counter
			n_cycles = 0;

			// increment counter, if we timeout return a no-op command
			n_1000cycles++;
			if (n_1000cycles > n_1000cycles_timeout) return '0';
		}

		// check if byte in RX buffer
		if (Serial.available()) {
			// read in byte
			c = Serial.read();

			// check char based on state
			switch (state) {
				case UART_STATE_AWAIT_STX:
					// start transmission? advance state if so
					if (c == (char)UART_STX) {
            // reset all variables for new transmission
						buffer[0] = '\0';
						buffer_bytes = 0;
            n_arg_counter = 0;
						state++;
					}
				break;
				case UART_STATE_AWAIT_CMD:
					// record command, advance state
					buffer[buffer_bytes++] = c;
					state++;
				break;
				case UART_STATE_AWAIT_ARG:
					if (c == ',') {                     // is it a comma?
						// yes, increment counter
            n_arg_counter++;
					} else if (c == (char)UART_ETX) {   // no, is it ETX?
            // yes, reset state, return command
            state = UART_STATE_AWAIT_STX;
            return buffer[0];
					} else {                            // neither comma nor ETX
            // record it as part of an argument
            buffer[buffer_bytes++] = c;
          }
				break;
				default:
					// should never end up here...
					displayError(3);
			}

			// check for buffer overflow, display error if so
			if (buffer_bytes >= UART_RX_BUFFER_MAX) displayError(4);
		} else {
			// no more serial data available
			rx_ne = false;
		}
	}

	// by default, return a no-op
	return '0';
}

// send a response
void UARTSend(int data) {
	// begin transmission
	Serial.write(UART_STX);

	// transmit
  Serial.write(data);
	
	// end transmission
	Serial.write(UART_ETX);
}

// send a response, but for string
void UARTSendString(const char data[0]) {
	// begin transmission
	Serial.write(UART_STX);

	// transmit
  Serial.printf("%s", data);

	// end transmission
	Serial.write(UART_ETX);
}

// send a response, but for bool
void UARTSendBool(bool t_f) {
	// begin transmission
	Serial.write(UART_STX);

	// transmit
	if (t_f) Serial.print('t'); else Serial.print('f');
	
	// end transmission
	Serial.write(UART_ETX);
}

// print help over UART
void UARTPrintHelp() {
  // begin transmission
	Serial.write(UART_STX);

	// print header
	Serial.printf(" - UART available commands:\n\r");
	Serial.printf("\tcmd\t\tresp_t\t\targ_n\t\targ_t\n\r");

	int i, j;
	bool arg_printed;
	for (i=0; i<CMD_NUM; i++) {
		// print each cmd help
		Serial.printf("\t %c,", commands[i].cmd);

		switch (commands[i].resp_type) {
      case UART_RESP_NONE:
        Serial.printf("%8s,", "none");
      break;
			case UART_RESP_HELP:
				Serial.printf("%8s,", "help");
			break;
			case UART_RESP_BOOL:
				Serial.printf("%8s,", "bool");
			break;
			case UART_RESP_INT:
				Serial.printf("%8s,", "int");
			break;
			case UART_RESP_STRING:
				Serial.printf("%8s,", "string");
			break;
			default:
				displayError(2);
		}
		Serial.printf("\t %d,\t ", commands[i].arg_n);

		arg_printed = false;
		for (j=0; j<4; j++) {
			switch (commands[i].arg_t[j]) {
				case UART_ARG_NONE:
					// print once
					if(!arg_printed) Serial.printf("%8s,", "none");
				break;
				case UART_ARG_BOOL:
					Serial.printf("%8s,", "bool");
				break;
				case UART_ARG_CHAR:
					Serial.printf("%8s,", "char");
				break;
				case UART_ARG_INT:
					Serial.printf("%8s,", "int");
				break;
				case UART_ARG_STRING:
					Serial.printf("%8s,", "string");
				break;
				default:
					displayError(1);
			}

			// get ready for next argument
			arg_printed = true;
		}

		// next command
		Serial.printf("\n\r");
	}

	// print footer
	Serial.printf("\n\r");

  // end transmission
	Serial.write(UART_ETX);
}

// COMMAND FUNCTIONS
// execute command at index using args
void* executeCMD(int index, int args[4]) {
  return (*(commands[index].fn))(args);
}

// handle command at index using the return value
void handleRESP(int index, void* return_val) {
	uint8_t resp_type;

	// do we expect a return value?
	resp_type = commands[index].resp_type;
	if (resp_type != UART_RESP_NONE && resp_type != UART_RESP_HELP) {
		if (return_val == 0)
			displayError(10);
	}

  switch (resp_type) {
    case UART_RESP_HELP:
      UARTPrintHelp();
    break;
    case UART_RESP_BOOL:
      UARTSendBool(*((bool*)return_val));
    break;
    case UART_RESP_INT:
      UARTSend(*((int*)return_val));
    break;
    case UART_RESP_STRING:
      UARTSendString((char*)return_val);
    break;
    default:
      displayError(11);
  }
}
