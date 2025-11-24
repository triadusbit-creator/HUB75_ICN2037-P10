#include <Arduino.h>

// Конфигурация панели 32x16, 1/2 scan
#define PANEL_WIDTH 32
#define PANEL_HEIGHT 16

// Пины
#define R1 25
#define G1 26
#define B1_PIN 27
#define R2 14
#define G2 12
#define B2 13
#define A 23
#define B 19
#define C 5
#define D 17
#define LAT 4
#define OE 15
#define CLK 16

// LED mapping table based on provided image
// Maps physical (row, col) to LED chain number
const uint16_t LED_MAP[16][32] = {
  {24,23,22,21,20,19,18,17,56,55,54,53,52,51,50,49,88,87,86,85,84,83,82,81,120,119,118,117,116,115,114,113},
  {152,151,150,149,148,147,146,145,184,183,182,181,180,179,178,177,216,215,214,213,212,211,210,209,248,247,246,245,244,243,242,241},
  {25,26,27,28,29,30,31,32,57,58,59,60,61,62,63,64,89,90,91,92,93,94,95,96,121,122,123,124,125,126,127,128},
  {153,154,155,156,157,158,159,160,185,186,187,188,189,190,191,192,217,218,219,220,221,222,223,224,249,250,251,252,253,254,255,256},
  {8,7,6,5,4,3,2,1,40,39,38,37,36,35,34,33,72,71,70,69,68,67,66,65,104,103,102,101,100,99,98,97},
  {136,135,134,133,132,131,130,129,168,167,166,165,164,163,162,161,200,199,198,197,196,195,194,193,232,231,230,229,228,227,226,225},
  {9,10,11,12,13,14,15,16,41,42,43,44,45,46,47,48,73,74,75,76,77,78,79,80,105,106,107,108,109,110,111,112},
  {137,138,139,140,141,142,143,144,169,170,171,172,173,174,175,176,201,202,203,204,205,206,207,208,233,234,235,236,237,238,239,240}
};

uint16_t framebuffer[PANEL_HEIGHT][PANEL_WIDTH];

// Глобальная заливка цветом: меняем каждые 2 секунды
volatile uint16_t currentColor = 0x001F; // blue по умолчанию
unsigned long lastChange = 0;
int colorIndex = 0;
uint16_t palette[7];
const int paletteSize = 7;

void setupPins() {
  pinMode(R1, OUTPUT);
  pinMode(G1, OUTPUT);
  pinMode(B1_PIN, OUTPUT);
  pinMode(R2, OUTPUT);
  pinMode(G2, OUTPUT);
  pinMode(B2, OUTPUT);
  pinMode(A, OUTPUT);
  pinMode(B, OUTPUT);
  pinMode(C, OUTPUT);
  pinMode(D, OUTPUT);
  pinMode(LAT, OUTPUT);
  pinMode(OE, OUTPUT);
  pinMode(CLK, OUTPUT);
  
  digitalWrite(OE, HIGH);
  digitalWrite(LAT, LOW);
  digitalWrite(CLK, LOW);
}

void setRow(uint8_t row) {
  // Для 1/2 scan используем только линию A
  digitalWrite(A, (row & 0x01) ? HIGH : LOW);
  digitalWrite(B, LOW);
  digitalWrite(C, LOW);
  digitalWrite(D, LOW);
}

void shiftOut(uint16_t color1, uint16_t color2) {
  // Извлекаем RGB из color565
  uint8_t r1 = (color1 >> 11) & 0x1F;
  uint8_t g1 = (color1 >> 5) & 0x3F;
  uint8_t b1 = color1 & 0x1F;
  
  uint8_t r2 = (color2 >> 11) & 0x1F;
  uint8_t g2 = (color2 >> 5) & 0x3F;
  uint8_t b2 = color2 & 0x1F;
  
  // Простое пороговое значение
  digitalWrite(R1, r1 > 15 ? HIGH : LOW);
  digitalWrite(G1, g1 > 31 ? HIGH : LOW);
  digitalWrite(B1_PIN, b1 > 15 ? HIGH : LOW);
  
  digitalWrite(R2, r2 > 15 ? HIGH : LOW);
  digitalWrite(G2, g2 > 31 ? HIGH : LOW);
  digitalWrite(B2, b2 > 15 ? HIGH : LOW);
  
  digitalWrite(CLK, HIGH);
  digitalWrite(CLK, LOW);
}

void refreshDisplay() {
  for (uint8_t addr = 0; addr < 2; addr++) {
    for (uint8_t cycle = 0; cycle < 8; cycle++) {
      digitalWrite(OE, HIGH);
      digitalWrite(LAT, LOW);
      
      digitalWrite(A, addr);
      digitalWrite(B, LOW);
      digitalWrite(C, LOW); 
      digitalWrite(D, LOW);
      
      // Отправляем 32 пикселя — текущий цвет на оба канала
      uint16_t c = currentColor;
      for (int8_t x = 31; x >= 0; x--) {
        shiftOut(c, c);
      }
      
      digitalWrite(LAT, HIGH);
      digitalWrite(LAT, LOW);
      digitalWrite(OE, LOW);
      
      delayMicroseconds(20);
      digitalWrite(OE, HIGH);
      delayMicroseconds(10);
    }
  }
}

void setPixel(uint8_t x, uint8_t y, uint16_t color) {
  if (x < PANEL_WIDTH && y < PANEL_HEIGHT) {
    framebuffer[y][x] = color;
  }
}

uint16_t color565(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

void clearDisplay() {
  memset(framebuffer, 0, sizeof(framebuffer));
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("=== Custom 1/2 Scan Driver ===");
  
  setupPins();
  clearDisplay();
  
  // Палитра сплошных цветов (RGB565)
  palette[0] = color565(255, 0, 0);   // red
  palette[1] = color565(0, 255, 0);   // green
  palette[2] = color565(0, 0, 255);   // blue
  palette[3] = color565(255, 255, 0); // yellow
  palette[4] = color565(255, 0, 255); // magenta
  palette[5] = color565(0, 255, 255); // cyan
  palette[6] = color565(255, 255, 255); // white
  currentColor = palette[0];
  lastChange = millis();
  
  // Простой тест: рисуем только первые 4 строки разными цветами
  // чтобы понять физический маппинг
  for (int x = 0; x < PANEL_WIDTH; x++) {
    setPixel(x, 0, color565(255, 0, 0));    // Строка 0: красный
    setPixel(x, 1, color565(0, 255, 0));    // Строка 1: зеленый  
    setPixel(x, 2, color565(0, 0, 255));    // Строка 2: синий
    setPixel(x, 3, color565(255, 255, 0));  // Строка 3: желтый
  }
  
  Serial.println("Pattern set");
}

void loop() {
  // Меняем цвет каждые 2000 мс
  unsigned long now = millis();
  if (now - lastChange >= 2000) {
    colorIndex = (colorIndex + 1) % paletteSize;
    currentColor = palette[colorIndex];
    lastChange = now;
  }
  refreshDisplay();
}
