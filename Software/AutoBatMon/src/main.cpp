/**
 * @file main.cpp
 * @brief Battery voltmeter for 12 V car batteries: measures the voltage, shows it on the LCD, then goes to deep sleep.
 *
 * Sequence after every reset (power-up, RESET button or wake-up from deep sleep):
 *  -# setup() initializes the serial port, the IO pins and the LCD, then creates the main task.
 *  -# taskMain() runs the state machine described by ::State.
 *  -# The board enters deep sleep no later than 10 s after the start of setup(), and wakes up after ::DEEP_SLEEP_TIME_S.
 *
 * The ReqX.Y references point to Docs/requirements.md.
 */

#include <Arduino.h>
#include <driver/gpio.h>
#include <esp_sleep.h>
#include <esp_system.h>
#include "Logger.h"
#include "gui/gui.h"


/** @name IO pins
 *  Prefixes: AI = analog input, DI = digital input, DO = digital output, PWM = PWM output.
 *  The LCD SPI pins (TFT_xxx) are defined in platformio.ini.
 *  @{ */
#define AI_BAT                 6   ///< Battery voltage after the R1/R2 divider, ADC1 (board pin 31).
#define PWM_LCD_BL            45   ///< LCD backlight, active HIGH.
#define DO_PWR_PS             33   ///< PS/SYNC pin of the TPS63000 (3.3 V converter): LOW = power-save mode, HIGH = fixed frequency PWM.
#define DI_BTN_BOOT            0   ///< BOOT button, active LOW.
#define I2C_SDA               40   ///< I2C data (not used yet).
#define I2C_SCL               41   ///< I2C clock (not used yet).
/** @} */

/** @name Battery voltage divider and calibration
 *  V_battery = V_adc * (1 + R1 / R2) * BAT_CAL_GAIN + BAT_CAL_OFFSET_V
 *
 *  Replace the nominal resistor values with the measured ones, then adjust gain and offset against a multimeter.
 *  @{ */
#define BAT_R1_OHM                           220000.0f   ///< Upper resistor of the divider (battery to ADC), in ohms.
#define BAT_R2_OHM                           33200.0f    ///< Lower resistor of the divider (ADC to GND), in ohms.
#define BAT_CAL_GAIN                         1.0f        ///< Calibration gain, 1.0 = no correction.
#define BAT_CAL_OFFSET_V                     0.0f        ///< Calibration offset in volts, 0.0 = no correction.
/** @} */

/** @name Measurement
 *  @{ */
#define BAT_SAMPLES                          100u   ///< Number of ADC samples averaged for one voltage value (Req6.1).
#define BAT_SAMPLE_PERIOD_MS                 20u    ///< Time between two ADC samples, in ms (Req6.1). Also the period of the main task.
/** @} */

/** @name Display
 *  @{ */
#define TEXT_COLOR_PERIOD_MS                 200u   ///< How often the color of the "Measuring voltage" text changes, in ms (Req6.3).
#define LCD_BL_DUTY                          50     ///< Backlight brightness: PWM duty, 0...255.
#define FLICKER_TIME_MS                      10u    ///< How long the screen stays black before a new voltage value is drawn, in ms.
#define DIMMED_TIME_MS                       1000u  ///< How long the dark grey voltage is shown before the LCD is turned off, in ms (Req7.2).
/** @} */

/** @name Shutdown and deep sleep
 *  @{ */
/**
 * @brief Time after reset when the measurement is stopped and the shutdown sequence starts, in ms (Req7).
 *
 * The shutdown sequence takes about 1.2 s and the board must be in deep sleep no later than 10 s after the start of
 * setup() (Note7.5). The rest is a margin.
 */
#define SHUTDOWN_START_MS                    8500u
#define DEEP_SLEEP_TIME_S                    3600u         ///< Deep sleep duration, in seconds: 1 hour (Req7.4).
#define uS_TO_S_FACTOR                       1000000ULL    ///< Number of microseconds in one second.
/** @} */

/** @brief How long to wait at start-up for the USB serial port to be opened by the PC, in ms. Used only if logging is enabled. */
#define USB_SERIAL_TIMEOUT                   1000u

/**
 * @brief States of the main task.
 *
 * @code
 *   FIRST_MEASUREMENT --- first average ready ---> ONGOING_MEASUREMENT
 *           |                                               |
 *           +------------- SHUTDOWN_START_MS ---------------+---> SHUTTING_DOWN ---> deep sleep
 * @endcode
 */
enum class State
{
   FIRST_MEASUREMENT,     ///< "Measuring voltage" is shown, no average is available yet.
   ONGOING_MEASUREMENT,   ///< The last average is shown in green, the next one is being measured.
   SHUTTING_DOWN          ///< The last average is shown in dark grey, then the board goes to deep sleep.
};

/** @brief LCD driver object. It is configured by the build flags in platformio.ini. */
TFT_eSPI display = TFT_eSPI();

// Function prototypes. The functions are documented at their definitions.
#if (LOG_ENABLED == 1)
static const char *resetReasonText(esp_reset_reason_t reason);
#endif
static void setupIOPins();
static void setupDisplay();
static void showInitScreen(uint16_t color);
static void blinkInitScreen();
static bool sampleBattery(float *voltage);
static void showBatVoltage(float voltage, uint16_t color);
static void turnOffLCD();
static void enterDeepSleep(uint16_t sec);
static void shutDown(float voltage);
// FreeRTOS tasks
static void taskMain(void *pv);

/**
 * @brief Arduino start-up function, called once after every reset (Req5).
 *
 * Initializes the serial port (only if logging is enabled), the IO pins and the LCD, shows the initial screen, then
 * creates the main task.
 */
void setup() 
{
#if (LOG_ENABLED == 1)
   // Enable the USB serial port and wait until a terminal is connected, so that the first messages are not lost.
   // The wait is limited, because the board must also work without a PC.
   SERIAL_PORT.begin(115200u);
   uint32_t usbTimeout = 0u;
   while ((!SERIAL_PORT) && (usbTimeout < USB_SERIAL_TIMEOUT))
   {
      delay(10u);
      usbTimeout += 10u;
   }
#endif

   LogText("\n");
   LogMessage("main", "setup", "Starting AutoBatMon SW-%s, HW-%s...\n", SW_VERSION, HW_VERSION);
   LogMessage("main", "setup", "Reset reason: %s (%d)\n", resetReasonText(esp_reset_reason()), (int)esp_reset_reason());

   // Setup digital IO pins.
   setupIOPins();

   // Setup display.
   setupDisplay();

   // Show an initial screen with text "Measuring voltage"
   LogMessage("main", "setup", "Showing initial screen...\n");
   showInitScreen(COLOR_WHITE);
   // Turn on the backlight only now, so that the random content of the LCD memory is never visible.
   analogWrite(PWM_LCD_BL, LCD_BL_DUTY);

   // Create the main task: it measures and shows the voltage, then puts the board in deep sleep.
   // Parameters: function, name, stack size in bytes, task argument, priority, task handle (not needed).
   xTaskCreate(taskMain, "Main", (8u * 1024u), nullptr, 3, nullptr);
}

/**
 * @brief Arduino loop function, called by the Arduino loop task after setup().
 *
 * Not used: the first call deletes the Arduino loop task.
 */
void loop()
{
   // Everything is done in taskMain(). nullptr = delete the task that makes this call.
   vTaskDelete(nullptr);
}

#if (LOG_ENABLED == 1)
/**
 * @brief Convert the reset reason to text. Used only for logging.
 *
 * @param[in] reason Reset reason, from esp_reset_reason().
 * @return Text of the reset reason.
 */
static const char *resetReasonText(esp_reset_reason_t reason)
{
   const char *text = "other";

   switch (reason)
   {
      // The RESET button switches the chip off and on, so it cannot be told apart from a power-up.
      case ESP_RST_POWERON:   text = "power-up or RESET button";     break;
      case ESP_RST_DEEPSLEEP: text = "wake-up from deep sleep";      break;
      case ESP_RST_BROWNOUT:  text = "BROWNOUT, supply voltage low"; break;
      case ESP_RST_PANIC:     text = "CRASH";                        break;
      case ESP_RST_INT_WDT:   text = "INTERRUPT WATCHDOG";           break;
      case ESP_RST_TASK_WDT:  text = "TASK WATCHDOG";                break;
      case ESP_RST_WDT:       text = "OTHER WATCHDOG";               break;
      case ESP_RST_SW:        text = "software restart";             break;
      case ESP_RST_USB:       text = "USB (PC or upload tool)";      break;
      case ESP_RST_UNKNOWN:   text = "unknown";                      break;
      default:                                                       break;
   }

   return text;
}
#endif

/**
 * @brief Initialize the IO pins and release the ones latched during deep sleep (Req5.2).
 */
static void setupIOPins()
{
   LogMessage("main", "setup", "Initializing IO pins...\n");
   // Initialize BOOT button.
   pinMode(DI_BTN_BOOT, INPUT_PULLUP);
   // Initialize TFT backlight LED, off until the initial screen is drawn.
   pinMode(PWM_LCD_BL, OUTPUT);
   digitalWrite(PWM_LCD_BL, LOW);
   // Power-save mode off while awake, for a cleaner 3.3 V during the ADC readings.
   // Driven HIGH, not left as input: the external pull-up goes to VSYS (5 V).
   pinMode(DO_PWR_PS, OUTPUT);
   digitalWrite(DO_PWR_PS, HIGH);
   // Release the pins latched by enterDeepSleep(): the latch survives the wake-up reset. This is done after the new state
   // of the backlight and power-save pins has been configured, so that these pins never float.
   gpio_hold_dis((gpio_num_t)PWM_LCD_BL);
   gpio_hold_dis((gpio_num_t)DO_PWR_PS);
   gpio_hold_dis((gpio_num_t)TFT_CS);
   gpio_hold_dis((gpio_num_t)TFT_RST);
   gpio_deep_sleep_hold_dis();

   // Initialize the battery voltage input. The 11 dB attenuation extends the ADC range to about 2.5 V (19 V at the battery).
   analogSetPinAttenuation(AI_BAT, ADC_11db);

   LogMessage("main", "setup", "IO pins initialized.\n");
}

/**
 * @brief Initialize the LCD: landscape orientation, black screen (Req5.3).
 */
static void setupDisplay()
{
   LogMessage("main", "setup", "Configuring display...\n");
   display.begin();
   display.setRotation(1);           // landscape, 160 x 80 pixels
   display.fillScreen(COLOR_BLACK);
   display.setTextDatum(MC_DATUM);   // text coordinates are the middle of the text

   LogMessage("main", "setup", "Display initialized.\n");
}

/**
 * @brief Show the text "Measuring voltage" in the middle of the LCD (Req5.4).
 *
 * The screen is not cleared: calling the function again only changes the color of the text.
 *
 * @param[in] color Text color, RGB565 (see colors.h).
 */
static void showInitScreen(uint16_t color)
{
   // Font 2 is 16 pixels high. Size 2 doubles it to 32 pixels.
   display.setTextFont(2);
   display.setTextSize(2);
   display.setTextColor(color, COLOR_BLACK);
   // Two lines, because the text is too wide for one: each word is in the middle of its half of the screen.
   display.drawString("Measuring", display.width() / 2, display.height() / 4);
   display.drawString("voltage", display.width() / 2, (display.height() * 3) / 4);
}

/**
 * @brief Change the color of the "Measuring voltage" text between cyan and yellow (Req6.3).
 *
 * Shall be called every ::BAT_SAMPLE_PERIOD_MS. The color changes every ::TEXT_COLOR_PERIOD_MS.
 */
static void blinkInitScreen()
{
   static uint32_t elapsedMs = 0u;  // time since the last color change
   static bool isCyan = false;      // current color: true = cyan, false = yellow (or white, before the first change)

   elapsedMs += BAT_SAMPLE_PERIOD_MS;
   if (elapsedMs >= TEXT_COLOR_PERIOD_MS)
   {
      elapsedMs = 0u;
      isCyan = !isCyan;
      showInitScreen((isCyan == true) ? COLOR_CYAN : COLOR_YELLOW);
   }
}

/**
 * @brief Take one ADC sample and compute the average battery voltage when enough samples are available (Req6.1).
 *
 * Shall be called every ::BAT_SAMPLE_PERIOD_MS. A new average is available after every ::BAT_SAMPLES calls.
 * The lowest and the highest sample are only logged: they show whether single samples are wrong.
 *
 * @param[out] voltage Average battery voltage in volts. It is written only when the function returns true.
 * @return true if a new average has been stored in @p voltage, false if the measurement is still in progress.
 */
static bool sampleBattery(float *voltage)
{
   static uint32_t sum_mV = 0u;  // sum of the samples of the current average
   static uint32_t count = 0u;   // number of samples in the sum
   static uint32_t min_mV = UINT32_MAX;  // lowest sample of the current average
   static uint32_t max_mV = 0u;          // highest sample of the current average
   bool isAverageReady = false;

   // analogReadMilliVolts() applies the factory calibration of the ADC.
   uint32_t sample_mV = analogReadMilliVolts(AI_BAT);
   sum_mV += sample_mV;
   min_mV = min(min_mV, sample_mV);
   max_mV = max(max_mV, sample_mV);
   count++;
   if (count >= BAT_SAMPLES)
   {
      // Average voltage at the ADC pin, then converted to the voltage at the battery.
      uint16_t adc_mV = (uint16_t)(sum_mV / BAT_SAMPLES);
      *voltage = (adc_mV / 1000.0f) * (1.0f + BAT_R1_OHM / BAT_R2_OHM) * BAT_CAL_GAIN + BAT_CAL_OFFSET_V;
      LogMessage("main", "taskMain", "Average: ADC = %umV (min = %lumV, max = %lumV), battery = %.1fV\n",
                 adc_mV, (unsigned long)min_mV, (unsigned long)max_mV, *voltage);
      isAverageReady = true;

      // Prepare the next average.
      sum_mV = 0u;
      count = 0u;
      min_mV = UINT32_MAX;
      max_mV = 0u;
   }

   return isAverageReady;
}

/**
 * @brief Show the battery voltage in the middle of the LCD, with one digit after the decimal point (Req6.2).
 *
 * The entire screen is cleared every time, even if the value is the same: the short flicker shows that a new average
 * has been computed.
 *
 * @param[in] voltage Battery voltage, in volts.
 * @param[in] color   Text color, RGB565 (see colors.h).
 */
static void showBatVoltage(float voltage, uint16_t color)
{
   char text[12];
   snprintf(text, sizeof(text), "%.1fV", voltage);
   LogMessage("main", "taskMain", "Showing battery voltage: %s\n", text);

   display.fillScreen(COLOR_BLACK);
   delay(FLICKER_TIME_MS);  // keep the screen black long enough to be noticed
   display.setFreeFont(&Voltmeter7Seg_Bold24pt7b);
   display.setTextSize(1);  // showInitScreen() uses size 2
   display.setTextColor(color);
   display.drawString(text, display.width() / 2, display.height() / 2);
}

/**
 * @brief Turn off the backlight and put the LCD controller in sleep mode (Req7.3).
 */
static void turnOffLCD()
{
   LogMessage("main", "taskMain", "Turning off the LCD...\n");
   // Turn off the backlight: pinMode() detaches the pin from the PWM.
   pinMode(PWM_LCD_BL, OUTPUT);
   digitalWrite(PWM_LCD_BL, LOW);

   // Put the LCD controller in sleep mode. It needs 120 ms to complete.
   display.writecommand(TFT_DISPOFF);
   display.writecommand(ST7735_SLPIN);
   delay(120u);
}

/**
 * @brief Put the board in the lowest power state and enter deep sleep (Req7.3, Req7.4).
 *
 * This function does not return: the wake-up is a reset and the program starts again from setup().
 *
 * @param[in] sec Deep sleep duration, in seconds.
 */
static void enterDeepSleep(uint16_t sec)
{
   LogMessage("main", "taskMain", "Awake for %lu ms. Entering deep sleep for %u seconds...\n", millis(), sec);
#if (LOG_ENABLED == 1)
   // Send the last messages: the USB port stops working in deep sleep.
   SERIAL_PORT.flush();
   delay(100u);
#endif

   // Turn on the power-save mode of the 3.3 V converter.
   digitalWrite(DO_PWR_PS, LOW);

   // Latch the pins that must keep their level, otherwise they would float in deep sleep: backlight off, power save on,
   // LCD not selected and not in reset. gpio_deep_sleep_hold_en() is needed for the pins that are not RTC pins (33, 45).
   gpio_hold_en((gpio_num_t)PWM_LCD_BL);
   gpio_hold_en((gpio_num_t)DO_PWR_PS);
   gpio_hold_en((gpio_num_t)TFT_CS);
   gpio_hold_en((gpio_num_t)TFT_RST);
   gpio_deep_sleep_hold_en();

   // Configure the wake-up timer, in microseconds.
   esp_sleep_enable_timer_wakeup(sec * uS_TO_S_FACTOR);
   // Enter deep sleep. The code after this call is never executed.
   esp_deep_sleep_start();
}

/**
 * @brief Shutdown sequence: show the last voltage in dark grey, turn off the LCD and enter deep sleep (Req7).
 *
 * This function does not return.
 *
 * @param[in] voltage Last average battery voltage, in volts.
 */
static void shutDown(float voltage)
{
   LogMessage("main", "taskMain", "Shutting down...\n");
   showBatVoltage(voltage, COLOR_DARKGREY);
   delay(DIMMED_TIME_MS);
   turnOffLCD();
   enterDeepSleep(DEEP_SLEEP_TIME_S);
}

/**
 * @brief Main FreeRTOS task: runs the state machine every ::BAT_SAMPLE_PERIOD_MS (Req6, Req7).
 *
 * All the state changes are made in this function. See ::State for the state diagram.
 *
 * @param[in] pv Task argument, not used.
 */
static void taskMain(void *pv)
{
   State state = State::FIRST_MEASUREMENT;     // current state
   float voltage = 0.0f;                       // last average battery voltage, in volts
   TickType_t lastWake = xTaskGetTickCount();  // reference time for the constant period of the task

   while (true)
   {
      switch (state)
      {
         // Blink the "Measuring voltage" text until the first average is ready.
         case State::FIRST_MEASUREMENT:
            if (sampleBattery(&voltage) == true)
            {
               showBatVoltage(voltage, COLOR_GREEN);
               state = State::ONGOING_MEASUREMENT;
            }
            else
            {
               blinkInitScreen();
            }
            break;

         // Show every new average.
         case State::ONGOING_MEASUREMENT:
            if (sampleBattery(&voltage) == true)
            {
               showBatVoltage(voltage, COLOR_GREEN);
            }
            break;

         // Final state: shutDown() does not return.
         case State::SHUTTING_DOWN:
            shutDown(voltage);
            break;
      }

      // From any state: when it is time to shut down, the average in progress is dropped (Req7.1).
      if (millis() >= SHUTDOWN_START_MS)
      {
         state = State::SHUTTING_DOWN;
      }

      // Wait for the next period. Unlike delay(), the time spent in this loop does not change the period.
      vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(BAT_SAMPLE_PERIOD_MS));
   }
}
