/* Tamagotchi-like Game for ESP32-CYD (ESP32-2432S028R)
   Uses TFT_eSPI and XPT2046_Touchscreen with correct SPIClass for CYD
   Based on RandomNerdTutorials + Tamagotchi demo
*/

#include <SPI.h>
#include <TFT_eSPI.h>
#include <XPT2046_Touchscreen.h>
#include <Preferences.h>

TFT_eSPI tft = TFT_eSPI();
Preferences prefs;

// -------------------- Touchscreen Pins (CYD) --------------------
#define XPT2046_IRQ 36   // T_IRQ
#define XPT2046_MOSI 32  // T_DIN
#define XPT2046_MISO 39  // T_OUT
#define XPT2046_CLK 25   // T_CLK
#define XPT2046_CS 33    // T_CS

SPIClass touchscreenSPI = SPIClass(VSPI);
XPT2046_Touchscreen touchscreen(XPT2046_CS, XPT2046_IRQ);

// Screen size
#define SCREEN_WIDTH 320
#define SCREEN_HEIGHT 240

// -------------------- Pet State --------------------
struct PetState {
  uint8_t hunger;      // 0 (full) .. 100 (starved)
  uint8_t happiness;   // 0..100
  uint8_t cleanliness; // 0..100
} pet;

unsigned long lastUpdate = 0;
const unsigned long TICK_INTERVAL = 10000; // 10s decay

// -------------------- UI --------------------
struct Button { int x,y,w,h; const char* label; };
const int BTN_W = 90;
const int BTN_H = 36;
const int BTN_Y = 190;
const int BTN_SPACER = 10;
Button buttons[3];

void setupButtons() {
  int sx = (SCREEN_WIDTH - (3*BTN_W + 2*BTN_SPACER)) / 2;
  buttons[0] = { sx, BTN_Y, BTN_W, BTN_H, "FEED" };
  buttons[1] = { sx+BTN_W+BTN_SPACER, BTN_Y, BTN_W, BTN_H, "PLAY" };
  buttons[2] = { sx+2*(BTN_W+BTN_SPACER), BTN_Y, BTN_W, BTN_H, "CLEAN" };
}

void drawButton(const Button &b, bool pressed=false) {
  tft.fillRoundRect(b.x, b.y, b.w, b.h, 6, pressed?TFT_DARKGREY:TFT_LIGHTGREY);
  tft.drawRoundRect(b.x, b.y, b.w, b.h, 6, TFT_BLACK);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_BLACK, pressed?TFT_DARKGREY:TFT_LIGHTGREY);
  tft.drawString(b.label, b.x+b.w/2, b.y+b.h/2);
}

void drawStatBar(int x, int y, const char* label, uint8_t value) {
  tft.setTextDatum(ML_DATUM);
  tft.setTextColor(TFT_BLACK, TFT_WHITE);
  tft.drawString(label, x, y+6);

  int barX = x + 70;
  int barW = SCREEN_WIDTH - barX - 12;
  int barH = 10;
  tft.drawRect(barX, y+2, barW, barH, TFT_BLACK);
  int fill = map(value, 0, 100, 0, barW);
  uint16_t col = TFT_GREEN;
  if (strcmp(label,"HUNGER")==0) {
    col = (value>70)?TFT_RED:(value>40?TFT_ORANGE:TFT_GREEN);
  } else {
    col = (value>60)?TFT_GREEN:(value>30?TFT_ORANGE:TFT_RED);
  }
  tft.fillRect(barX+1, y+3, max(0,fill-1), barH-2, col);
}

void drawUI() {
  tft.fillScreen(TFT_WHITE);
  tft.setTextDatum(TC_DATUM);
  tft.setTextSize(2);
  tft.setTextColor(TFT_BLACK, TFT_WHITE);
  tft.drawString("TamaCYD", SCREEN_WIDTH/2, 6);

  int cx = SCREEN_WIDTH/2;
  int cy = 90;
  int r = 48;

  // Face
  tft.fillCircle(cx, cy, r, TFT_YELLOW);
  tft.drawCircle(cx, cy, r, TFT_BLACK);

  // Eyes (happiness)
  int eyeY = cy-8;
  if (pet.happiness > 60) {
    tft.fillCircle(cx-18, eyeY, 8, TFT_BLACK);
    tft.fillCircle(cx+18, eyeY, 8, TFT_BLACK);
  } else if (pet.happiness > 30) {
    tft.fillRect(cx-26, eyeY-4, 16, 8, TFT_BLACK);
    tft.fillRect(cx+10, eyeY-4, 16, 8, TFT_BLACK);
  } else {
    tft.drawLine(cx-26, eyeY, cx-10, eyeY+6, TFT_BLACK);
    tft.drawLine(cx+26, eyeY, cx+10, eyeY+6, TFT_BLACK);
  }

  // Mouth (hunger)
  if (pet.hunger < 40) {
    tft.fillCircle(cx, cy+18, 8, TFT_RED);
    tft.drawCircle(cx, cy+18, 8, TFT_BLACK);
  } else if (pet.hunger < 75) {
    tft.drawLine(cx-12, cy+18, cx+12, cy+18, TFT_BLACK);
  } else {
    tft.drawLine(cx-12, cy+22, cx+12, cy+16, TFT_BLACK);
  }

  // Stats
  drawStatBar(12, 140, "HUNGER", pet.hunger);
  drawStatBar(12, 160, "HAPPY", pet.happiness);
  drawStatBar(12, 180, "CLEAN", pet.cleanliness);

  // Buttons
  for (int i=0;i<3;i++) drawButton(buttons[i], false);
}

void saveState() {
  prefs.begin("tama", false);
  prefs.putUChar("h", pet.hunger);
  prefs.putUChar("a", pet.happiness);
  prefs.putUChar("c", pet.cleanliness);
  prefs.end();
}

void handleButton(int idx) {
  switch(idx) {
    case 0: // Feed
      pet.hunger = (pet.hunger>=20)?pet.hunger-20:0;
      pet.happiness = min(100,(int)pet.happiness+6);
      break;
    case 1: // Play
      pet.happiness = min(100,(int)pet.happiness+15);
      pet.hunger = min(100,(int)pet.hunger+8);
      pet.cleanliness = max(0,(int)pet.cleanliness-4);
      break;
    case 2: // Clean
      pet.cleanliness = min(100,(int)pet.cleanliness+30);
      pet.happiness = min(100,(int)pet.happiness+5);
      break;
  }
  saveState();
  drawUI();
}

bool inButton(int x,int y,const Button&b) {
  return (x>=b.x && x<=b.x+b.w && y>=b.y && y<=b.y+b.h);
}

// -------------------- Setup --------------------
void setup() {
  Serial.begin(115200);

  // Init TFT
  tft.init();
  tft.setRotation(1);

  // Init touch
  touchscreenSPI.begin(XPT2046_CLK, XPT2046_MISO, XPT2046_MOSI, XPT2046_CS);
  touchscreen.begin(touchscreenSPI);
  touchscreen.setRotation(1);

  // Init state
  prefs.begin("tama", false);
  pet.hunger = prefs.getUChar("h", 30);
  pet.happiness = prefs.getUChar("a", 70);
  pet.cleanliness = prefs.getUChar("c", 80);
  prefs.end();

  setupButtons();
  drawUI();
  lastUpdate = millis();
}

// -------------------- Loop --------------------
void loop() {
  unsigned long now = millis();

  // Stat decay
  if (now - lastUpdate >= TICK_INTERVAL) {
    lastUpdate = now;
    pet.hunger = min(100,(int)pet.hunger+3);
    pet.happiness = max(0,(int)pet.happiness-2);
    pet.cleanliness = max(0,(int)pet.cleanliness-1);
    saveState();
    drawUI();
  }

  // Touch handling
  if (touchscreen.tirqTouched() && touchscreen.touched()) {
    TS_Point p = touchscreen.getPoint();
    int tx = map(p.x, 200, 3700, 1, SCREEN_WIDTH);
    int ty = map(p.y, 240, 3800, 1, SCREEN_HEIGHT);

    for (int i=0;i<3;i++) {
      if (inButton(tx,ty,buttons[i])) {
        drawButton(buttons[i],true);
        delay(150);
        handleButton(i);
        drawButton(buttons[i],false);
      }
    }
    delay(150);
  }
}
