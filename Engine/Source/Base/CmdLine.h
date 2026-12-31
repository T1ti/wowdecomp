#ifndef ENGINE_SOURCE_BASE_CMDLINE_H
#define ENGINE_SOURCE_BASE_CMDLINE_H

#include <cstdint>
#include "Engine/Source/Base/Types.h"

int32_t CmdLineGetBool(CMDOPT opt);
const char* CmdLineGetString(CMDOPT opt);
#if defined(WOWDECOMP_TOOL_FEATURES)
uint32_t CmdLineGetUint(CMDOPT opt);
#endif
int32_t CmdLineProcess();

#endif
