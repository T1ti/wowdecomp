#ifndef ENGINE_SOURCE_STORM_H_STORM_H
#define ENGINE_SOURCE_STORM_H_STORM_H

#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/Types.h"

#define STORM_MAX_STR 0x7FFFFFFF

#define SCRC_INITIALIZE 0x1
#define SCRC_PROCESS 0x2
#define SCRC_FINALIZE 0x4

#define STORM_ERROR_SUCCESS 0
#define STORM_ERROR_FILE_NOT_FOUND 2
#define STORM_ERROR_ACCESS_DENIED 5
#define STORM_ERROR_INVALID_HANDLE 6
#define STORM_ERROR_NOT_ENOUGH_MEMORY 8
#define STORM_ERROR_HANDLE_EOF 38
#define STORM_ERROR_INVALID_PARAMETER 87
#define STORM_ERROR_DRIVE_LOCKED 108
#define STORM_ERROR_OPEN_FAILED 110
#define STORM_ERROR_NEGATIVE_SEEK 131
#define STORM_ERROR_BAD_PATHNAME 161
#define STORM_ERROR_FILE_INVALID 1006
#define STORM_ERROR_NOT_AUTHENTICATED 1244
#define STORM_ERROR_ASSERTION 0x85100000
#define STORM_ERROR_BAD_ARGUMENT 0x85100065
#define STORM_ERROR_NOT_ARCHIVE 0x8510006C
#define STORM_ERROR_NOT_ENOUGH_ARGUMENTS 0x8510006D
#define STORM_ERROR_VERSION_MISMATCH 0x85100079
#define STORM_ERROR_MEM_NOT_ALLOCATED 0x8510007A
#define STORM_ERROR_MEM_CORRUPTED 0x8510007B
#define STORM_ERROR_MEM_INVALID 0x8510007C
#define STORM_ERROR_MEM_NOT_FREED 0x8510007E
#define STORM_ERROR_RESOURCES_NOT_RELEASED 0x8510007F
#define STORM_ERROR_OUT_OF_BOUNDS 0x85100080
#define STORM_ERROR_FILE_CORRUPTED 0x85100083
#define STORM_ERROR_FATAL 0x85100084
#define STORM_ERROR_FATAL_CONDITION 0x85100086

#define SLOG_EXPRESSION 0
#define SLOG_FUNCTION (-1)
#define SLOG_OBJECT (-2)
#define SLOG_HANDLE (-3)
#define SLOG_FILE (-4)
#define SLOG_EXCEPTION (-5)

#define SCMD_TYPE_BOOL 0x0
#define SCMD_TYPE_NUMBER 0x10000
#define SCMD_TYPE_STRING 0x20000
#define SCMD_TYPE_MASK 0x30000
#define SCMD_ARG_FLAG 0x0
#define SCMD_ARG_OPTIONAL 0x1000000
#define SCMD_ARG_REQUIRED 0x2000000
#define SCMD_ARG_MASK 0x3000000
#define SCMD_BOOL_CLEAR 0x1
#define SCMD_NUM_SIGNED 0x1
#define SCMD_CASE_SENSITIVE 0x100

#define SLOG_FLAG_OPENFILE 0x1
#define SLOG_FLAG_NOFILE 0x2
#define SLOG_FLAG_APPEND 0x4

#define SMEM_FLAG_ZEROMEMORY 0x8
#define SMEM_FLAG_NOREALLOC 0x10
#define SMEM_REALLOC_NULL 0xB00BEEE5
#define SMEM_DEBUG_NOEXITONFAILURE 0x10
#define SMEM_DEBUG_HEAPTRACKING 0x20

#define SREG_NONE 0x0
#define SREG_EXCLUDE_LOCAL_MACHINE 0x1
#define SREG_BATTLE_NET 0x2
#define SREG_EXCLUDE_CURRENT_USER 0x4
#define SREG_FLUSH_KEY 0x8
#define SREG_ABSOLUTE 0x10
#if defined(WOWDECOMP_TOOL_FEATURES)
#define SREG_MULTI_SZ 0x80 // (name inferred) SRegSaveData: the data is a list of strings, not binary
#endif

#define SRGN_AND 1
#define SRGN_OR 2
#define SRGN_XOR 3
#define SRGN_DIFF 4
#define SRGN_COPY 5
#define SRGN_PARAMONLY 6

#define MPQ_COMPRESSION_HUFFMANN 0x01
#define MPQ_COMPRESSION_ZLIB 0x02
#define MPQ_COMPRESSION_BZIP2 0x10
#define MPQ_COMPRESSION_SPARSE 0x20
#define MPQ_COMPRESSION_ADPCM_MONO 0x40
#define MPQ_COMPRESSION_ADPCM_STEREO 0x80

#define SSTR_HASH_CASESENSITIVE 0x1

#define STORM_OPTION_SERR_LEAK_SILENT_WARNING 1
#define STORM_OPTION_WAVE_CHUNK_SIZE 2
#define STORM_OPTION_SMEM_LEAK_SILENT_WARNING 3
#define STORM_OPTION_ALIGN_STREAMING_WAVE_DATA 4
#define STORM_OPTION_ECHO_TO_OUTPUT_DEBUG_STRING 5
#define STORM_OPTION_ALLOC_COUNTS 6
#define STORM_OPTION_SERR_SUPPRESS_LOGS 7
#define STORM_OPTION_CRC_ENABLED 9
#define STORM_OPTION_ORDERED_PRINTF_ENABLED 10
#define STORM_OPTION_UNICODE_ENABLED 11
#define STORM_OPTION_UNK_0024 12
#define STORM_OPTION_SERR_SUPPRESS_REPEATS 13 // (name inferred)

#define STORM_SERVICE_GETALLOCATOR 1
#define STORM_SERVICE_GENERATEREPORT 2
#define STORM_SERVICE_I64TOSTRING 3
#define STORM_SERVICE_MARKALLHEAPS 4

class BigData;
struct HINSTANCE__;
struct HWND__;
struct SSignatureData;

void SARC4PrepareKey(const void* key, uint32_t length, SARC4Key* outKey);
void SARC4ProcessBuffer(uint8_t* data, uint32_t length, const SARC4Key* inKey, SARC4Key* outKey);

void STORMAPI SBigAdd(BigData* a, const BigData* b, const BigData* c);
void STORMAPI SBigBitLen(BigData* a, uint32_t* bits);
int32_t STORMAPI SBigCompare(const BigData* a, const BigData* b);
void STORMAPI SBigDel(BigData* num);
void STORMAPI SBigFromBinary(BigData* num, const void* data, uint32_t bytes);
void STORMAPI SBigFromUnsigned(BigData* num, uint32_t val);
void STORMAPI SBigMod(BigData* a, const BigData* b, const BigData* c);
void STORMAPI SBigMul(BigData* a, const BigData* b, const BigData* c);
void STORMAPI SBigNew(BigData** num);
void STORMAPI SBigPowMod(BigData* a, const BigData* b, const BigData* c, const BigData* d);
void STORMAPI SBigSub(BigData* a, const BigData* b, const BigData* c);
void STORMAPI SBigToBinaryBuffer(const BigData* num, void* data, uint32_t maxBytes, uint32_t* bytes);
#if defined(WOWDECOMP_TOOL_FEATURES)
template <class T>
class TSGrowableArray;

void STORMAPI SBigAnd(BigData* a, const BigData* b, const BigData* c);
void STORMAPI SBigCopy(BigData* a, const BigData* b);
void STORMAPI SBigDec(BigData* a, const BigData* b);
void STORMAPI SBigDiv(BigData* a, const BigData* b, const BigData* c);
void STORMAPI SBigFindPrime(BigData* a, uint32_t bits, const BigData* c, const BigData* d);
void STORMAPI SBigFromStr(BigData* num, const char* str);
void STORMAPI SBigFromStream(BigData* num, const void* data, uint32_t maxBytes, uint32_t* bytes);
void STORMAPI SBigGcd(BigData* a, const BigData* b, const BigData* c);
void STORMAPI SBigInc(BigData* a, const BigData* b);
void STORMAPI SBigInvMod(BigData* a, const BigData* b, const BigData* c);
int32_t STORMAPI SBigIsEven(const BigData* a);
int32_t STORMAPI SBigIsOdd(const BigData* a);
int32_t STORMAPI SBigIsOne(const BigData* a);
int32_t STORMAPI SBigIsPrime(const BigData* a);
int32_t STORMAPI SBigIsZero(const BigData* a);
void STORMAPI SBigMulMod(BigData* a, const BigData* b, const BigData* c, const BigData* d);
void STORMAPI SBigNot(BigData* a, const BigData* b);
void STORMAPI SBigOr(BigData* a, const BigData* b, const BigData* c);
void STORMAPI SBigPow(BigData* a, const BigData* b, uint32_t c);
void STORMAPI SBigRand(BigData* a, const BigData* b, BigData* seed);
void STORMAPI SBigSet2Exp(BigData* a, uint32_t b);
void STORMAPI SBigSetOne(BigData* a);
void STORMAPI SBigSetZero(BigData* a);
void STORMAPI SBigShl(BigData* a, const BigData* b, uint32_t c);
void STORMAPI SBigShr(BigData* a, const BigData* b, uint32_t c);
void STORMAPI SBigSquare(BigData* a, const BigData* b);
void STORMAPI SBigToBinaryArray(const BigData* num, TSGrowableArray<uint8_t>* array, int32_t append);
void STORMAPI SBigToBinaryPtr(const BigData* num, const void** data, uint32_t* bytes);
void STORMAPI SBigToStrArray(const BigData* num, TSGrowableArray<char>* array, int32_t append);
void STORMAPI SBigToStrBuffer(const BigData* num, char* str, uint32_t chars);
void STORMAPI SBigToStrPtr(const BigData* num, const char** str);
void STORMAPI SBigToStreamArray(const BigData* num, TSGrowableArray<uint8_t>* array, int32_t append);
void STORMAPI SBigToStreamBuffer(const BigData* num, void* data, uint32_t maxBytes, uint32_t* bytes);
void STORMAPI SBigToStreamPtr(const BigData* num, const void** data, uint32_t* bytes);
void STORMAPI SBigToUnsigned(const BigData* num, uint32_t* val);
void STORMAPI SBigXor(BigData* a, const BigData* b, const BigData* c);
#endif

#if defined(WOWDECOMP_TOOL_FEATURES)
int32_t STORMAPI SCmdCheckId(uint32_t id);
int32_t STORMAPI SCmdGetStringAlloc(uint32_t id, char** buffer);
#endif
int32_t STORMAPI SCmdDestroy();
int32_t STORMAPI SCmdGetBool(uint32_t id);
uint32_t STORMAPI SCmdGetNum(uint32_t id);
int32_t STORMAPI SCmdGetString(uint32_t id, char* buffer, uint32_t bufferchars);
int32_t STORMAPI SCmdProcess(const char* cmdline, int32_t skipprogname, int32_t (STORMAPI* extracallback)(const char*), void (STORMAPI* errorcallback)(_CMDERROR*));
int32_t STORMAPI SCmdProcessCommandLine(int32_t (STORMAPI* extracallback)(const char*), void (STORMAPI* errorcallback)(_CMDERROR*));
int32_t STORMAPI SCmdRegisterArgList(const _ARGLIST* listptr, uint32_t numargs);
int32_t STORMAPI SCmdRegisterArgument(uint32_t flags, uint32_t id, const char* name, void* variableptr, uint32_t variablebytes, uint32_t setvalue, uint32_t setmask, int32_t (STORMAPI* callback)(_CMDPARAMS*, const char*));

uint32_t SCrcBuffer(const void* buffer, uint32_t length, uint32_t* crc, uint32_t flags);
uint32_t STORMAPI SCrcCompute(const void* buffer, uint32_t length, uint32_t* crc, uint32_t flags);

int32_t STORMAPI SCompCompress(void* dest, uint32_t* destsize, const void* source, uint32_t sourcesize, uint32_t compressiontypes, uint32_t hint, uint32_t optimization);
int32_t STORMAPI SCompDecompress(void* dest, uint32_t* destsize, const void* source, uint32_t sourcesize);
int32_t STORMAPI SCompDestroy();

void STORMAPI SErrCatchUnhandledExceptions();
// Freeze watchdog (SErrWatchdog.inl): empty unless built with WOWDECOMP_DEBUG_FEATURES.
void STORMAPI SErrStartWatchdog(uint32_t freezeSeconds, int32_t checkKeyboard);
void STORMAPI SErrStopWatchdog();
void STORMAPI SErrPingWatchdog();
int32_t STORMAPI SErrDestroy();
void SErrDisplayAppFatal(const char* format, ...);
[[noreturn]] void SErrDisplayAppFatalMessage(const char* message, const char* filename, int32_t linenumber);
void SErrDisplayAppFatalCustom(uint32_t errorcode, const char* format, ...);
void SErrDisplayAppFatalCustomV(uint32_t errorcode, const char* format, va_list args);
int32_t STORMAPI SErrDisplayError(uint32_t errorcode, const char* filename, int32_t linenumber, const char* description, int32_t recoverable, uint32_t exitcode, uint32_t unknown);
// Debug assertions. The 3.3.5.12213 Mac build keeps them; the 3.3.5a Windows release compiles them out, so they
// are only built with WOWDECOMP_ASSERTIONS. A failed STORM_ASSERT is fatal (recoverable 0); a failed
// STORM_ASSERT_RECOVERABLE lets the caller continue (recoverable 1). Macro names inferred.
#ifndef ARRSIZE
#define ARRSIZE(x) (sizeof(x) / sizeof((x)[0]))
#endif

#if defined(WOWDECOMP_ASSERTIONS)
#define STORM_ASSERT(x) ((x) ? (void)0 : (void)SErrDisplayError(STORM_ERROR_ASSERTION, __FILE__, __LINE__, #x, 0, 1, 0x11111111))
#define STORM_ASSERT_RECOVERABLE(x) ((x) ? (void)0 : (void)SErrDisplayError(STORM_ERROR_ASSERTION, __FILE__, __LINE__, #x, 1, 1, 0x11111111))
// Value assert: 12213 reports the expression with the float it checked ("\"%s\", %s = %f"), e.g. cmath.h's
// "x >= .0f" or Gxu.cpp's "CMath::finite_(zMin)". Macro name inferred.
#define STORM_ASSERT_FLOAT(x, value) ((x) ? (void)0 : (void)SErrDisplayErrorFmt(STORM_ERROR_ASSERTION, __FILE__, __LINE__, 0, 1, "\"%s\", %s = %f", #x, #value, static_cast<double>(value)))
// Integer value assert: 12213 prints the value in decimal and hex, plus as a four-character code when every byte is
// printable (e.g. ObjectAlloc.cpp's "(index < heapObjects)", ParticleSystem2.cpp's "*nextKey < keyTimes.count").
// Macro and helper names inferred.
#define STORM_ASSERT_INT(x, value) ((x) ? (void)0 : StormAssertIntFailed(__FILE__, __LINE__, #x, #value, static_cast<int32_t>(value)))
// String value assert: 12213 reports the expression with a string that says which object it was ("\"%s\", %s = \"%s\"",
// e.g. blp.cpp's "tempBuffer", filename). Macro name inferred.
#define STORM_ASSERT_STR(x, value) ((x) ? (void)0 : (void)SErrDisplayErrorFmt(STORM_ERROR_ASSERTION, __FILE__, __LINE__, 0, 1, "\"%s\", %s = \"%s\"", #x, #value, value))
#else
#define STORM_ASSERT(x) ((void)0)
#define STORM_ASSERT_RECOVERABLE(x) ((void)0)
#define STORM_ASSERT_FLOAT(x, value) ((void)0)
#define STORM_ASSERT_INT(x, value) ((void)0)
#define STORM_ASSERT_STR(x, value) ((void)0)
#endif

// Asserts the 3.3.5a Windows release keeps: the check stays and a failure calls SErrDisplayAppFatalMessage("", "", 0).
// Assertion builds report the expression instead (the 3.0.2 Windows assert build shows it). Macro name inferred.
#if defined(WOWDECOMP_ASSERTIONS)
#define STORM_ASSERT_FATAL(x) STORM_ASSERT(x)
#else
#define STORM_ASSERT_FATAL(x) ((x) ? (void)0 : SErrDisplayAppFatalMessage("", "", 0))
#endif

int32_t SErrDisplayErrorFmt(uint32_t errorcode, const char* filename, int32_t linenumber, int32_t recoverable, uint32_t exitcode, const char* format, ...);

#if defined(WOWDECOMP_ASSERTIONS)
// INLINED (inferred): the report behind STORM_ASSERT_INT.
inline void StormAssertIntFailed(const char* filename, int32_t linenumber, const char* expression, const char* name, int32_t value) {
    uint32_t bits = static_cast<uint32_t>(value);
    auto printable = [](uint32_t c) { return c >= 0x20 && c < 0x7F; };
    const char* format = "\"%s\", %s = %ld (0x%08X)";

    if (printable(bits >> 24) && printable((bits >> 16) & 0xFF) && printable((bits >> 8) & 0xFF) && printable(bits & 0xFF)) {
        format = "\"%s\", %s = %ld (0x%08X, '%c%c%c%c')";
    }

    SErrDisplayErrorFmt(STORM_ERROR_ASSERTION, filename, linenumber, 0, 1, format, expression, name, value, bits, bits >> 24, (bits >> 16) & 0xFF, (bits >> 8) & 0xFF, bits & 0xFF);
}
#endif
int32_t STORMAPI SErrGetErrorStr(uint32_t errorcode, char* buffer, uint32_t bufferchars);
uint32_t STORMAPI SErrGetLastError();
int32_t STORMAPI SErrGetLogLastPath(char* buf, uint32_t size);
void SErrInitialize();
int32_t STORMAPI SErrIsDisplayingError();
void STORMAPI SErrPrepareAppFatal(const char* filename, int32_t linenumber);
void STORMAPI SErrRegisterHandler(int32_t (STORMAPI* handler)(uint32_t, const char*, const char*, int32_t, const char*));
void STORMAPI SErrReportNamedResourceLeak(const char* handlename, const char* resourcename);
#if defined(WOWDECOMP_DEBUG_FEATURES)
void STORMAPI SErrReportResourceLeak(const char* handlename);
#endif
void STORMAPI SErrSetLastError(uint32_t errorcode);
void STORMAPI SErrSetLogCallback(int32_t (STORMAPI* callback)(char*, uint32_t));
void STORMAPI SErrSetLogTitleString(const char* title);

int32_t STORMAPI SEvtDestroy();
int32_t STORMAPI SEvtUnregisterType(uint32_t type, uintptr_t subtype);
#if defined(WOWDECOMP_TOOL_FEATURES)
int32_t STORMAPI SEvtBreakHandlerChain(void* data);
int32_t STORMAPI SEvtDispatch(uint32_t type, uintptr_t subtype, uint32_t id, void* data);
int32_t STORMAPI SEvtPopState(uint32_t type, uintptr_t subtype);
int32_t STORMAPI SEvtPushState(uint32_t type, uintptr_t subtype);
int32_t STORMAPI SEvtRegisterHandler(uint32_t type, uintptr_t subtype, uint32_t id, uint32_t flags, void (STORMAPI* handler)(void*));
int32_t STORMAPI SEvtUnregisterHandler(uint32_t type, uintptr_t subtype, uint32_t id, void (STORMAPI* handler)(void*));
#endif

void STORMAPI SLogClose(HSLOG log);
int32_t STORMAPI SLogCreate(const char* filename, uint32_t flags, HSLOG* log);
void STORMAPI SLogDestroy();
void STORMAPI SLogFlush(HSLOG log);
void STORMAPI SLogFlushAll();
void STORMAPI SLogInitialize();
void STORMAPI SLogVWrite(HSLOG log, const char* format, va_list arglist);
void SLogWrite(HSLOG log, const char* format, ...);
#if defined(WOWDECOMP_TOOL_FEATURES)
void STORMAPI SLogDump(HSLOG log, const void* data, uint32_t bytes);
void STORMAPI SLogGetDefaultDirectory(char* dirname, uint32_t dirnamesize);
int32_t STORMAPI SLogIsInitialized();
void SLogPend(HSLOG log, const char* format, ...);
int32_t STORMAPI SLogSetAbsIndent(HSLOG log, int32_t indent);
void STORMAPI SLogSetDefaultDirectory(const char* dirname);
int32_t STORMAPI SLogSetIndent(HSLOG log, int32_t deltaIndent);
void STORMAPI SLogSetTimestamp(HSLOG log, int32_t timeStamp);
#endif

void SDebugPrintf(const char* format, ...);

struct MEMREPORTENTRY {
    /* 0000 */ uint8_t unused_0000[16];
    /* 0010 */ uint32_t unk_0010;
    /* 0014 */ uint32_t unk_0014;
    /* 0018 */ uint8_t unused_0018[8];
    /* 0020 */ uint32_t lineAndFlag; // line number above the low bit (names inferred from CmdMemOutput)
    /* 0024 */ char filename[1];
};

extern int32_t g_memFullError;

void* STORMAPI SMemAlloc(size_t bytes, const char* filename, int32_t linenumber, uint32_t flags);
int32_t STORMAPI SMemDestroy();
int32_t STORMAPI SMemFree(void* ptr, const char* filename, int32_t linenumber, uint32_t flags);
#if defined(WOWDECOMP_TOOL_FEATURES)
size_t STORMAPI SMemGetSize(void* ptr, const char* filename, int32_t linenumber);
#endif
int32_t STORMAPI SMemIsValidPointer(void* ptr, size_t bytes, uint32_t flags);
void STORMAPI SMemInitialize();
void* STORMAPI SMemReAlloc(void* ptr, size_t bytes, const char* filename, int32_t linenumber, uint32_t flags);
void STORMAPI SMemSetDebugFlags(uint32_t flags, uint8_t changeMask);
void SMemGenerateReport(SMEMREPORTTYPE type, void (STORMAPI* callback)(void*, const MEMREPORTENTRY*), void* context);

int32_t STORMAPI SRegGetBaseKey(uint32_t flags, char* buffer, uint32_t bufferchars);
int32_t STORMAPI SRegLoadString(const char* keyname, const char* valuename, uint32_t flags, char* buffer, uint32_t buffersize);
int32_t STORMAPI SRegLoadValue(const char* keyname, const char* valuename, uint32_t flags, uint32_t* value);
int32_t STORMAPI SRegSaveString(const char* keyname, const char* valuename, uint32_t flags, const char* string);
int32_t STORMAPI SRegSaveValue(const char* keyname, const char* valuename, uint32_t flags, uint32_t value);
#if defined(WOWDECOMP_TOOL_FEATURES)
int32_t STORMAPI SRegDeleteKey(const char* keyname, uint32_t flags);
int32_t STORMAPI SRegDeleteValue(const char* keyname, const char* valuename, uint32_t flags);
int32_t STORMAPI SRegEnumKey(const char* baseKeyName, uint32_t flags, uint32_t subKeyIndex, char* keyNameBuffer, uint32_t bufferChars);
int32_t STORMAPI SRegGetNumSubKeys(const char* keyName, uint32_t flags, uint32_t* numSubKeys);
int32_t STORMAPI SRegLoadData(const char* keyname, const char* valuename, uint32_t flags, void* buffer, uint32_t buffersize, uint32_t* bytesread);
int32_t STORMAPI SRegSaveData(const char* keyname, const char* valuename, uint32_t flags, const void* data, uint32_t databytes);
#endif

void STORMAPI SRgnCombineRectf(HSRGN handle, const RECTF* rect, void* param, int32_t combinemode);
void STORMAPI SRgnCreate(HSRGN* handle, uint32_t reserved);
void STORMAPI SRgnDelete(HSRGN handle);
void STORMAPI SRgnDestroy();
void STORMAPI SRgnGetBoundingRectf(HSRGN handle, RECTF* rect);
#if defined(WOWDECOMP_TOOL_FEATURES)
void STORMAPI SRgnClear(HSRGN handle);
void STORMAPI SRgnCombineRecti(HSRGN handle, const RECT* rect, void* param, int32_t combinemode);
void STORMAPI SRgnDuplicate(HSRGN orighandle, HSRGN* handle, uint32_t reserved);
void STORMAPI SRgnGetBoundingRecti(HSRGN handle, RECT* rect);
void STORMAPI SRgnGetRectParamsf(HSRGN handle, const RECTF* rect, uint32_t* numparams, void** buffer);
void STORMAPI SRgnGetRectParamsi(HSRGN handle, const RECT* rect, uint32_t* numparams, void** buffer);
void STORMAPI SRgnGetRectsf(HSRGN handle, uint32_t* numrects, RECTF* buffer);
void STORMAPI SRgnGetRectsi(HSRGN handle, uint32_t* numrects, RECT* buffer);
int32_t STORMAPI SRgnIsPointInRegionf(HSRGN handle, float x, float y);
int32_t STORMAPI SRgnIsPointInRegioni(HSRGN handle, int32_t x, int32_t y);
int32_t STORMAPI SRgnIsRectInRegionf(HSRGN handle, const RECTF* rect);
int32_t STORMAPI SRgnIsRectInRegioni(HSRGN handle, const RECT* rect);
void STORMAPI SRgnOffsetf(HSRGN handle, float xoffset, float yoffset);
void STORMAPI SRgnOffseti(HSRGN handle, int32_t xoffset, int32_t yoffset);
#endif

int32_t SSignatureGenerate(const uint8_t* data, uint32_t size, const char* name, const uint8_t* modulus, uint32_t modulusSize, const uint8_t* pubExponent, uint32_t pubExponentSize, const uint8_t* privExponent, uint32_t privExponentSize, uint8_t* signature);
int32_t SSignatureVerify(const uint8_t* data, uint32_t size, const uint8_t* modulus, uint32_t modulusSize, const uint8_t* pubExponent, uint32_t pubExponentSize);
void SSignatureVerifyStream_Begin(SSignatureData** token, uint32_t modulusSize, uint32_t pubExponentSize);
int32_t SSignatureVerifyStream_Finish(SSignatureData* token, const uint8_t* modulus, const uint8_t* pubExponent);
uint32_t SSignatureVerifyStream_GetSignatureLength(SSignatureData* token);
void SSignatureVerifyStream_ProvideData(SSignatureData* token, const uint8_t* data, uint32_t size);

const char* STORMAPI SStrAdvanceCharsUTF8(const char* string, size_t chars);
char* SStrChr(const char* string, char search);
char* SStrChrR(const char* string, char search);
int32_t STORMAPI SStrCmp(const char* string1, const char* string2, size_t maxchars);
int32_t STORMAPI SStrCmpI(const char* string1, const char* string2, size_t maxchars);
int32_t STORMAPI SStrCmpUTF8I(const char* string1, const char* string2, size_t maxchars);
size_t STORMAPI SStrCopy(char* dest, const char* source, size_t destsize);
size_t STORMAPI SStrCopyUTF8(char* dest, const char* source, size_t destsize, size_t maxchars);
char* STORMAPI SStrDupA(const char* string, const char* fileName, int32_t lineNumber);
uint32_t STORMAPI SStrHash(const char* string, uint32_t flags, uint32_t seed);
uint32_t STORMAPI SStrHashHT(const char* string);
#if defined(WOWDECOMP_TOOL_FEATURES)
uint64_t STORMAPI SStrHash64(const char* string, uint32_t flags, uint64_t seed);
double STORMAPI SStrToDouble(const char* string);
#endif
void STORMAPI SStrDestroy();
void STORMAPI SStrInitialize();
size_t STORMAPI SStrLen(const char* string);
size_t STORMAPI SStrLen(const uint16_t* string);
size_t STORMAPI SStrLenUTF8(const char* string);
size_t STORMAPI SStrLenUTF8(const char* string, size_t maxchars);
void STORMAPI SStrLower(char* string);
size_t STORMAPI SStrPack(char* dest, const char* source, size_t destsize);
size_t SStrPrintf(char* dest, size_t maxchars, const char* format, ...);
int32_t STORMAPI SStrSortUTF8I(const char* string1, const char* string2, size_t maxchars);
char* SStrStr(const char* string, const char* search);
char* SStrStrI(const char* string, const char* search);
const char* SStrStrUTF8I(const char* string, const char* search);
float STORMAPI SStrToFloat(const char* string);
int32_t STORMAPI SStrToInt(const char* string);
int64_t STORMAPI SStrToInt64(const char* string);
uint32_t STORMAPI SStrToUnsigned(const char* string);
uint32_t STORMAPI SStrToUnsigned(const char** string);
void STORMAPI SStrTokenize(const char** string, char* buffer, size_t bufferchars, const char* whitespace, int32_t* quoted);
void STORMAPI SStrUpper(char* string);
size_t SStrVPrintf(char* dest, size_t maxchars, const char* format, va_list arglist);

char* Int64ToString(int64_t num, char* buf, size_t destsize);
int32_t vsnoprintf(char* out, size_t outSize, const char* format, va_list argumentList);
int32_t vsoprintf(char* out, const char* format, va_list argumentList);

void* SCreateThread(uint32_t dwStackSize, uint32_t (STORMAPI* lpStartAddress)(void*), void* lpParameter, uint32_t dwCreationFlags, uint32_t* lpThreadId, char* threadName);
void* STORMAPI SCreateThread(uint32_t (STORMAPI* lpStartAddress)(void*), void* lpParameter, uint32_t* lpThreadId, void* linuxData, char* threadName, uint32_t stackSize);
int32_t STORMAPI SCreateProcess(const char* appName, char* commandLine, void (*callbackWhenProcessCompletes)(void*), void* callbackData);
uint32_t STORMAPI SGetCurrentProcessId();
uint32_t STORMAPI SGetCurrentThreadId();
int32_t STORMAPI SGetCurrentThreadPriority();
int32_t STORMAPI SGetThreadName(uint32_t threadId, char* buffer, int32_t bufferchars);
void SServerDestroy();
void SServerInitialize();
int32_t STORMAPI SSetCurrentProcessAffinityMask(size_t mask);
int32_t STORMAPI SSetCurrentThreadPriority(int32_t priority);

int32_t STORMAPI SUniConvertUTF16to8(char* dst, uint32_t dstmaxchars, const uint16_t* src, uint32_t srcmaxchars, uint32_t* dstchars, uint32_t* srcchars);
int32_t STORMAPI SUniConvertUTF8to16(uint16_t* dst, uint32_t dstmaxchars, const char* src, uint32_t srcmaxchars, uint32_t* dstchars, uint32_t* srcchars);
int32_t STORMAPI SUniConvertUTF8to16Len(const char* src, uint32_t srcmaxchars, uint32_t* srcchars);

// What SUniSGetUTF8 and sgetu8 return instead of a character (names inferred)
#define SUNI_END_OF_STRING 0xFFFFFFFF
#define SUNI_MALFORMED 0x80000000

#if defined(WOWDECOMP_TOOL_FEATURES)
int32_t STORMAPI SUniConvertUTF16to8Len(const uint16_t* src, uint32_t srcmaxchars, uint32_t* srcchars);
uint32_t STORMAPI SUniConvertDosToUTF16(uint16_t* dest, const char* source, uint32_t destsize);
uint32_t STORMAPI SUniConvertMacToUTF16(uint16_t* dest, const char* source, uint32_t destsize);
uint32_t STORMAPI SUniConvertWinToUTF16(uint16_t* dest, const char* source, uint32_t destsize);
uint32_t STORMAPI SUniConvertUTF16ToDos(char* dest, const uint16_t* source, uint32_t destsize);
uint32_t STORMAPI SUniConvertUTF16ToMac(char* dest, const uint16_t* source, uint32_t destsize);
uint32_t STORMAPI SUniConvertUTF16ToWin(char* dest, const uint16_t* source, uint32_t destsize);
int32_t STORMAPI SUniFindAfterUTF8Chr(const char* utf8String, int32_t index);
int32_t STORMAPI SUniFindUTF8ChrStart(const char* utf8String, int32_t index);
uint32_t STORMAPI SUniSGetUTF8(const char* strptr, int32_t* chars);
char* STORMAPI SUniSPutUTF8(uint32_t c, char* strptr);
#endif

int32_t STORMAPI SMsgDestroy();
HWND__* STORMAPI SMsgGetDefaultWindow();

int32_t STORMAPI zlib_compress(uint8_t* dest, uint32_t* destLen, const uint8_t* source, uint32_t sourceLen, int32_t level);
int32_t STORMAPI zlib_uncompress(uint8_t* dest, uint32_t* destLen, const uint8_t* source, uint32_t sourceLen);

int32_t StormCallService(int32_t selector, ...);
void STORMAPI StormDestroy();
[[noreturn]] void StormExit(int32_t code);
[[noreturn]] void StormExitProcess(int32_t code);
HINSTANCE__* STORMAPI StormGetInstance();
void STORMAPI StormInitialize();
void StormRtlDestroy();
void StormRtlInitialize();
int32_t STORMAPI StormSetOption(int32_t optname, void* optval, uint32_t optlen);
#if defined(WOWDECOMP_TOOL_FEATURES)
int32_t STORMAPI StormGetOption(int32_t optname, void* optval, uint32_t* optlen);
#endif

// WOWDECOMP_DEBUG_FEATURES keeps the bodies in every configuration (DebugLog.cpp).
#if defined(NDEBUG) && !defined(WOWDECOMP_DEBUG_FEATURES)
inline void DebugLog(const char* format, ...) {
}

inline void DebugLog(int32_t target, const char* format, ...) {
}

inline void DebugValidate(const char* expression) {
}
#else
void DebugLog(const char* format, ...);
void DebugLog(int32_t target, const char* format, ...);
void DebugValidate(const char* expression);
#if defined(WOWDECOMP_DEBUG_FEATURES)
// Port: the calls that pass a buffer they have formatted themselves, which may hold a '%'.
void DebugLog(char* text);
#endif
#endif

// INLINED
inline void* operator new(size_t bytes, const char* filename, int32_t linenumber) {
    return SMemAlloc(bytes, filename, linenumber, 0);
}

// INLINED
inline void operator delete(void* ptr, const char* filename, int32_t linenumber) {
    SMemFree(ptr, filename, linenumber, 0);
}

// INLINED
inline void* operator new[](size_t bytes, const char* filename, int32_t linenumber) {
    return SMemAlloc(bytes, filename, linenumber, 0);
}

// INLINED
inline void operator delete[](void* ptr, const char* filename, int32_t linenumber) {
    SMemFree(ptr, filename, linenumber, 0);
}

#endif
