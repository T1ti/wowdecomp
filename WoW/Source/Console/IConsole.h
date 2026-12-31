#ifndef WOW_SOURCE_CONSOLE_ICONSOLE_H
#define WOW_SOURCE_CONSOLE_ICONSOLE_H

#include <cstddef>
#include <cstdint>
#include "WoW/Source/Console/Types.h"

void ConsoleCommandExecute(const char* commandLine, int32_t addToHistory);
void ConsolePostClose();
void ConsolePrintf(const char* format, ...);
void ConsoleWrite(const char* str, COLOR_T color);
void ConsoleWriteA(const char* format, COLOR_T color, ...);

#endif
