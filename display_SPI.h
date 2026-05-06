#ifndef _DISPLAY_SPI_H_
#define _DISPLAY_SPI_H_

// includes
#include <SPI.h>

// defines
#define MAX_TIMEOUT_MS 28000
#define PU_TIMEOUT_MS 100
#define TIMEOUT_RES_MS 1

// device specific, Waveshare ESP8266 (MCU1.0)
#define PIN_RESET 2		// ePaper RESET pin
#define PIN_DC 4			// ePaper Data/Command pin
#define PIN_BUSY 5		// ePaper BUSY pin
#define PIN_SD 13     // ePaper SD pin (bi-directional!)
#define PIN_SCK 14    // ePaper SCK pin
#define PIN_CS 15			// ePaper Chip Select pin

// functions
void initSPI();
int waitLongBusy(int timeout_ms);
void writeCommand(int cmd);
void writeData(int data);
void sendCommand1Data(int cmd, int data1);
void sendCommand2Data(int cmd, int data1, int data2);
void sendCommand3Data(int cmd, int data1, int data2, int data3);
void sendCommand4Data(int cmd, int data1, int data2, int data3, int data4);

#endif
