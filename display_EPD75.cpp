#include "display_SPI.h"
#include "display_EPD75.h"

// wakes the display using RST line and delays
int wakeDisplay() {
  // reset line low for 10 ms, followed by a 50ms boot up period
  digitalWrite(PIN_RESET, 0);
  delay(10);
  digitalWrite(PIN_RESET, 1);
  delay(10);

  // wait for BUSY
  return waitLongBusy(MAX_TIMEOUT_MS);
}

void initResetDisplay() {
  // WAKE UP
  wakeDisplay();

  // send initial settings pre-power-up
  sendCommand4Data(INIT_POWER_SETTINGS);
  sendCommand4Data(INIT_BOOST_SOFT_START);

  // power up, wait for power up
  writeCommand(CMD_POWER_ON);
  waitLongBusy(PU_TIMEOUT_MS);

  // reset to defaults
  sendCommand1Data(INIT_RESET);
  waitLongBusy(MAX_TIMEOUT_MS);

  // deep sleep
  pwdnDisplay();
}

// initialize the screen, returns nonzero if error
int initDisplay() {
  int status = 0;

  // attempt to wake the display
  status += wakeDisplay();

  // send initial settings pre-power-up
  sendCommand4Data(INIT_POWER_SETTINGS);
  sendCommand4Data(INIT_BOOST_SOFT_START);

  // power up, wait for power up
  writeCommand(CMD_POWER_ON);
  status += waitLongBusy(PU_TIMEOUT_MS);

  // send inital settings post-power-up
  sendCommand1Data(INIT_PANEL_SETTINGS);
  sendCommand4Data(INIT_RESOL_SETTINGS);
  sendCommand1Data(INIT_SPI_SETTINGS);
  sendCommand2Data(INIT_DATAI_SETTINGS);
  sendCommand1Data(INIT_TCON_SETTINGS);

  // return status
  return status;
}

// initializes the screen for partial refreshes, returns nonzero on error
int initPartDisplay() {
  int status = 0;

  // attempt to wake the display
  status += wakeDisplay();

  // power up, wait for power up
  writeCommand(CMD_POWER_ON);
  status += waitLongBusy(PU_TIMEOUT_MS);

  sendCommand1Data(INIT_CASCADE_SETTINGS);
  sendCommand1Data(INIT_FORCE_TEMP);
  sendCommand2Data(INIT_DATAI_PART_SETS);

  // return status
  return status;
}

// attempt to power down display, returns nonzero on failure
void pwdnDisplay() {
  // set VCOM / DATA_I settings
  sendCommand1Data(PWDN_DATAI_SETTINGS);

  // power down
  writeCommand(CMD_POWER_OFF);

  // short delay, deep sleep
  delay(100);
  sendCommand1Data(PWDN_DEEP_SLEEP);
}

// attempt to have screen display picture from RAM, returns nonzero if error
int updateDisplay() {
  // write command to update screen, wait for BUSY
  writeCommand(CMD_DISP_REFRESH);
  delay(1);
  return waitLongBusy(MAX_TIMEOUT_MS);
}

// clears screen
int clearScreen() {
  int status = 0;
  unsigned int i;

  // transfer BW data
  writeCommand(CMD_START_BW_DATA);
  for (i=0; i<DISP_ARRAY_SIZE; i++) {
    writeData(0xFF);
  }

  // transfer RED data
  writeCommand(CMD_START_RED_DATA);
  for (i=0; i<DISP_ARRAY_SIZE; i++) {
    writeData(0x00);
  }

  // update screen
  status |= updateDisplay();

  // return success
  return status;
}
