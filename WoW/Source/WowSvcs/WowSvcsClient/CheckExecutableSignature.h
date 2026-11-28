#ifndef WOW_SOURCE_WOWSVCS_WOWSVCSCLIENT_CHECKEXECUTABLESIGNATURE_H
#define WOW_SOURCE_WOWSVCS_WOWSVCSCLIENT_CHECKEXECUTABLESIGNATURE_H

#include <cstdint>

// Scan DLL result type, named after the result string ScanFileForHack reports for each.
enum SCANDLL_RESULT : int32_t {
    SCANDLL_RESULT_OK = 0,
    SCANDLL_RESULT_HACK = 1,
    SCANDLL_RESULT_TROJAN = 2,
    SCANDLL_RESULT_UNKNOWN_3 = 3, // also reported as "TROJAN"
};

typedef int32_t (__stdcall* SCANDLL_SCANFUNC)(int32_t* type, char* hackName, uint32_t hackNameSize);
typedef int32_t (__stdcall* SCANDLL_SCANFUNC2)(int32_t* type, int32_t* shouldBlockPlaying, char* hackName, uint32_t hackNameSize);

bool CheckExecutableSignature(const char* fileName);
// Value from the 3.0 check against 24 ('versionLength >= VERSION_STRING_LENGTH + 1').
constexpr uint32_t VERSION_STRING_LENGTH = 23;

bool GetDllVersionString(const char* fileName, char* buffer, uint32_t versionLength);
bool ScanFileForHack(const char* fileName, uint8_t* hackFound, uint8_t* shouldBlockPlaying, const char** result, char* hackName, uint32_t hackNameSize);

#endif
