// Sean Slater (c) 2026
// Embedded II Project
// C-Team

// based on:
//				GoodDisplay GDEY075Z08 ESP8266 demo code
//				Waveshare 7.5bV2 (V3) Loader code
// hardware:
//				Waveshare ESP8266 (MCU 1.0) ESP-12E
//				Waveshare 7.5bV2 (V3) B/W/R ePaper Display
//						*equivalent to GoodDisplay GDEY075Z08
// uses:
//				SPI (4-wire), FPC 24-pin connector, integrated boost converter (ESP8266 board)

#include <ESP8266WiFi.h>
#include "shell.h"
#include "display_SPI.h"
#include "display_EPD75.h"
#include "DateTime.h"
#include "image_data.h"
#include "certs.h"

// defines for weather api
#define WEATHER_IP 94,130,142,35
#define WEATHER_HOST "api.open-meteo.com"
#define WEATHER_FINGIE "53 EF 4B C1 C3 AB A8 C4 1E BB 7F 01 E4 EC 46 42 91 94 67 48"
#define WEATHER_URL "/v1/forecast?latitude=32.7357&longitude=-97.1081&current=weather_code"

// ePaper display specific defines
#define EPD_PART_REFRESH_MAX 5

// options
#define RESP_STR_LEN_MAX 64
#define FORMAT_LEN_MAX 11
#define WIFI_PW_LEN_MAX RESP_STR_LEN_MAX
#define WIFI_PW_LEN_MIN 8
#define WIFI_SSID_LEN_MAX RESP_STR_LEN_MAX
#define WIFI_SSID_LEN_MIN 8
#define WIFI_RESET_SS 0
#define WIFI_RESET_PW 1
#define WIFI_RESET_ALL 2
#define WIFI_MAX_TIMEOUT 60 // * 500ms

// structs
typedef struct {	// clock display
	bool enabled;
	uint16_t x;
	uint16_t y;
	uint8_t size;
  char type;
	char format[FORMAT_LEN_MAX];
} c_struct;

typedef struct {	// date display
	bool enabled;
	uint16_t x;
	uint16_t y;
	uint8_t size;
	char format[FORMAT_LEN_MAX];
} d_struct;

typedef struct {	// weather display
	bool enabled;
	uint16_t x;
	uint16_t y;
	uint8_t size;
	char type;
} w_struct;

// global variables
bool resp_bool;
int resp_int;
char resp_string[RESP_STR_LEN_MAX];

uint8_t partial_refreshes, background_choice, timezone;
char wifi_ssid[RESP_STR_LEN_MAX]  = "Sean's Pixel";
char wifi_pw[RESP_STR_LEN_MAX] = "ffsffsffs";

c_struct time_clock;
d_struct date;
w_struct weather;

// runonce
void setup() {
  uint16_t i;

	// UART
	initUART();
	UARTSendString(">ESP8266 system init starting, UART init complete");

  // init SPI / GPIO
  initSPI();
  UARTSendString(">SPI/GPIO init complete");

	// initialize non-const structs
	time_clock.enabled = true;
	time_clock.x = 0;
	time_clock.y = 160;
	time_clock.size = 100;
  time_clock.type = 'd';
  strcpy(time_clock.format, "HH:mm");
	date.enabled = true;
	date.x = 0;
	date.y = 0;
	date.size = 50;
  strcpy(date.format, "DD-MM-YY");
	weather.enabled = true;
	weather.x = 400;
	weather.y = 0;
	weather.size = 100;
	weather.type = 's';

	// initialize global variables
  resp_bool = false;
  resp_int = 0;
  resp_string[0] = '\0';
	partial_refreshes = 0;
	background_choice = 0;

	// notify of completion
	UARTSendString(">ESP8266 system init completed");

  // reset panel settings, draw test image
  initResetDisplay();
  CMDTestScreen(0);
}

// quick function for just showing the device is still running
void periodic() {
	// blink the LED once, feed the dog (dont forget!)
	blinkLED(1);
  delay(9);
	ESP.wdtFeed();
}

// string function, finds first occurrence of substring; returns pointer to next char
char* findStr(char* str, const char search[]) {
  int i, length;
  char* char_p;

  // find length of search string
  char_p = (char*)search;
  length = 0;
  while (*char_p != '\0') {
    char_p++;
    length++;
  }

  // iterate over str
  char_p = str;
  i = 0;
  while (*char_p != '\0') {
    // compare characters to search, up to length
    if (*char_p == search[i])
      i++;
    else
      i = 0;

    // next char
    char_p++;

    // stuff
    ESP.wdtFeed();

    // check if we hit length; return pointer to next char if so
    if (i == length)
      return char_p;
  }

  // return failure
  return 0;
}

// enables WiFi, waits for connection
int enableWiFi() {
  int n_attempts;

  // check current state
  if (WiFi.status() == WL_CONNECTED) return 0;

  // init WiFi, using stored credentials
  WiFi.mode(WIFI_STA);
  WiFi.begin(wifi_ssid, wifi_pw);

  // wait for WiFi connection
  n_attempts = 0;
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);

    n_attempts++;
    if (n_attempts >= WIFI_MAX_TIMEOUT) return -1;
  }

  // return success
  return 0;
}

// disables WiFi, wait for memory to be clear
int disableWiFi() {
  int n_attempts;

  // check current state
  if (WiFi.status() == WL_DISCONNECTED) return 0;

  // disconnect WiFi; wifi_off = true, erase_creds = true
  WiFi.disconnect(true, true);

  // wait for WiFi to disconnect
  n_attempts = 0;
  while (WiFi.status() != WL_DISCONNECTED) {
    delay(500);

    n_attempts++;
    if (n_attempts >= WIFI_MAX_TIMEOUT) return -1;
  }

  // return success
  return 0;
}

// grabs WEATHER data, returns result in a char
char getWiFiData() {
  WiFiClientSecure client;
  const char* host = WEATHER_HOST;
  const char* url = WEATHER_URL;
  X509List cert(cert_open_meteo_com);
  String line;
  char line_data[512];
  char* next_line;
  uint8_t wmo_code;

  // check WiFi status, return failure if not connected
  if (WiFi.status() != WL_CONNECTED) return 'f';

  // sync time for TLS; set up cert
  configTime(3 * 3600, 0, "pool.ntp.org", "time.nist.gov");
  time_t now = time(nullptr);
  while (now < 8 * 3600 * 2) {
    delay(500);
    now = time(nullptr);
  }
  struct tm timeinfo;
  gmtime_r(&now, &timeinfo);
  client.setTrustAnchors(&cert);

  // connect to website, return if failure
  if (!client.connect(host, 443))
    return 'f';

  // send HTTPS request
  client.print(String("GET ") + url + " HTTP/1.1\r\n" +
                "Host: " + host + "\r\n" +
                "User-Agent: WeatherClockESP8266\r\n" +
                "Connection: close\r\n\r\n");

  // wait for response (skip headers)
  while (client.connected()) {
    line = client.readStringUntil('\n');
    if (line == "\r")
      break;
  }

  // read in a bit more data... not sure if this is necessary
  line = client.readStringUntil('\n');

  // iterate over JSON data
  while (client.available()) {
    // read in each byte
    line += (char)client.read();
  }
  line += '\0';

  // disco from server
  client.abort();

  // locate '"current":', then '"weather_code":'
  strcpy(line_data, line.c_str());
  next_line = findStr(line_data, "\"current\":");
  if (next_line == 0) return 'f';
  next_line = findStr(next_line, "\"weather_code\":");
  if (next_line == 0) return 'f';

  // get the 15th char over, atoi
  wmo_code = atoi(next_line);

  /*  WMO weather codes
      0	Clear sky
      1, 2, 3	Mainly clear, partly cloudy, and overcast
      45, 48	Fog and depositing rime fog
      51, 53, 55	Drizzle: Light, moderate, and dense intensity
      56, 57	Freezing Drizzle: Light and dense intensity
      61, 63, 65	Rain: Slight, moderate and heavy intensity
      66, 67	Freezing Rain: Light and heavy intensity
      71, 73, 75	Snow fall: Slight, moderate, and heavy intensity
      77	Snow grains
      80, 81, 82	Rain showers: Slight, moderate, and violent
      85, 86	Snow showers slight and heavy
      95 *	Thunderstorm: Slight or moderate
      96, 99 *	Thunderstorm with slight and heavy hail
  */

  // determine which character to send
  if (wmo_code >= 0 && wmo_code < 2) return 's';    // sunny
  if (wmo_code >= 2 && wmo_code < 49) return 'c';   // cloudy
  if (wmo_code >= 49 && wmo_code < 66) return 'r';  // rainy
  if (wmo_code >= 66 && wmo_code < 78) return 'i';  // snowy
  if (wmo_code >= 78 && wmo_code < 83) return 'r';
  if (wmo_code >= 83 && wmo_code < 87) return 'i';
  if (wmo_code >= 87) return 'r';

  // return failure, should never occur...
  return 'f';
}

void resetWiFiCreds(int which) {
  switch (which) {
    case WIFI_RESET_SS:
      strcpy(wifi_ssid, "Sean's Pixel");
      break;
    case WIFI_RESET_PW:
      strcpy(wifi_pw, "ffsffsffs");
      break;
    case WIFI_RESET_ALL:
      strcpy(wifi_ssid, "Sean's Pixel");
      strcpy(wifi_pw, "ffsffsffs");
      break;
    default:
      return;
  }
}

// returns value of specified decimal digit of int x (3 2 1 0)
int getDecDigit(int x, int digit_num) {
  int digit_number;         // 3 2 1 0 <-- index of decimal digits
  int i;

  digit_number = 1;
  // iterate over each digit up to the digit we want
  for (i=0; i<digit_num; i++) {
    // ive got the power!
    digit_number = digit_number * 10;
  }

  // get last digit
  digit_number = x / digit_number;
  digit_number = digit_number % 10;

  // return number
  return digit_number;
}

// draw image (number or clouds etc.) at point and size
void drawImage(unsigned char* screen_buffer, unsigned char* img, int x, int y, int size, int width, int height) {
  uint16_t width_bytes;
  uint16_t bytes_per_line;
  uint16_t j, k;
  uint16_t data;
  uint16_t index;
  uint8_t x_shift;
  uint8_t scalar;

  // check screen_buffer pointer
  if (screen_buffer == 0) return;

  // calculate stuff, set stuff up
  data = 0xFF00;
  width_bytes = width / 8;
  bytes_per_line = DISP_WIDTH / 8;
  x_shift = x % 8;
  index = (y * bytes_per_line) + (x / 8);
  if (size <= 0 || size > 100) return;
  scalar = 100 / size;

  // iterate over bytes in image
  for (j=0; j<height; j+=scalar) {
    // feed dog, avoid death
    ESP.wdtFeed();

    for (k=0; k<width_bytes; k+=scalar) {
      // copy data from flash to SRAM
      data |= pgm_read_byte(&img[j*width_bytes+k]);

      // check index, return if overflow
      if (index >= DISP_ARRAY_SIZE) return;

      // write out data to screen buffer, inc. index, shifted over per x pixel
      screen_buffer[index++] &= (data >> x_shift);

      // store data for next time around
      data <<= 8;
    }

    // next line
    index += bytes_per_line - (width_bytes / scalar);
  }
}

// generic function to draw text
void drawText(unsigned char* screen_buffer, char format[0], int x, int y, int size, int val1, int val2, int val3, int val4) {
  uint16_t i;
  uint16_t x_off;
  uint8_t num;
  uint8_t d_n;
  int format_len;

  // check screen_buffer pointer
  if (screen_buffer == 0) return;

  // set stuff up
  d_n = 1;
  format_len = findEndOfString(format, FORMAT_LEN_MAX);
  if (format_len < 0) return;

  // iterate over letters in format
  for (i=0; i<format_len; i++) {
    // derive which number image to draw for value...
    switch (format[i]) {
    case 'H':
    case 'D':
      num = getDecDigit(val1, d_n);
      d_n--;
      break;
    case 'h':
    case 'M':
      num = getDecDigit(val2, d_n);
      d_n--;
      break;
    case 'm':
    case 'Y':
      num = getDecDigit(val3, d_n);
      d_n--;
      break;
    case 's':
      num = getDecDigit(val4, d_n);
      d_n--;
      break;
    case ':':
      // print ':' and reset digit number
      num = 10;
      d_n = 1;
      break;
    case '-':
      // print '-' and reset digit number
      num = 11;
      d_n = 1;
      break;
    default:
      num = 0;
      break;
    }

    // check num, calculate offset for scalar
    if (num > 11) num = 0;
    x_off = (NUMBER_WIDTH*i)/(100/size);

    // draw number (image)
    drawImage(screen_buffer, (unsigned char*)number[num], x + x_off, y, size, NUMBER_WIDTH, NUMBER_HEIGHT);
  }
}

// draw clock to buffer
void drawClock(unsigned char* screen_buffer) {
  int hours24, hours12, minutes, seconds;
  uint64_t time_temp;

  // if not enabled, skip drawing
  if (!time_clock.enabled) return;

  // check screen_buffer pointer
  if (screen_buffer == 0) return;

  // if time hasn't been set, return
  if (!DateTime.available()) return;

  // convert time_ms to hours, minutes, seconds
  hours24 = DateTime.Hour;
  hours12 = DateTime.Hour;
  if (hours12 == 0) hours12 = 12;
  minutes = DateTime.Minute;
  seconds = DateTime.Second;

  // draw text
  drawText(screen_buffer, time_clock.format, time_clock.x, time_clock.y, time_clock.size, hours24, hours12, minutes, seconds);
}

// draw date to buffer
void drawDate(unsigned char* screen_buffer) {
  uint8_t days, months, years;
  uint32_t time_temp;

  // if not enabled, skip drawing
  if (!date.enabled) return;

  // check screen_buffer pointer
  if (screen_buffer == 0) return;

  // if time hasn't been set yet, return
  if (!DateTime.available()) return;

  // get days, months, years
  days = DateTime.Day;
  months = DateTime.Month;
  years = DateTime.Year;

  // draw text
  drawText(screen_buffer, date.format, date.x, date.y, date.size, days, months, years, 0);
}

// draw weather to buffer
void drawWeather(unsigned char* screen_buffer, bool is_red) {
  unsigned char* img_to_draw;
  uint16_t index;       // starting byte in screen buffer
  uint16_t data;        // data (16b wide) to draw to buffer, allows for shifting
  uint16_t i, j, k;
  uint8_t bytes_per_line;
  uint8_t x_shift;      // number of bits to shift over for drawing
  
  // if not enabled, skip drawing
  if (!weather.enabled) return;

  // check screen_buffer pointer
  if (screen_buffer == 0) return;

  // switch on weather type, select which image pointer, verify
  img_to_draw = 0;
  switch (weather.type) {
    case 'c': // cloudy
    if (is_red) img_to_draw = (unsigned char*)cloud_red;
    else img_to_draw = (unsigned char*)cloud;
    break;
    case 's': // sunny
    if (is_red) img_to_draw = (unsigned char*)sun_red;
    else img_to_draw = (unsigned char*)sun;
    break;
    case 'r': // rain
    if (is_red) img_to_draw = (unsigned char*)rain_red;
    else img_to_draw = (unsigned char*)rain;
    break;
    case 'i': // snow
    if (is_red) img_to_draw = (unsigned char*)snow_red;
    else img_to_draw = (unsigned char*)snow;
    break;
  }
  if (img_to_draw == 0) return;

  // draw the image
  drawImage(screen_buffer, img_to_draw, weather.x, weather.y, weather.size, CLOUD_WIDTH, CLOUD_HEIGHT);
}

// draws all current values of structs to screen buffer
void drawScreen() {
  unsigned char* screen_buffer;
  unsigned int i;

  // check free heap memory
  if (ESP.getFreeHeap() < 48000) return;

  // attempt to malloc
  screen_buffer = (unsigned char*)malloc(48000);
  if (screen_buffer == 0) return;

  // init screen buffer to all white
  for (i=0; i<DISP_ARRAY_SIZE; i++) {
    screen_buffer[i] = 0xFF;
  }

  // BLACK / WHITE buffer draws
  drawClock(screen_buffer);
  drawDate(screen_buffer);
  drawWeather(screen_buffer, false);
  sendBufferToScreen(screen_buffer, false);

  // RED / WHITE buffer draws
  drawWeather(screen_buffer, true);
  sendBufferToScreen(screen_buffer, true);

  // free memory
  free(screen_buffer);
}

// sends buffer to screen SRAM
void sendBufferToScreen(unsigned char* screen_buffer, bool is_red) {
  unsigned int i;

  // check screen_buffer pointer
  if (screen_buffer == 0) return;

  // write to either BW or RW based on is_red
  if (is_red) writeCommand(CMD_START_RED_DATA);
  else writeCommand(CMD_START_BW_DATA);

  // iterate over each byte in buffer
  for (i=0; i<DISP_ARRAY_SIZE; i++) {
    // send data over, inverting for red buffer
    if (is_red) writeData(~screen_buffer[i]);
    else writeData(screen_buffer[i]);

    // clear screen buffer
    screen_buffer[i] = 0xFF;
  }
}

// sends partial data over to screen
void sendPartBufferToScreen(unsigned char* part_buffer, bool is_window, unsigned int size) {
  unsigned int i;

  // check pointer
  if (part_buffer == 0) return;

  // send red or bw command (if window or data)
  if (is_window) writeCommand(CMD_START_BW_DATA);
  else writeCommand(CMD_START_RED_DATA);

  // send over
  for (i=0; i<size; i++) {
    // send data over, no inversion required
    if (is_window) writeData(0xFF);
    else writeData(part_buffer[i]);
  }
}

// COMMAND MINI-FUNCS
void* CMDNoOp(int args[4]) {
  // this function should never run, return NULL pointer
  return 0;
}
void* CMDPrintHelp(int args[4]) {
  // do nothing, return NULL pointer (help is printed by SHELL functions)
  return 0;
}
void* CMDFullRefresh(int args[4]) {
  UARTSendString(">CMD_full_refresh");
  // full init, refresh
  initDisplay();
  drawScreen();
  updateDisplay();
  pwdnDisplay();

  // return boolean
  resp_bool = true;
  return &resp_bool;
}
void* CMDFastRefresh(int args[4]) {
  UARTSendString(">CMD_fast_refresh");
  // fast init
  initDisplay();
  updateDisplay();
  pwdnDisplay();

  // return boolean
  resp_bool = true;
  return &resp_bool;
}
void* CMDPartRefresh(int args[4]) {
  UARTSendString(">CMD_part_refresh");
  uint8_t min;
  uint8_t hr;
  uint8_t how_many;
  uint8_t i;
  uint8_t digits[5];
  uint16_t x_start;
  uint16_t x_end;
  uint16_t y_start;
  uint16_t y_end;
  uint16_t x_off;
  uint16_t buffer_size;
  unsigned char* part_buffer;

  // set default return value
  resp_bool = false;

  // check number of partial refreshes
  partial_refreshes++;
  if (partial_refreshes >= EPD_PART_REFRESH_MAX) {
    // full refresh is now required
    partial_refreshes = 0;
    return CMDFullRefresh(args);
  }

  // get minutes, hours
  min = DateTime.Minute;
  hr = DateTime.Hour;

  // fill in numbers buffer; this should really be based on time_clock.format...
  digits[0] = getDecDigit(min, 0);
  digits[1] = getDecDigit(min, 1);
  digits[2] = 10;    // ':'
  digits[3] = getDecDigit(hr, 0);
  digits[4] = getDecDigit(hr, 1);

  // if the lowest digit is a 0, we need to draw it larger
  how_many = 1;
  if (digits[0] == 0) {
    // need to draw at least 2 digits
    how_many += 1;
    if (digits[1] == 0) {
      // need to draw at least 4 digits
      how_many += 2;
      if (digits[2] == 0) {
        // need to draw all 5 digits
        how_many += 1;
      }
    }
  }

  // calculate start of partial update window; this should really be based on strlen(time_clock.format)...
  x_start = time_clock.x + (NUMBER_WIDTH * (5 - how_many)); // x position + num_width * how many we skipped
  y_start = time_clock.y;                                   // always will be y

  // calculate x_end and y_end
  x_end = x_start + (how_many * NUMBER_WIDTH);
  y_end = y_start + NUMBER_HEIGHT;

  // attempt to malloc space for partial buffer
  buffer_size = (NUMBER_WIDTH/8) * how_many * NUMBER_HEIGHT;
  part_buffer = (unsigned char*)malloc(buffer_size);
  if (part_buffer == 0) return &resp_bool;

  // draw numbers to part_buffer
  for (i=0; i<how_many; i++) {
    x_off = (NUMBER_WIDTH*i)/(100/time_clock.size);
    drawImage(part_buffer, (unsigned char*)number[digits[i]], x_off, 0, time_clock.size, NUMBER_WIDTH, NUMBER_HEIGHT);
  }

  // perform partial refresh
  initDisplay();
  drawScreen();       // set background
  initPartDisplay();

  // enter partial mode
  writeCommand(CMD_ENTER_PART_MODE);

  // set up resolution for partial update window
  writeCommand(CMD_RESOLUTION_SETS);
  writeData(x_start >> 8);
  writeData(x_start & 0xFF);
  writeData(x_end >> 8);
  writeData((x_end & 0xFF) - 1);
  writeData(y_start >> 8);
  writeData(y_start & 0xFF);
  writeData(y_end >> 8);
  writeData((y_end & 0xFF) - 1);
  writeData(0x01);

  // send the partial data over
  sendPartBufferToScreen(part_buffer, true, buffer_size);
  sendPartBufferToScreen(part_buffer, false, buffer_size);

  // free memory
  free(part_buffer);

  // update screen, exit part mode, power down
  updateDisplay();
  writeCommand(CMD_EXIT_PART_MODE);
  pwdnDisplay();

  // return boolean
  resp_bool = true;
  return &resp_bool;
}
void* CMDClearScreen(int args[4]) {
  UARTSendString(">CMD_clear_screen");
  // full init, draw white rect, deep sleep
  initDisplay();
  clearScreen();
  pwdnDisplay();

  // return boolean
  resp_bool = true;
  return &resp_bool;
}
void* CMDUpdateTime(int args[4]) {
  UARTSendString(">CMD_update_time");
  uint8_t month, day, hour, minute;
  time_t time_s;

  // copy over data
  month = args[0];
  day = args[1];
  hour = args[2];
  minute = args[3];

  // adjust for timezone
  if (hour < 5) {
    // same day, just different hour
    hour = hour - 5;
  } else {
    // different day
    hour = hour + 19;
    day = day - 1;
  }

  // generate time_t from components
  time_s = DateTime.makeTime(0, minute, hour, day, month, 2026);

  // update system time
  DateTime.sync(time_s);

  // return boolean
  resp_bool = true;
  return &resp_bool;
}
void* CMDUpdateTimezone(int args[4]) {
  UARTSendString(">CMD_update_timezone");
  // update global variable value
  timezone = args[0];

  // return boolean
  resp_bool = true;
  return &resp_bool;
}
void* CMDUpdateWeather(int args[4]) {
  UARTSendString(">CMD_update_weather");
  char new_weather_data = 'f';
  bool is_ok;

  // pre function defaults
  strcpy(resp_string, "failed to get weather");
  
  // enable WiFi, get data, disable WiFi; if any failures returns 0 length string
  is_ok = true;
  if (enableWiFi()) is_ok = false;
  new_weather_data = getWiFiData();
  if (new_weather_data == 'f') is_ok = false;
  if (disableWiFi()) displayError(13);

  // check is_ok
  if (!is_ok) {
    // make sure WiFi is disabled, return failure
    disableWiFi();
    return resp_string;
  }

  // result is good, update weather; return result
  weather.type = new_weather_data;

  // return weather string
  if (new_weather_data == 's') strcpy(resp_string, "sunny");
  if (new_weather_data == 'r') strcpy(resp_string, "rainy");
  if (new_weather_data == 'c') strcpy(resp_string, "cloudy");
  if (new_weather_data == 'i') strcpy(resp_string, "snowy");
  return resp_string;
}
void* CMDGetWiFiStatus(int args[4]) {
  UARTSendString(">CMD_get_wifi_status");
  // get current WiFi status
  resp_string[0] = '\0';
  switch (WiFi.status()) {
    case WL_IDLE_STATUS:
    strcpy(resp_string, "idle");
    break;
    case WL_NO_SSID_AVAIL:
    strcpy(resp_string, "no ssid");
    break;
    case WL_SCAN_COMPLETED:
    strcpy(resp_string, "scan completed");
    break;
    case WL_CONNECT_FAILED:
    strcpy(resp_string, "conn. failed");
    break;
    case WL_CONNECTION_LOST:
    strcpy(resp_string, "conn. lost");
    break;
    case WL_CONNECTED:
    strcpy(resp_string, "connected");
    break;
    case WL_DISCONNECTED:
    strcpy(resp_string, "disconnected");
    break;
  }

  // return string
  return resp_string;
}
void* CMDSetWiFiSSID(int args[4]) {
  UARTSendString(">CMD_set_wifi_ssid");
  int n_bytes;
  
  // pre-function defaults
  n_bytes = 0;
  resp_bool = false;

  // copy SSID string to global
  n_bytes = strCopy(wifi_ssid, (char*)(args[0]), RESP_STR_LEN_MAX);

  // check that WiFi password meets requirements, if not: reset pw, return false
  if (n_bytes >= WIFI_SSID_LEN_MAX || n_bytes < WIFI_SSID_LEN_MIN) {
    resetWiFiCreds(WIFI_RESET_SS);
    return &resp_bool;
  }

  // return boolean
  resp_bool = true;
  return &resp_bool;
}
void* CMDSetWiFiPassword(int args[4]) {
  UARTSendString(">CMD_set_wifi_pw");
  int n_bytes;

  // pre-function defaults
  n_bytes = 0;
  resp_bool = false;

  // copy password string to global
  n_bytes = strCopy(wifi_pw, (char*)(args[0]), RESP_STR_LEN_MAX);

  // check that WiFi password meets requirements, if not: reset pw, return false
  if (n_bytes >= WIFI_PW_LEN_MAX || n_bytes < WIFI_PW_LEN_MIN) {
    resetWiFiCreds(WIFI_RESET_PW);
    return &resp_bool;
  }

  // return true
  resp_bool = true;
  return &resp_bool;
}
void* CMDSetClockPosition(int args[4]) {
  UARTSendString(">CMD_set_clock_pos");
  // set clock position, x and y
	time_clock.x = args[0];
  time_clock.y = args[1];

  // return boolean
  resp_bool = true;
  return &resp_bool;
}
void* CMDSetDatePosition(int args[4]) {
  UARTSendString(">CMD_set_date_pos");
  // set date position, x and y
	date.x = args[0];
	date.y = args[1];

  // return boolean
  resp_bool = true;
  return &resp_bool;
}
void* CMDSetWeatherPosition(int args[4]) {
  UARTSendString(">CMD_set_weather_pos");
  // set weather position, x and y
	weather.x = args[0];
	weather.y = args[1];

  // return boolean
  resp_bool = true;
  return &resp_bool;
}
void* CMDSetClockSize(int args[4]) {
  UARTSendString(">CMD_set_clock_size");
  // set clock size
	time_clock.size = args[0];

  // return boolean
  resp_bool = true;
  return &resp_bool;
}
void* CMDSetDateSize(int args[4]) {
  UARTSendString(">CMD_set_date_size");
  // set date size
	date.size = args[0];

  // return boolean
  resp_bool = true;
  return &resp_bool;
}
void* CMDSetWeatherSize(int args[4]) {
  UARTSendString(">CMD_set_weather_size");
  // set weather size
	weather.size = args[0];

  // return boolean
  resp_bool = true;
  return &resp_bool;
}
void* CMDSetBackground(int args[4]) {
  UARTSendString(">CMD_set_background");
  // set background
  background_choice = args[0];

  // return boolean
  resp_bool = true;
  return &resp_bool;
}
void* CMDSetClockType(int args[4]) {
  UARTSendString(">CMD_set_clock_type");
  // set type, cast to a char
	char c = (char)(args[0]);

  // check if valid
  if (c == 'd' || c == 'a') {
    // set type, return true
    time_clock.type = c;
    resp_bool = true;
  } else {
    resp_bool = false;
  }

  // return boolean
  return &resp_bool;
}
void* CMDSetTimeFormat(int args[4]) {
  UARTSendString(">CMD_set_time_format");
  int n_bytes;

  // pre-function defaults
  n_bytes = 0;
  resp_bool = false;

  // copy format string over
  n_bytes = strCopy(time_clock.format, (char*)(args[0]), FORMAT_LEN_MAX);

  // check that format was copied, if not: reset format, return false
  if (n_bytes <= 0) {
    time_clock.format[0] = '\0';
    return &resp_bool;
  }

  // return boolean
  resp_bool = true;
  return &resp_bool;
}
void* CMDSetDateFormat(int args[4]) {
  UARTSendString(">CMD_set_date_format");
  // set format, cast to char*
  int n_bytes;

  // pre-function defaults
  n_bytes = 0;
  resp_bool = false;

  // copy format string over
  n_bytes = strCopy(date.format, (char*)(args[0]), FORMAT_LEN_MAX);

  // check that format was copied, if not: reset format, return false
  if (n_bytes <= 0) {
    date.format[0] = '\0';
    return &resp_bool;
  }

  // return boolean
  resp_bool = true;
  return &resp_bool;
}
void* CMDSetWeatherType(int args[4]) {
  UARTSendString(">CMD_set_weather_type");
  // set format, cast to char
	weather.type = (char)(args[0]);

  // return boolean
  resp_bool = true;
  return &resp_bool;
}
void* CMDEDClock(int args[4]) {
  UARTSendString(">CMD_e/d_clock");
  // set enabled t/f
  time_clock.enabled = false;

  // return boolean
  resp_bool = true;
  return &resp_bool;
}
void* CMDEDDate(int args[4]) {
  UARTSendString(">CMD_e/d_date");
  // set enabled t/f
	date.enabled = (args[0]) ? true : false;

  // return boolean
  resp_bool = true;
  return &resp_bool;
}
void* CMDEDWeather(int args[4]) {
  UARTSendString(">CMD_e/d_weather");
  // set enabled t/f
  weather.enabled = (args[0]) ? true : false;

  // return boolean
  resp_bool = true;
  return &resp_bool;
}

void* CMDTestScreen(int args[4]) {
  UARTSendString(">cmd_test_screen");
  // draws to screen, a test image

  // set time_ms to some test value (20-Apr-26, 14:34 CST)
  DateTime.sync(1776713636);

  // init struct data to display test image
  time_clock.enabled = true;
	time_clock.x = 0;
	time_clock.y = 0;
	time_clock.size = 50;
  time_clock.type = 'd';
  time_clock.format[0] = 'h'; // HH:mm or hh:mm
  time_clock.format[1] = 'h';
  time_clock.format[2] = ':';
  time_clock.format[3] = 'm';
  time_clock.format[4] = 'm';
  time_clock.format[5] = '\0';
	date.enabled = true;
	date.x = 100;
	date.y = 320;
	date.size = 50;
	date.format[0] = 'D';   // DD-MM-YY
  date.format[1] = 'D';
  date.format[2] = '-';
  date.format[3] = 'M';
  date.format[4] = 'M';
  date.format[5] = '-';
  date.format[6] = 'Y';
  date.format[7] = 'Y';
  date.format[8] = '\0';
	weather.enabled = true;
	weather.x = 360;
	weather.y = 10;
	weather.size = 100;
	weather.type = 'r';     // cloudy='c', sunny='s', rainy='r' icy='i'

  // draw screen
  initDisplay();
  drawScreen();
  updateDisplay();
  pwdnDisplay();

  // return boolean, success
  resp_bool = true;
  return &resp_bool;
}

// main loop
void loop() {
	int args[4] = {0, 0, 0, 0};			// argument values for passing to mini-funcs
	char command = '0';							// command character specified
	int cmd_index = 0;							// index in commands[] array for command
	void* return_val;								// pointer to whatever the mini-func returned

	// periodic function for idle state
	periodic();

	// if any pending data in RX buffer, process it
	if (Serial.available()) {
		// process this new data
		command = processUART();
	} else {
		// return without executing
		return;
	}

	// if no-op, skip checking / executing
	if (command == '0') return;

	// check command
	if (!checkCommand(command, &cmd_index)) {
		// inform of failure, send help, return
		UARTSendString("!unknown command");
		return;
	}

	// check number of arguments
	if (!checkNArguments(cmd_index)) {
		// inform of failure, return
		UARTSendString("!incorrect number of arguments");
		return;
	}

	// check arguments
	if (!checkEachArgument(cmd_index, args)) {
		// inform of failure, return
		UARTSendString("!error parsing arguments");
		return;
	}

	// start a timer for timeout, execute command
	return_val = executeCMD(cmd_index, args);

  // handle response, stop timer
  handleRESP(cmd_index, return_val);
}