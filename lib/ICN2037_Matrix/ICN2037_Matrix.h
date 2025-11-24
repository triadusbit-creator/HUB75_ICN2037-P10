#ifndef ICN2037_MATRIX_H
#define ICN2037_MATRIX_H

#include <Arduino.h>
#include <driver/i2s.h>

// Параметры из ICN2037_138.ssr
#define MATRIX_WIDTH 32       // CellWidth=32
#define MATRIX_HEIGHT 16      // CellHeight=16 (фактическая высота модуля)
#define SCAN_ROWS 8           // 1/2 scan: 16 строк / 2 = 8 циклов сканирования
#define ROWS_PER_SCAN 2       // Каждый адрес управляет 2 строками одновременно
#define COLOR_DEPTH 5         // Битовых плоскостей PWM (5 бит для R/B, 6 для G)
#define DATA_POLARITY 1       // DataPolarity=1
#define OE_POLARITY 0         // OEPolarity=0 (LOW=ON)

class ICN2037_Matrix {
public:
    // Пины HUB75
    struct Pins {
        uint8_t r1, g1, b1;
        uint8_t r2, g2, b2;
        uint8_t a, b, c, d, e;
        uint8_t clk, lat, oe;
    };

    ICN2037_Matrix(Pins pins);
    ~ICN2037_Matrix() { if(_dma_buffer) free(_dma_buffer); }
    void begin();
    void setBrightness(uint8_t brightness);
    void clearScreen();
    void drawPixel(int16_t x, int16_t y, uint16_t color);
    void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color);
    void fillScreen(uint16_t color);
    void refresh();
    
    // Конвертация цвета RGB888 в RGB565
    static uint16_t color565(uint8_t r, uint8_t g, uint8_t b) {
        return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
    }

private:
    Pins _pins;
    uint16_t _framebuffer[MATRIX_HEIGHT][MATRIX_WIDTH];
    uint8_t _brightness;
    
    // I2S DMA буферы
    uint16_t* _dma_buffer;
    static const int DMA_BUFFER_SIZE = MATRIX_WIDTH * SCAN_ROWS * COLOR_DEPTH;
    
    void setupI2S();
    void initICN2037();
    void updateDMABuffer(uint8_t scan_row, uint8_t bit_depth);
    void selectRow(uint8_t row);
    void latch();
};

#endif
