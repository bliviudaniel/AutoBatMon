/**
 * @file colors.h
 * @brief Color definitions for the LCD, in RGB565 format.
 */

#ifndef _COLORS_H_
#define _COLORS_H_

/**
 * @brief Convert a 24-bit color to RGB565 (5 bits red, 6 bits green, 5 bits blue).
 *
 * @param[in] r Red, 0...255.
 * @param[in] g Green, 0...255.
 * @param[in] b Blue, 0...255.
 * @return Color in RGB565 format.
 */
#define MAKE_COLOR(r, g, b)      (((r>>3) << 11) | ((g>>2) << 5) | b >> 3)

#define COLOR_BLACK              MAKE_COLOR(  0,   0,   0)  ///< Black.
#define COLOR_WHITE              MAKE_COLOR(255, 255, 255)  ///< White.
#define COLOR_RED                MAKE_COLOR(255,   0,   0)  ///< Red.
#define COLOR_GREEN              MAKE_COLOR(  0, 255,   0)  ///< Green.
#define COLOR_BLUE               MAKE_COLOR(  0,   0, 255)  ///< Blue.
#define COLOR_CYAN               MAKE_COLOR(  0, 255, 255)  ///< Cyan.
#define COLOR_MAGENTA            MAKE_COLOR(255,   0, 255)  ///< Magenta.
#define COLOR_YELLOW             MAKE_COLOR(255, 255,   0)  ///< Yellow.
#define COLOR_NAVY               MAKE_COLOR(  0,   0, 127)  ///< Navy.
#define COLOR_DARKBLUE           MAKE_COLOR(  0,   0,  63)  ///< Dark blue.
#define COLOR_DARKGREEN          MAKE_COLOR(  0,  63,   0)  ///< Dark green.
#define COLOR_DARKRED            MAKE_COLOR( 63,   0,   0)  ///< Dark red.
#define COLOR_DARKCYAN           MAKE_COLOR(  0, 125, 123)  ///< Dark cyan.
#define COLOR_MAROON             MAKE_COLOR(123,   0,   0)  ///< Maroon.
#define COLOR_PURPLE             MAKE_COLOR(123,   0, 123)  ///< Purple.
#define COLOR_OLIVE              MAKE_COLOR( 23, 125,   0)  ///< Olive.
#define COLOR_LIGHTGREY          MAKE_COLOR(198, 195, 198)  ///< Light grey.
#define COLOR_DARKGREY           MAKE_COLOR(123, 125, 123)  ///< Dark grey.
#define COLOR_ORANGE             MAKE_COLOR(255, 165,   0)  ///< Orange.
#define COLOR_GREENYELLOW        MAKE_COLOR(173, 255,  41)  ///< Green-yellow.
#define COLOR_PINK               MAKE_COLOR(255, 130, 198)  ///< Pink.
#define COLOR_BROWN1             MAKE_COLOR(128,  80,  32)  ///< Brown.
#define COLOR_LIGHTGREY2         MAKE_COLOR(208, 208, 208)  ///< Light grey, brighter than COLOR_LIGHTGREY.
#define COLOR_LIGHTGREEN         MAKE_COLOR(200, 255, 200)  ///< Light green.
#define COLOR_LIGHTBLUE          MAKE_COLOR(200, 200, 255)  ///< Light blue.
#define COLOR_ORANGE2            MAKE_COLOR(255, 200,   0)  ///< Orange, more yellow than COLOR_ORANGE.

#endif //_COLORS_H_