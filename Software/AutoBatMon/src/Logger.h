/**
 * @file Logger.h
 * @brief Logging macros for the serial port.
 *
 * Build flags (platformio.ini):
 *  - LOG_ENABLED: 1 = logging enabled; any other value or not defined = all the macros compile to nothing.
 *  - SERIAL_PORT: serial port object used for logging, e.g. Serial.
 *
 * Message format: [seconds.milliseconds] [module/task] LEVEL text. A newline is not added automatically.
 */

#ifndef LOGGER_H
#define LOGGER_H

#include <Arduino.h>

#if (LOG_ENABLED == 1)
/**
 * @brief Print the prefix of a message: time since reset, module, task and level.
 *
 * millis() is read only once, so that the seconds and the milliseconds always match.
 *
 * @param[in] module Name of the file, without extension (e.g. "main").
 * @param[in] func   Name of the task that calls the function (e.g. "setup" or "taskMain").
 * @param[in] level  Text of the level (e.g. "[INFO] "), or an empty string.
 */
static inline void LogPrefix(const char *module, const char *func, const char *level)
{
   unsigned long now = millis();
   SERIAL_PORT.printf("[%lu.%03lus] [%s/%s] %s", now / 1000UL, now % 1000UL, module, func, level);
}
/**
 * @brief Print a text without prefix.
 *
 * @param[in] fmt Format string, as for printf().
 * @param[in] ... Values for the format string.
 */
#define LogText(fmt, ...) SERIAL_PORT.printf(fmt, ##__VA_ARGS__)
/**
 * @brief Print a message without level.
 *
 * @param[in] module Name of the file, without extension.
 * @param[in] func   Name of the task that calls the function.
 * @param[in] fmt    Format string, as for printf(). End it with a newline.
 * @param[in] ...    Values for the format string.
 */
#define LogMessage(module, func, fmt, ...) do { LogPrefix(module, func, ""); SERIAL_PORT.printf(fmt, ##__VA_ARGS__); } while (0)
/**
 * @brief Print an information message.
 *
 * @param[in] module Name of the file, without extension.
 * @param[in] func   Name of the task that calls the function.
 * @param[in] fmt    Format string, as for printf(). End it with a newline.
 * @param[in] ...    Values for the format string.
 */
#define LogInfo(module, func, fmt, ...) do { LogPrefix(module, func, "[INFO] "); SERIAL_PORT.printf(fmt, ##__VA_ARGS__); } while (0)
/**
 * @brief Print a warning message.
 *
 * @param[in] module Name of the file, without extension.
 * @param[in] func   Name of the task that calls the function.
 * @param[in] fmt    Format string, as for printf(). End it with a newline.
 * @param[in] ...    Values for the format string.
 */
#define LogWarning(module, func, fmt, ...) do { LogPrefix(module, func, "[WARNING] "); SERIAL_PORT.printf(fmt, ##__VA_ARGS__); } while (0)
/**
 * @brief Print an error message.
 *
 * @param[in] module Name of the file, without extension.
 * @param[in] func   Name of the task that calls the function.
 * @param[in] fmt    Format string, as for printf(). End it with a newline.
 * @param[in] ...    Values for the format string.
 */
#define LogError(module, func, fmt, ...) do { LogPrefix(module, func, "[ERROR] "); SERIAL_PORT.printf(fmt, ##__VA_ARGS__); } while (0)
#else
// Logging disabled: the macros are replaced by nothing, so the messages do not use flash memory or CPU time.
#define LogText(fmt, ...)
#define LogMessage(module, func, fmt, ...)
#define LogInfo(module, func, fmt, ...)
#define LogWarning(module, func, fmt, ...)
#define LogError(module, func, fmt, ...)
#endif

#endif //LOGGER_H