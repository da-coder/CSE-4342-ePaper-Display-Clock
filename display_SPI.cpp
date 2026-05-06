#include "display_SPI.h"

void initSPI() {
  // GPIO
  pinMode(PIN_BUSY, INPUT_PULLUP);
  pinMode(PIN_RESET, OUTPUT);
  pinMode(PIN_DC, OUTPUT);
  pinMode(PIN_CS, OUTPUT);

  // default values
  digitalWrite(PIN_RESET, 1);
  digitalWrite(PIN_CS, 1);
  digitalWrite(PIN_DC, 1);

  // init SPI
  SPI.beginTransaction(SPISettings(10000000, MSBFIRST, SPI_MODE0));
  SPI.begin();
}

// wait for BUSY, expected to be an extended wait, with max timeout; returns nonzero if timed out
int waitLongBusy(int timeout_ms) {
  // wait until timeout
  while (!digitalRead(PIN_BUSY)) {
    // feed dog
    ESP.wdtFeed();

    // handle timeout
    delay(TIMEOUT_RES_MS);
    timeout_ms -= TIMEOUT_RES_MS;
    if (timeout_ms <= 0) return 1;  // return timeout! 
  }

  // return normal exit
  return 0;
}

// writes out a COMMAND via SPI
void writeCommand(int cmd) {
  // set
  digitalWrite(PIN_DC, 0);
  digitalWrite(PIN_CS, 0);

  // write
  SPI.transfer((unsigned char)cmd);

  // reset
  digitalWrite(PIN_CS, 1);
}

// writes out DATA via SPI
void writeData(int data) {
  // set
  digitalWrite(PIN_CS, 0);
  digitalWrite(PIN_DC, 1);

  // write out data
  SPI.transfer((unsigned char)data);

  // reset
  digitalWrite(PIN_CS, 1);
}

// sends out a CMD and 1 DATA byte
void sendCommand1Data(int cmd, int data1) {
  // send command, 1 data byte
  writeCommand(cmd);
  writeData(data1);
}

// sends out a CMD and 2 DATA bytes
void sendCommand2Data(int cmd, int data1, int data2) {
  // send command, 2 data bytes
  writeCommand(cmd);
  writeData(data1);
  writeData(data2);
}

// sends out a CMD and 3 DATA bytes
void sendCommand3Data(int cmd, int data1, int data2, int data3) {
  // send command, 3 data bytes
  writeCommand(cmd);
  writeData(data1);
  writeData(data2);
  writeData(data3);
}

// sends out a CMD and 4 DATA bytes
void sendCommand4Data(int cmd, int data1, int data2, int data3, int data4) {
  // send command, 4 data bytes
  writeCommand(cmd);
  writeData(data1);
  writeData(data2);
  writeData(data3);
  writeData(data4);
}
