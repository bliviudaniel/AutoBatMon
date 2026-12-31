# AutoBatMon requirements

This is the requirements document that describes the features of the product.  
This is a living document and it is prone to updates.  

- **Req1.** This system shall measure the battery voltage based on the schematics defined in Hardware folder.
- **Req2.** The system shall use the board Waveshare ESP32-S2-LCD-0.96. The schematics of the board is available on the [Waveshare website](https://files.waveshare.com/upload/b/be/ESP32-S2-LCD-096_Sch.pdf).
- **Req3.** The software shall be built on PlatformIo and Arduino framework for ESP32 microcontrollers. FreeRTOS tasks shall be used.
- **Req4.** The battery voltage shall be measured by internal ADC of ESP32S2 microcontroller.
- **Req5.** After reset, the software shall do the following steps inside the setup() function:
  - **Req5.1** Initialize serial USB port if logging is enabled
  - **Req5.2** Initialize IO pins
  - **Req5.3** Initialize the LCD of the board
  - **Req5.4** Show the initial screen with text "Measuring voltage" with a 32 pixels high font and white color. The two words shall be on different lines.
  - **Req5.5** Create the main FreeRTOS task
- **Req6.** The software shall use a main task function that will do the following:
  - **Req6.1** Read 100 times the battery voltage as described in requirement Req4 every 20ms and compute an average value.
  - **Req6.2** Show the final average voltage on the LCD with a big digital font, using 1 digit after decimal point (e.g. 13.5V). The font shall be 47 pixels in height (Voltmeter7Seg_Bold24pt7b). The color of the text shall be green.
  - **Req6.3** The text mentioned by requirement Req5.4 shall be displayed until the first average voltage is computed. The color of the text shall change every 200ms between cyan and yellow.
  - **Req6.4** Repeat the steps from Req6.1 and Req6.2 until it's time to go to deep sleep (described in requirements Req7 and Req7.x).
- **Req7.** After no more than 9 seconds after reset, the software shall do the following:
  - **Req7.1** Stop any pending voltage measurement and use the last computed average value.
  - **Req7.2** Show the battery voltage with the same font like in requirement Req6.2, but with dark grey color for 1 second.
  - **Req7.3** Turn off the display and the display backlight. Put the board in a state that consumes the least current.
  - **Req7.4** Go to deep sleep for 3600 seconds.
  - **Note7.5:** The microcontroller shall not be awake more than 10 seconds after starting the application software inside setup() function.
