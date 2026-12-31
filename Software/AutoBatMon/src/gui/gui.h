/**
 * @file gui.h
 * @brief Single include for everything related to the display: LCD driver, colors and fonts.
 *
 * Include it as "gui/gui.h": without the folder name, PlatformIO does not find the TFT_eSPI library.
 */

#ifndef _GUI_H_
#define _GUI_H_

// TFT_eSPI.h must be the first one: it defines the GFXfont type used by the font files.
#include <TFT_eSPI.h>
#include "colors.h"
// Seven-segment font for the battery voltage, 47 pixels high
#include "Voltmeter7Seg_Bold24pt7b.h"

#endif //_GUI_H_
