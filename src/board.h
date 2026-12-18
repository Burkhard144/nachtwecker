// Pinbelegung des Boards JC3248W535 (diymore ESP32-S3 3,5" Touch, 320x480)
#pragma once

// Display (QSPI, Treiber AXS15231B)
#define LCD_CS      45
#define LCD_SCK     47
#define LCD_D0      21
#define LCD_D1      48
#define LCD_D2      40
#define LCD_D3      39
#define LCD_BL       1    // Hintergrundbeleuchtung (HIGH = an)
#define LCD_W      320    // Panel hochkant
#define LCD_H      480

// Touch (I2C, gleicher Chip AXS15231B)
#define TOUCH_SDA    4
#define TOUCH_SCL    8
#define TOUCH_ADDR   0x3B

// Ton (I2S-Verstaerker an der Buchse "Speak")
#define I2S_DOUT    41
#define I2S_BCLK    42
#define I2S_LRC      2

// Bildschirm quer: logische Groesse fuer die Oberflaeche
#define SCR_W      480
#define SCR_H      320

// Falls die Beruehrung spiegelverkehrt ankommt, hier umstellen:
#define TOUCH_SWAP_XY   0
#define TOUCH_INVERT_X  0
#define TOUCH_INVERT_Y  0
