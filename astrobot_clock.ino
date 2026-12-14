// Astrobot Clock —  animated display bot
// Eyes, clock, vibration-reactive hearts
// 100% baseado em: https://github.com/pipozoft/astrobot
// Adaptado para suas ligações de pinos

#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <ThreeWire.h>  
#include <RtcDS1302.h>
#include "pixel_data.h"
#include "notes.h"

// ============================================================
// Pin Mapping (suas ligações com HARDWARE SPI)
// ============================================================

#define TFT_CS    A4   // Chip Select
#define TFT_RST   A5   // Reset
#define TFT_DC    A3   // Data/Command
#define TFT_BL    A0   // Backlight
#define VIBRATION_SENSOR A7
#define THRESHOLD 1000

ThreeWire myWire(3, 4, 2); 
RtcDS1302<ThreeWire> Rtc(myWire);

// ============================================================
// Objects - Hardware SPI and RTC
// ============================================================

// Para Hardware SPI: Adafruit_ST7735(CS, DC, RST)
// MOSI=11, SCLK=13 são automáticos
Adafruit_ST7735 tft(TFT_CS, TFT_DC, TFT_RST);

// Simple RTC reading (uses milliseconds from Arduino as fallback)
unsigned long rtc_offset = 0;

#define countof(a) (sizeof(a) / sizeof(a[0]))

enum State {
  SHOW_EYES,
  SHOW_DATE,
  VIBRATION_DETECTED,
};

// Forward declarations and global state
State previousState = SHOW_DATE;  // Start different from currentState so first loop triggers draw
State currentState = SHOW_EYES;
unsigned long stateChangeMillis = 0;
const unsigned long stateChangeIntervalTimer = 5500;
const unsigned long stateChangeIntervalEye = 10000;
const unsigned long stateChangeIntervalHeart = 6000;
unsigned long animation_started = 0;
int animation_loop = 0;
uint8_t current_hour = 0;
uint8_t current_minute = 0;
uint8_t current_day = 14;      // Dia (padrão: 14)
uint8_t current_month = 12;    // Mês (padrão: Dezembro)
uint16_t current_year = 2026;  // Ano completo (padrão: 2026)
uint8_t current_dow = 1;       // Dia da semana (1=Mon, 2=Tue, ... 7=Sun)
unsigned long animation_interval = 500;

// Forward function declarations
void setupLCD();
void clearScreen();
void printDate(uint8_t hour, uint8_t minute, uint8_t day, uint8_t month, uint16_t year, uint8_t dow);
int drawEyes(int frame);
int drawHearts(int frame);

void setupLCD() {
  Serial.println(">>> Iniciando LCD...");
  pinMode(TFT_BL, OUTPUT);
  digitalWrite(TFT_BL, HIGH);
  tft.initR(INITR_BLACKTAB);
  tft.setRotation(1);
  tft.fillScreen(ST7735_BLACK);
  Serial.println(">>> LCD PRONTO!");
}

void setupRTC() {
  Serial.println(">>> Iniciando RTC...");
  Rtc.Begin();

  Rtc.SetIsWriteProtected(false);
  Rtc.SetIsRunning(true);

  // Define a hora usando a data/hora de compilação do computador
  // (Ou defina manualmente: RtcDateTime(2026, 12, 14, 10, 56, 0))
  RtcDateTime compiled = RtcDateTime(__DATE__, __TIME__);

  if (!Rtc.IsDateTimeValid() || Rtc.GetDateTime() < compiled) {
    Serial.println(">>> Sincronizando RTC com hora do PC...");
    Rtc.SetDateTime(compiled);
  }

  RtcDateTime verify = Rtc.GetDateTime();
  Serial.print(">>> Hora no RTC após set: ");
  if (verify.Hour() < 10) Serial.print("0");
  Serial.print(verify.Hour());
  Serial.print(":");
  if (verify.Minute() < 10) Serial.print("0");
  Serial.print(verify.Minute());
  Serial.print(":");
  if (verify.Second() < 10) Serial.print("0");
  Serial.println(verify.Second());
}

void updateTimeFromRTC() {
  RtcDateTime now = Rtc.GetDateTime();
  
  current_hour   = now.Hour();
  current_minute = now.Minute();
  current_day    = now.Day();
  current_month  = now.Month();
  current_year   = now.Year();
  
  // Na Rtc by Makuna: 0=Domingo, 1=Segunda ... 6=Sábado
  // Seu array weekdays[] usa: 1=Monday ... 7=Sunday
  uint8_t dow = now.DayOfWeek();
  current_dow = (dow == 0) ? 7 : dow;

  static unsigned long lastDebugRTC = 0;
  if (millis() - lastDebugRTC > 5000) {
    Serial.print("DEBUG RTC: ");
    Serial.print(current_hour);
    Serial.print(":");
    Serial.print(current_minute);
    Serial.print(":");
    Serial.print(now.Second());
    Serial.print(" | DOW:");
    Serial.println(current_dow);
    lastDebugRTC = millis();
  }
}

void setup() {
  Serial.begin(9600);
  delay(500);
  Serial.println("\n========== AstroBot Clock ==========");
  randomSeed(analogRead(0));
  setupLCD();
  setupRTC();
  
  Serial.println(">>> Inicializando estado...");
  // Start with EYES
  currentState = SHOW_EYES;
  stateChangeMillis = millis();
  animation_started = millis();
  animation_loop = 0;
  
  Serial.println(">>> Limpando tela...");
  clearScreen();
  
  Serial.println("====== Setup complete! ======\n");
}

// ============================================================
// Pixel Drawing
// ============================================================

#define PROCESS_PIXEL_ARRAY_DOUBLE(array) process_pixel_array_double(array, sizeof(array) / sizeof(array[0]))
#define PROCESS_PIXEL_ARRAY_DOUBLE_INVERT(array) process_pixel_array_double_invert(array, sizeof(array) / sizeof(array[0]))

uint16_t currentColor;

void setColor(uint16_t c) { currentColor = c; }

void process_pixel_array_double(unsigned char pixels[][2], int size) {
  for (int i = 0; i < size; i++) {
    int x = pgm_read_byte(&pixels[i][0]);
    int y = pgm_read_byte(&pixels[i][1]);
    tft.drawPixel(x, y, currentColor);
    tft.drawPixel(x + 80, y, currentColor);
  }
}

void process_pixel_array_double_invert(unsigned char pixels[][2], int size) {
  for (int i = 0; i < size; i++) {
    int x = 77 - pgm_read_byte(&pixels[i][0]);
    int y = pgm_read_byte(&pixels[i][1]);
    tft.drawPixel(x, y, currentColor);
    tft.drawPixel(x + 80, y, currentColor);
  }
}

void setBlackColor()   { setColor(ST7735_BLACK); }
void setEyeColor()     { setColor(ST7735_BLUE); }
void setHeartColor()   { setColor(tft.color565(255, 0, 0)); }

// ============================================================
// Clock Display
// ============================================================

void printDate(uint8_t hour, uint8_t minute, uint8_t day, uint8_t month, uint16_t year, uint8_t dow) {
  // Dias da semana completos em inglês (1=Monday, 2=Tuesday, ... 7=Sunday)
  const char* weekdays[] = {"", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday"};
  
  // Hora em formato 24h (sem AM/PM)
  char time_str[6];
  time_str[0] = '0' + hour / 10;
  time_str[1] = '0' + hour % 10;
  time_str[2] = ':';
  time_str[3] = '0' + minute / 10;
  time_str[4] = '0' + minute % 10;
  time_str[5] = '\0';
  
  // Hora grande no CENTRO, MAIS ACIMA
  tft.setTextColor(ST7735_WHITE, ST7735_BLACK);
  tft.setTextSize(4);
  tft.setCursor(15, 25);  // Movido de 45 para 25 (mais acima)
  tft.println(time_str);
  
  // Dia da semana (nome completo) - MAIOR
  tft.setTextSize(2);
  tft.setTextColor(ST7735_GREEN, ST7735_BLACK);
  tft.setCursor(10, 60);  // Ajustado para centralizar
  tft.println(weekdays[dow % 8]);  // Garante índice válido
  
  // Data em formato DD/MM/YYYY (ano completo)
  tft.setTextSize(2);
  tft.setTextColor(ST7735_CYAN, ST7735_BLACK);
  tft.setCursor(10, 95);
  
  // Montar string de data com ano completo
  char date_str[11];
  date_str[0] = '0' + day / 10;
  date_str[1] = '0' + day % 10;
  date_str[2] = '/';
  date_str[3] = '0' + month / 10;
  date_str[4] = '0' + month % 10;
  date_str[5] = '/';
  
  // Converter ano para string (YYYY)
  uint16_t y = year;
  date_str[6] = '0' + (y / 1000);
  y = y % 1000;
  date_str[7] = '0' + (y / 100);
  y = y % 100;
  date_str[8] = '0' + (y / 10);
  date_str[9] = '0' + (y % 10);
  date_str[10] = '\0';
  
  tft.println(date_str);
}

// ============================================================
// Eye Animation
// ============================================================

int drawEyes(int frame) {
  int step = frame % 16;
  animation_interval = 300;  // Mais rápido

  if (step == 0) {
    tft.fillRect(0, 35, 160, 50, ST7735_BLACK);
    setEyeColor();
    PROCESS_PIXEL_ARRAY_DOUBLE(white_pixels_astrobot1);
    animation_interval = 300;  // Reduzido de 1000-10000
  } else if (step == 1 || step == 7) {
    setEyeColor(); PROCESS_PIXEL_ARRAY_DOUBLE(white_pixels_astrobot2);
    setBlackColor(); PROCESS_PIXEL_ARRAY_DOUBLE(black_pixels_astrobot2);
  } else if (step == 2 || step == 6) {
    setEyeColor(); PROCESS_PIXEL_ARRAY_DOUBLE(white_pixels_astrobot3);
    setBlackColor(); PROCESS_PIXEL_ARRAY_DOUBLE(black_pixels_astrobot3);
  } else if (step == 3 || step == 5) {
    setEyeColor(); PROCESS_PIXEL_ARRAY_DOUBLE(white_pixels_astrobot4);
    setBlackColor(); PROCESS_PIXEL_ARRAY_DOUBLE(black_pixels_astrobot4);
  } else if (step == 4) {
    setEyeColor(); PROCESS_PIXEL_ARRAY_DOUBLE(white_pixels_astrobot5);
    setBlackColor(); PROCESS_PIXEL_ARRAY_DOUBLE(black_pixels_astrobot5);
    animation_interval = 500;  // Pausa antes de piscar
  } else if (step == 8) {
    tft.fillRect(0, 35, 160, 50, ST7735_BLACK);
    setEyeColor();
    PROCESS_PIXEL_ARRAY_DOUBLE_INVERT(white_pixels_astrobot1);
    animation_interval = 300;
  } else if (step == 9 || step == 15) {
    setEyeColor(); PROCESS_PIXEL_ARRAY_DOUBLE_INVERT(white_pixels_astrobot2);
    setBlackColor(); PROCESS_PIXEL_ARRAY_DOUBLE_INVERT(black_pixels_astrobot2);
  } else if (step == 10 || step == 14) {
    setEyeColor(); PROCESS_PIXEL_ARRAY_DOUBLE_INVERT(white_pixels_astrobot3);
    setBlackColor(); PROCESS_PIXEL_ARRAY_DOUBLE_INVERT(black_pixels_astrobot3);
  } else if (step == 11 || step == 13) {
    setEyeColor(); PROCESS_PIXEL_ARRAY_DOUBLE_INVERT(white_pixels_astrobot4);
    setBlackColor(); PROCESS_PIXEL_ARRAY_DOUBLE_INVERT(black_pixels_astrobot4);
  } else if (step == 12) {
    setEyeColor(); PROCESS_PIXEL_ARRAY_DOUBLE_INVERT(white_pixels_astrobot5);
    setBlackColor(); PROCESS_PIXEL_ARRAY_DOUBLE_INVERT(black_pixels_astrobot5);
    animation_interval = 500;
  }
  return frame;
}

// ============================================================
// Heart Animation
// ============================================================

int drawHearts(int frame) {
  animation_interval = 200;
  int s = frame % 13;
  if (s == 0) { setHeartColor(); PROCESS_PIXEL_ARRAY_DOUBLE(white_pixels_astrobot11); }
  else if (s == 1) { setHeartColor(); PROCESS_PIXEL_ARRAY_DOUBLE(white_pixels_astrobot12); }
  else if (s == 2) { setHeartColor(); PROCESS_PIXEL_ARRAY_DOUBLE(white_pixels_astrobot13); }
  else if (s == 3) { setHeartColor(); PROCESS_PIXEL_ARRAY_DOUBLE(white_pixels_astrobot14); }
  else if (s == 4) { setHeartColor(); PROCESS_PIXEL_ARRAY_DOUBLE(white_pixels_astrobot15); }
  else if (s == 5) { setHeartColor(); PROCESS_PIXEL_ARRAY_DOUBLE(white_pixels_astrobot16); }
  else if (s == 6) { setHeartColor(); PROCESS_PIXEL_ARRAY_DOUBLE(white_pixels_astrobot17); }
  else if (s == 7) { setBlackColor(); PROCESS_PIXEL_ARRAY_DOUBLE(white_pixels_astrobot16); }
  else if (s == 8) { setBlackColor(); PROCESS_PIXEL_ARRAY_DOUBLE(white_pixels_astrobot15); }
  else if (s == 9) { setBlackColor(); PROCESS_PIXEL_ARRAY_DOUBLE(white_pixels_astrobot14); }
  else if (s == 10) { setBlackColor(); PROCESS_PIXEL_ARRAY_DOUBLE(white_pixels_astrobot13); }
  else if (s == 11) { setBlackColor(); PROCESS_PIXEL_ARRAY_DOUBLE(white_pixels_astrobot12); }
  else { setBlackColor(); PROCESS_PIXEL_ARRAY_DOUBLE(white_pixels_astrobot11); }
  return frame;
}

void clearScreen() { tft.fillScreen(ST7735_BLACK); }

// ============================================================
// Melody Player
// ============================================================

int melodyPin;
const int (*melodyNotes)[3];
size_t melodyLen;
int melodyIndex;
unsigned long melodyPhaseStart;
bool melodyActive;
bool melodyPlaying;

void startMelody(int pin, const int notes[][3], size_t len) {
  melodyPin = pin;
  melodyNotes = notes;
  melodyLen = len;
  melodyIndex = 0;
  melodyActive = true;
  melodyPlaying = true;
  melodyPhaseStart = millis();
  tone(melodyPin, melodyNotes[0][0]);
}

void updateMelody() {
  if (!melodyActive || melodyIndex >= melodyLen) return;
  unsigned long now = millis();
  unsigned long elapsed = now - melodyPhaseStart;
  if (melodyPlaying) {
    if (elapsed >= melodyNotes[melodyIndex][1]) {
      noTone(melodyPin);
      if (melodyNotes[melodyIndex][2] > 0) {
        melodyPlaying = false;
        melodyPhaseStart = now;
      } else {
        melodyIndex++;
        if (melodyIndex >= melodyLen) {
          melodyActive = false;
        } else {
          melodyPhaseStart = now;
          tone(melodyPin, melodyNotes[melodyIndex][0]);
        }
      }
    }
  } else {
    if (elapsed >= melodyNotes[melodyIndex][2]) {
      melodyIndex++;
      if (melodyIndex >= melodyLen) {
        melodyActive = false;
      } else {
        melodyPlaying = true;
        melodyPhaseStart = now;
        tone(melodyPin, melodyNotes[melodyIndex][0]);
      }
    }
  }
}

bool isMelodyDone() { return !melodyActive; }

// ============================================================
// Main Loop
// ============================================================

void loop() {
  int vibrationValue = analogRead(VIBRATION_SENSOR);
  unsigned long currentMillis = millis();
  
  // Atualizar hora do RTC a cada loop
  updateTimeFromRTC();
  
  static unsigned long lastDebug = 0;
  if (currentMillis - lastDebug > 2000) {
    Serial.print("Loop running... State: ");
    Serial.print(currentState);
    Serial.print(" | Time: ");
    
    if (current_hour < 10) Serial.print("0");
    Serial.print(current_hour);
    Serial.print(":");
    
    if (current_minute < 10) Serial.print("0");
    Serial.println(current_minute);
    
    lastDebug = currentMillis;
  }

  if (vibrationValue > THRESHOLD) {
    Serial.println(">>> Vibration detected");
    currentState = VIBRATION_DETECTED;
  } else {
    if (previousState == SHOW_EYES && currentMillis - stateChangeMillis >= stateChangeIntervalEye) {
      currentState = SHOW_DATE;
    } else if (previousState == SHOW_DATE && currentMillis - stateChangeMillis >= stateChangeIntervalTimer) {
      currentState = SHOW_EYES;
    } else if (previousState == VIBRATION_DETECTED && currentMillis - stateChangeMillis >= stateChangeIntervalHeart) {
      currentState = SHOW_EYES;
}
  }

  if (currentState != previousState) {
    Serial.print(">>> State changed from ");
    Serial.print(previousState);
    Serial.print(" to ");
    Serial.println(currentState);
    
    if (previousState == VIBRATION_DETECTED) {
      noTone(melodyPin);
      melodyActive = false;
    }
    stateChangeMillis = currentMillis;
    animation_started = currentMillis;
    animation_loop = 0;
    clearScreen();

    switch (currentState) {
      case VIBRATION_DETECTED:
        Serial.println(">>> Drawing hearts");
        animation_loop = drawHearts(animation_loop);
        break;
      case SHOW_EYES:
        Serial.println(">>> Drawing eyes");
        animation_loop = drawEyes(animation_loop);
        break;
      case SHOW_DATE:
        Serial.println(">>> Drawing date");
        printDate(current_hour, current_minute, current_day, current_month, current_year, current_dow);
        break;
    }
    
    previousState = currentState;  // Update AFTER drawing
  }

  if (currentMillis - animation_started > animation_interval) {
    animation_started = currentMillis;
    animation_loop++;
    switch (currentState) {
      case VIBRATION_DETECTED:
        animation_loop = drawHearts(animation_loop);
        break;
      case SHOW_EYES:
        animation_loop = drawEyes(animation_loop);
        break;
      default: break;
    }
  }
}
