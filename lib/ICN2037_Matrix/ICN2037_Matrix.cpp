#include "ICN2037_Matrix.h"

// ICN2037 Gamma table from ICN2037_138.ssr
const uint16_t ICN2037_GAMMA[256] PROGMEM = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15,
    16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 27, 28, 30, 32, 33, 35,
    37, 40, 42, 44, 47, 50, 53, 56, 59, 62, 65, 69, 73, 77, 81, 85,
    89, 94, 98, 103, 108, 114, 119, 125, 130, 136, 142, 148, 154, 160, 166, 173,
    179, 186, 194, 201, 208, 216, 224, 232, 240, 249, 257, 266, 275, 284, 294, 303,
    313, 324, 334, 345, 356, 367, 379, 391, 403, 415, 427, 440, 453, 466, 480, 493,
    507, 522, 536, 551, 566, 582, 598, 614, 630, 646, 663, 680, 698, 715, 734, 752,
    770, 790, 809, 828, 849, 869, 890, 912, 933, 955, 978, 1001, 1024, 1047, 1071, 1095,
    1120, 1145, 1170, 1196, 1222, 1248, 1275, 1302, 1330, 1358, 1386, 1415, 1444, 1474, 1504, 1535,
    1566, 1597, 1629, 1662, 1695, 1728, 1762, 1796, 1831, 1866, 1902, 1938, 1975, 2012, 2050, 2088,
    2127, 2166, 2206, 2247, 2288, 2329, 2371, 2414, 2458, 2502, 2546, 2591, 2637, 2684, 2731, 2779,
    2827, 2876, 2926, 2976, 3027, 3079, 3131, 3184, 3238, 3292, 3347, 3403, 3460, 3517, 3575, 3634,
    3694, 3754, 3815, 3877, 3940, 4003, 4067, 4132, 4198, 4265, 4332, 4400, 4470, 4540, 4611, 4682,
    4755, 4829, 4903, 4979, 5055, 5133, 5211, 5290, 5370, 5451, 5534, 5617, 5701, 5786, 5873, 5960,
    6048, 6138, 6228, 6320, 6412, 6506, 6601, 6697, 6794, 6892, 6992, 7093, 7195, 7298, 7402, 7508,
    7615, 7723, 7833, 7944, 8056, 8170, 8285, 8401, 8519, 8638, 8759, 8881, 9005, 9130, 9256, 9384
};

ICN2037_Matrix::ICN2037_Matrix(Pins pins) : _pins(pins), _brightness(128) {
    memset(_framebuffer, 0, sizeof(_framebuffer));
    _dma_buffer = nullptr;
}

void ICN2037_Matrix::setupI2S() {
    // Конфигурация I2S для параллельного вывода
    // Частота из SSR: Frequency=15 MHz → используем 8 MHz для стабильности
    i2s_config_t i2s_config = {
        .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX),
        .sample_rate = 8000000,  // 8 MHz
        .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
        .channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT,
        .communication_format = I2S_COMM_FORMAT_STAND_MSB,
        .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
        .dma_buf_count = 2,
        .dma_buf_len = MATRIX_WIDTH,
        .use_apll = false,
        .tx_desc_auto_clear = true,
        .fixed_mclk = 0
    };

    // Маппинг пинов на I2S
    i2s_pin_config_t pin_config = {
        .bck_io_num = _pins.clk,
        .ws_io_num = _pins.lat,
        .data_out_num = _pins.r1,  // Используем R1 как базовый пин данных
        .data_in_num = I2S_PIN_NO_CHANGE
    };

    i2s_driver_install(I2S_NUM_0, &i2s_config, 0, NULL);
    i2s_set_pin(I2S_NUM_0, &pin_config);
    
    // Выделяем DMA буфер
    _dma_buffer = (uint16_t*)heap_caps_malloc(DMA_BUFFER_SIZE * sizeof(uint16_t), MALLOC_CAP_DMA);
    if (_dma_buffer == nullptr) {
        Serial.println("ERROR: Failed to allocate DMA buffer");
    }
}

void ICN2037_Matrix::begin() {
    // Настройка пинов как OUTPUT
    pinMode(_pins.r1, OUTPUT);
    pinMode(_pins.g1, OUTPUT);
    pinMode(_pins.b1, OUTPUT);
    pinMode(_pins.r2, OUTPUT);
    pinMode(_pins.g2, OUTPUT);
    pinMode(_pins.b2, OUTPUT);
    pinMode(_pins.a, OUTPUT);
    pinMode(_pins.b, OUTPUT);
    pinMode(_pins.c, OUTPUT);
    pinMode(_pins.d, OUTPUT);
    if (_pins.e >= 0) pinMode(_pins.e, OUTPUT);
    pinMode(_pins.clk, OUTPUT);
    pinMode(_pins.lat, OUTPUT);
    pinMode(_pins.oe, OUTPUT);
    
    // Начальное состояние (DataPolarity=1, OEPolarity=0)
    digitalWrite(_pins.oe, HIGH);  // OEPolarity=0: HIGH=OFF
    digitalWrite(_pins.lat, LOW);
    digitalWrite(_pins.clk, LOW);
    
    // Инициализация ICN2037 - отправляем конфигурационную команду
    initICN2037();
    
    setupI2S();
    clearScreen();
    
    Serial.println("ICN2037 Matrix initialized with I2S DMA");
}

void ICN2037_Matrix::initICN2037() {
    // Полная FM6126A инициализация (работает для многих драйверов)
    digitalWrite(_pins.oe, HIGH);
    digitalWrite(_pins.lat, LOW);
    digitalWrite(_pins.clk, LOW);
    
    // Отправляем 2 регистра конфигурации
    uint16_t reg1 = 0b0111111111111110;  // REG1
    uint16_t reg2 = 0b0000000001000000;  // REG2
    
    for (int reg = 0; reg < 2; reg++) {
        uint16_t data = (reg == 0) ? reg1 : reg2;
        
        // Отправляем 13 бит
        for (int bit = 12; bit >= 0; bit--) {
            bool val = (data >> bit) & 0x01;
            
            digitalWrite(_pins.r1, val ? HIGH : LOW);
            digitalWrite(_pins.g1, val ? HIGH : LOW);
            digitalWrite(_pins.b1, val ? HIGH : LOW);
            digitalWrite(_pins.r2, val ? HIGH : LOW);
            digitalWrite(_pins.g2, val ? HIGH : LOW);
            digitalWrite(_pins.b2, val ? HIGH : LOW);
            
            digitalWrite(_pins.clk, HIGH);
            delayMicroseconds(2);
            digitalWrite(_pins.clk, LOW);
            delayMicroseconds(2);
        }
        
        digitalWrite(_pins.lat, HIGH);
        delayMicroseconds(2);
        digitalWrite(_pins.lat, LOW);
        delayMicroseconds(100);
    }
    
    delay(10);
}

void ICN2037_Matrix::selectRow(uint8_t row) {
    // Декодер 138 для 8 строк (0-7): используем адресные линии A, B, C
    // row 0-7 декодируется в 3 бита
    digitalWrite(_pins.a, (row & 0x01) ? HIGH : LOW);  // Бит 0 → A
    digitalWrite(_pins.b, (row & 0x02) ? HIGH : LOW);  // Бит 1 → B
    digitalWrite(_pins.c, (row & 0x04) ? HIGH : LOW);  // Бит 2 → C
    digitalWrite(_pins.d, LOW);
}

void ICN2037_Matrix::latch() {
    digitalWrite(_pins.lat, HIGH);
    delayMicroseconds(2);
    digitalWrite(_pins.lat, LOW);
}

void ICN2037_Matrix::updateDMABuffer(uint8_t scan_row, uint8_t bit_depth) {
    // Заполняем DMA буфер для одной строки и битовой плоскости
    // Панель 1/2 scan 32x16: каждый адрес управляет 2 строками одновременно
    // scan_row 0-7, каждый выводит по 2 физические строки (чётная + нечётная)
    for (int16_t col = 0; col < MATRIX_WIDTH; col++) {
        // Панель 1/2 скан показывает пары строк:
        // scan_row=0 → строки 0+1 (R1+G1+B1 и R2+G2+B2 используются для ОДНОЙ пары)
        // scan_row=1 → строки 2+3
        // scan_row=2 → строки 4+5
        // ...
        // scan_row=7 → строки 14+15
        // R1/G1/B1 - чётная строка, R2/G2/B2 - нечётная строка
        uint8_t actual_row1 = scan_row * 2;      // Чётная: 0,2,4,6,8,10,12,14
        uint8_t actual_row2 = scan_row * 2 + 1;  // Нечётная: 1,3,5,7,9,11,13,15
        
        uint16_t color1 = _framebuffer[actual_row1][col];
        uint16_t color2 = _framebuffer[actual_row2][col];
        
        // Извлекаем RGB компоненты
        uint8_t r1 = (color1 >> 11) & 0x1F;  // 5 бит красного
        uint8_t g1 = (color1 >> 5) & 0x3F;   // 6 бит зелёного
        uint8_t b1 = color1 & 0x1F;          // 5 бит синего
        uint8_t r2 = (color2 >> 11) & 0x1F;
        uint8_t g2 = (color2 >> 5) & 0x3F;
        uint8_t b2 = color2 & 0x1F;
        
        // Формируем 16-битное слово для I2S
        // Извлекаем биты с MSB (старшего бита) для PWM
        // R и B: 5 бит (0-31), берём биты 4,3,2,1,0 (старший бит = бит 4)
        // G: 6 бит (0-63), берём биты 5,4,3,2,1,0 (старший бит = бит 5)
        uint16_t pixel_data = 0;
        pixel_data |= ((r1 >> (4 - bit_depth)) & 0x01) << 12;  // R1: 5 бит, MSB = бит 4
        pixel_data |= ((g1 >> (5 - bit_depth)) & 0x01) << 11;  // G1: 6 бит, MSB = бит 5
        pixel_data |= ((b1 >> (4 - bit_depth)) & 0x01) << 10;  // B1: 5 бит, MSB = бит 4
        pixel_data |= ((r2 >> (4 - bit_depth)) & 0x01) << 9;   // R2
        pixel_data |= ((g2 >> (5 - bit_depth)) & 0x01) << 8;   // G2
        pixel_data |= ((b2 >> (4 - bit_depth)) & 0x01) << 7;   // B2
        
        _dma_buffer[col] = pixel_data;
    }
}

void ICN2037_Matrix::refresh() {
    // Точная копия логики ESP32-HUB75-MatrixPanel-DMA но через GPIO
    // Используем только MSB (старший бит) для простоты
    
    for (uint8_t scan_row = 0; scan_row < SCAN_ROWS; scan_row++) {
        uint8_t row1 = scan_row * 2;
        uint8_t row2 = scan_row * 2 + 1;
        
        // Blanking
        digitalWrite(_pins.oe, HIGH);
        
        // Shift out data
        for (int x = 0; x < MATRIX_WIDTH; x++) {
            uint16_t c1 = _framebuffer[row1][x];
            uint16_t c2 = _framebuffer[row2][x];
            
            // Extract RGB565
            uint8_t r1 = (c1 >> 11) & 0x1F;
            uint8_t g1 = (c1 >> 5) & 0x3F;
            uint8_t b1 = c1 & 0x1F;
            uint8_t r2 = (c2 >> 11) & 0x1F;
            uint8_t g2 = (c2 >> 5) & 0x3F;
            uint8_t b2 = c2 & 0x1F;
            
            // MSB only (bit 4 for R/B, bit 5 for G)
            digitalWrite(_pins.r1, (r1 & 0x10) ? HIGH : LOW);
            digitalWrite(_pins.g1, (g1 & 0x20) ? HIGH : LOW);
            digitalWrite(_pins.b1, (b1 & 0x10) ? HIGH : LOW);
            digitalWrite(_pins.r2, (r2 & 0x10) ? HIGH : LOW);
            digitalWrite(_pins.g2, (g2 & 0x20) ? HIGH : LOW);
            digitalWrite(_pins.b2, (b2 & 0x10) ? HIGH : LOW);
            
            // Clock
            digitalWrite(_pins.clk, LOW);
            digitalWrite(_pins.clk, HIGH);
        }
        
        // Latch
        digitalWrite(_pins.clk, LOW);
        digitalWrite(_pins.lat, HIGH);
        digitalWrite(_pins.lat, LOW);
        
        // Select row
        digitalWrite(_pins.a, (scan_row & 0x01) ? HIGH : LOW);
        digitalWrite(_pins.b, (scan_row & 0x02) ? HIGH : LOW);
        digitalWrite(_pins.c, (scan_row & 0x04) ? HIGH : LOW);
        if (_pins.d >= 0) digitalWrite(_pins.d, LOW);
        if (_pins.e >= 0) digitalWrite(_pins.e, LOW);
        
        // Un-blank
        digitalWrite(_pins.oe, LOW);
        delayMicroseconds(500);
    }
}

void ICN2037_Matrix::drawPixel(int16_t x, int16_t y, uint16_t color) {
    if (x < 0 || x >= MATRIX_WIDTH || y < 0 || y >= MATRIX_HEIGHT) return;
    _framebuffer[y][x] = color;
}

void ICN2037_Matrix::fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) {
    for (int16_t j = y; j < y + h; j++) {
        for (int16_t i = x; i < x + w; i++) {
            drawPixel(i, j, color);
        }
    }
}

void ICN2037_Matrix::fillScreen(uint16_t color) {
    for (int16_t y = 0; y < MATRIX_HEIGHT; y++) {
        for (int16_t x = 0; x < MATRIX_WIDTH; x++) {
            _framebuffer[y][x] = color;
        }
    }
}

void ICN2037_Matrix::clearScreen() {
    fillScreen(0);
}

void ICN2037_Matrix::setBrightness(uint8_t brightness) {
    _brightness = brightness;
}
