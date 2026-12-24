#ifndef TOOLS_MOPAQ_SRC_SIGN_H
#define TOOLS_MOPAQ_SRC_SIGN_H

#include <cstdint>

// start: where the archive is in the file
bool SignFile(const char* archiveName, uint32_t start, const char* keyFile);

#endif
