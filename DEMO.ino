#include <Arduino_GFX_Library.h>
#include <Arduino_GC9B72.h>

#define TFT_BL   7
#define TFT_CS   8
#define TFT_DC   9
#define TFT_RST  10
#define TFT_MOSI 11
#define TFT_SCLK 12

Arduino_DataBus *bus = new Arduino_ESP32SPI(TFT_DC, TFT_CS, TFT_SCLK, TFT_MOSI, GFX_NOT_DEFINED);
Arduino_GFX *gfx = new Arduino_GC9B72(bus, TFT_RST, 0, false, 360, 360);
Arduino_Canvas *canvas = new Arduino_Canvas(360, 360, gfx);

int rezim = 0;
unsigned long poslednaZmena = 0;
int rpm = 4800;
int smer = 60;

// Farby inšpirované jednotlivými témami
#define COL_DARK_GRAY  0x2104
#define COL_BMW_ORANGE 0xFB20
#define COL_PURPLE     0x981F
#define COL_AUDI_RED   0xF800
#define COL_MERC_ORNG  0xFC60

void setup() {
  pinMode(TFT_BL, OUTPUT);
  digitalWrite(TFT_BL, HIGH);

  if (!canvas->begin(40000000)) {
    while (1);
  }
}

// Pomocná funkcia pre vycentrovaný text
void drawCenteredText(String txt, int y, uint8_t size, uint16_t color) {
  int16_t x1, y1;
  uint16_t w, h;
  canvas->setTextSize(size);
  canvas->getTextBounds(txt, 0, 0, &x1, &y1, &w, &h);
  canvas->setCursor((360 - w) / 2, y);
  canvas->setTextColor(color);
  canvas->print(txt);
}

// Kreslenie čísel 0 - 7 po kružnici
void drawScaleNumbers(int r, uint16_t normalCol, uint16_t redlineCol, int redStart) {
  canvas->setTextSize(2);
  for (int i = 0; i <= 7; i++) {
    float deg = map(i, 0, 7, 135, 405);
    float rad = deg * DEG_TO_RAD;
    int tx = 180 + cos(rad) * r - 6;
    int ty = 180 + sin(rad) * r - 8;
    canvas->setCursor(tx, ty);
    canvas->setTextColor(i >= redStart ? redlineCol : normalCol);
    canvas->print(i);
  }
}

// 1. Vzhľad: EST HP + RPM + PEAK HP (1. obrázok)
void screenGhostRace(int val) {
  int uhol = map(val, 0, 7000, 135, 405);
  canvas->fillArc(180, 180, 174, 158, 135, 405, COL_DARK_GRAY);
  if (uhol > 135) {
    int zltyKoniec = min(uhol, 345);
    canvas->fillArc(180, 180, 174, 158, 135, zltyKoniec, RGB565_YELLOW);
    if (uhol > 345) {
      canvas->fillArc(180, 180, 174, 158, 345, uhol, RGB565_RED);
    }
  }
  drawScaleNumbers(135, RGB565_CYAN, RGB565_RED, 6);

  int hp = map(val, 0, 7000, 25, 278);
  drawCenteredText("EST   HP", 82, 2, RGB565_LIGHTGREY);
  drawCenteredText(String(hp), 108, 4, RGB565_YELLOW);

  drawCenteredText(String(val), 165, 6, RGB565_WHITE);
  drawCenteredText("RPM", 225, 2, RGB565_LIGHTGREY);

  drawCenteredText("PEAK   278   HP", 268, 2, RGB565_WHITE);
  canvas->fillArc(180, 180, 174, 162, 55, 125, RGB565_RED);
}

// 2, 3, 6. Klasický oblúkový budík (BMW Orange / Purple / Audi Red)
void screenClassicArc(int val, uint16_t mainCol, uint16_t txtCol, bool redZone) {
  int uhol = map(val, 0, 7000, 135, 405);
  canvas->fillArc(180, 180, 172, 154, 135, 405, COL_DARK_GRAY);
  if (uhol > 135) {
    canvas->fillArc(180, 180, 172, 154, 135, uhol, mainCol);
  }
  drawScaleNumbers(132, txtCol, redZone ? RGB565_RED : txtCol, 6);

  drawCenteredText(String(val), 158, 6, txtCol);
  drawCenteredText("RPM", 245, 3, txtCol);
}

// 4. Paličkový otáčkomer s digitálnym údajom vpravo dole (4. obrázok)
void screenTickGauge(int val) {
  int aktivnePalicky = map(val, 0, 7000, 0, 54);
  for (int i = 0; i <= 54; i++) {
    float deg = map(i, 0, 54, 110, 410);
    float rad = deg * DEG_TO_RAD;
    int r1 = 172;
    int r2 = (i % 7 == 0) ? 148 : 156;
    uint16_t c = (i <= aktivnePalicky) ? (i > 44 ? RGB565_RED : RGB565_CYAN) : COL_DARK_GRAY;
    canvas->drawLine(180 + cos(rad) * r2, 180 + sin(rad) * r2, 180 + cos(rad) * r1, 180 + sin(rad) * r1, c);
  }

  canvas->setTextSize(3);
  for (int i = 0; i <= 7; i++) {
    float deg = map(i, 0, 7, 110, 410);
    float rad = deg * DEG_TO_RAD;
    int tx = 180 + cos(rad) * 124 - 8;
    int ty = 180 + sin(rad) * 124 - 10;
    canvas->setCursor(tx, ty);
    canvas->setTextColor(RGB565_WHITE);
    canvas->print(i);
  }

  drawCenteredText("RPM", 135, 2, RGB565_LIGHTGREY);

  canvas->setTextSize(4);
  canvas->setTextColor(RGB565_RED);
  canvas->setCursor(165, 238);
  canvas->print(val);
}

// 5. Biely prstenec s ručičkou a x1000 dole (5. obrázok)
void screenNeedleGauge(int val) {
  canvas->drawCircle(180, 180, 174, COL_DARK_GRAY);
  canvas->drawCircle(180, 180, 173, RGB565_WHITE);

  drawScaleNumbers(136, RGB565_WHITE, RGB565_RED, 6);

  // Oranžová ručička po obvode
  float deg = map(val, 0, 7000, 135, 405);
  float rad = deg * DEG_TO_RAD;
  canvas->drawLine(180 + cos(rad) * 115, 180 + sin(rad) * 115, 180 + cos(rad) * 168, 180 + sin(rad) * 168, COL_MERC_ORNG);
  canvas->drawLine(180 + cos(rad + 0.02) * 115, 180 + sin(rad + 0.02) * 115, 180 + cos(rad + 0.02) * 168, 180 + sin(rad + 0.02) * 168, COL_MERC_ORNG);

  drawCenteredText(String(val), 155, 6, RGB565_WHITE);
  drawCenteredText("RPM", 215, 2, RGB565_LIGHTGREY);
  drawCenteredText("x1000", 275, 2, COL_MERC_ORNG);
}

void loop() {
  // Prepnutie témy každé 4 sekundy
  if (millis() - poslednaZmena > 4000) {
    poslednaZmena = millis();
    rezim = (rezim + 1) % 6;
  }

  // Plynulá simulácia pohybu otáčok
  rpm += smer;
  if (rpm >= 6600 || rpm <= 1200) {
    smer = -smer;
  }

  canvas->fillScreen(RGB565_BLACK);

  switch (rezim) {
    case 0: screenGhostRace(rpm); break;
    case 1: screenClassicArc(rpm, COL_BMW_ORANGE, RGB565_WHITE, true); break;
    case 2: screenClassicArc(rpm, COL_PURPLE, RGB565_WHITE, false); break;
    case 3: screenTickGauge(rpm); break;
    case 4: screenNeedleGauge(rpm); break;
    case 5: screenClassicArc(rpm, COL_AUDI_RED, COL_AUDI_RED, false); break;
  }

  canvas->flush();
  delay(25);
}
