#ifndef _DISPLAY_EPD75_H_
#define _DISPLAY_EPD75_H_

// includes


// defines
#define DISP_WIDTH    800
#define DISP_HEIGHT   480
#define DISP_ARRAY_SIZE DISP_WIDTH*DISP_HEIGHT/8
#define TEXT_WIDTH    160
#define TEXT_HEIGHT   320

// commands
#define CMD_PANEL_SETTINGS    0x00
#define CMD_POWER_OFF         0x02
#define CMD_POWER_ON          0x04
#define CMD_START_BW_DATA     0x10
#define CMD_STOP_DATA         0x11
#define CMD_DISP_REFRESH      0x12
#define CMD_START_RED_DATA    0x13
#define CMD_RESOLUTION_SETS   0x90
#define CMD_ENTER_PART_MODE   0x91
#define CMD_EXIT_PART_MODE    0x92

#define INIT_RESET            0x00, 0x0E
#define INIT_PANEL_SETTINGS   0x00, 0x0F
#define INIT_PANEL_PART_SETS  0x00, 0x1F
#define INIT_SPI_SETTINGS     0x15, 0x00
#define INIT_TCON_SETTINGS    0x60, 0x22
#define INIT_CASCADE_SETTINGS 0xE0, 0x02
#define INIT_FORCE_TEMP       0xE5, 0x6E
#define INIT_DATAI_SETTINGS   0x50, 0x11, 0x07
#define INIT_DATAI_PART_SETS  0x50, 0xA9, 0x07
#define INIT_POWER_SETTINGS   0x01, 0x07, 0x07, 0x3F, 0x3F
#define INIT_BOOST_SOFT_START 0x06, 0x17, 0x17, 0x28, 0x17
#define INIT_RESOL_SETTINGS   0x61, 0x03, 0x20, 0x01, 0xE0
#define PWDN_DATAI_SETTINGS   0x50, 0xF7
#define PWDN_DEEP_SLEEP       0x07, 0xA5

// functions
int wakeDisplay();
void initResetDisplay();
int initDisplay();
int initPartDisplay();
void pwdnDisplay();
int updateDisplay();
int clearScreen();

#endif
