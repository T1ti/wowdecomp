#ifndef TOOLS_MOPAQ_H_MPQAPI_H
#define TOOLS_MOPAQ_H_MPQAPI_H

// The MoPaQ library: writes MPQ archives. Restored from the library in mopaq.exe 4.20 and the Warcraft III World Editor,
// whose debug information names these files (h, src and mopaq; encrypt.h, sign.h and mopaq.h are inferred); the function
// names and arguments are theirs. The client never had it:
// it reads archives with its own code (Engine/Source/BlizzardCore/Source/Packages/Mopaq).
//
// Those builds are Warcraft III's. What the retail archives of WoW 3.3.5 have differently is as in them:
//  - the header is format 1, 44 bytes (their library writes format 0);
//  - compressed files have the table of sector checksums (MPQ_FILE_SECTOR_CRC);
//  - patches have delete markers (MPQAddDeleteMarker).
//  - the signature is the one the client checks (src/sign.cpp).
// Left out: compressed .WAV files (WAV.cpp, MPQAddWavFile), which the 3.3.5 client does not read, and PKWare compression,
// which WoW's archives do not use.
//
// Names and paths are UTF-8. Functions that fail set the last error (GetLastError), to a Win32 error or an MPQ_ERROR.
// Not thread safe.

#include <cstdint>

struct _HARCHIVE;

struct _MPQMD5 {
    uint8_t val[16];
};

// Names inferred; the values are the library's.
enum MPQ_ERROR : uint32_t {
    MPQ_ERROR_NOT_ARCHIVE = 0x85200064,
    MPQ_ERROR_BAD_VERSION = 0x85200065,
    MPQ_ERROR_FILE_NOT_FOUND = 0x85200066,
    MPQ_ERROR_NO_LISTFILE = 0x85200067,
    MPQ_ERROR_IO = 0x85200068,
    MPQ_ERROR_HASH_TABLE_FULL = 0x85200069,
    MPQ_ERROR_ALREADY_EXISTS = 0x8520006A,
    MPQ_ERROR_READ_ONLY = 0x8520006C,
    MPQ_ERROR_SIGNING = 0x8520006D,
    MPQ_ERROR_TOO_BIG = 0x85200070, // port: past the 4 GB the 32 bit offsets reach
};

// MPQCreateArchive. Without any of the three "open" flags it creates the archive, and fails if there is one.
enum MPQ_ARCHIVE_FLAGS : uint32_t {
    MPQ_OPEN_EXISTING = 0x04,
    MPQ_CREATE_ALWAYS = 0x08,
    MPQ_READ_ONLY = 0x10, // with MPQ_OPEN_EXISTING
    MPQ_OPEN_ALWAYS = 0x20,
    MPQ_APPEND_TO_FILE = 0x40, // the file has something else at its start: the archive goes after it
    MPQ_MAINTAIN_LISTFILE = 0x80,
};

enum MPQ_ATTRIBUTE_FLAGS : uint32_t {
    MPQ_ATTRIBUTE_CRC = 0x1,
    MPQ_ATTRIBUTE_TIME = 0x2,
    MPQ_ATTRIBUTE_MD5 = 0x4,
    MPQ_ATTRIBUTE_ALL = 0x7, // what WoW's archives have
};

// MPQAddFile and MPQCreateFileFromMemory
enum MPQ_FILE_FLAGS : uint32_t {
    MPQ_FILE_REPLACE = 0x00000001,
    MPQ_FILE_COMPRESSED = 0x00000200,
    MPQ_FILE_ENCRYPTED = 0x00010000,
    MPQ_FILE_FIXED_KEY = 0x00020000, // the key depends on the file's place and size
    MPQ_FILE_SINGLE = 0x01000000,    // in the archive only: read, never written
    MPQ_FILE_DELETED = 0x02000000,   // MPQAddDeleteMarker
    MPQ_FILE_CHECKSUMS = 0x04000000, // in the archive only: set on compressed files
    MPQ_FILE_IN_USE = 0x80000000,
};

enum MPQ_COMPRESSION_TYPE : uint32_t {
    MPQ_COMPRESS_ZLIB = 0x02, // the default, and what WoW's archives use
    MPQ_COMPRESS_BZIP2 = 0x10,
};

enum MPQ_OPTIMIZATION_TYPE : uint32_t {
    MPQ_OPTIMIZE_DEFAULT = 0,
    MPQ_OPTIMIZE_SIZE = 1,
    MPQ_OPTIMIZE_SPEED = 2,
};

// minFiles: how many files the archive will hold (rounded up to a power of two; MPQIncreaseMaxFiles raises it).
// padding: bytes to leave before the archive, rounded up to 512.
_HARCHIVE* MPQCreateArchive(const char* archiveName, uint32_t flags, uint32_t minFiles, uint32_t attribFlags, uint32_t padding);
// Writes the tables, "(listfile)" and "(attributes)". An archive left without files is deleted.
// Signs it if there is a key file (Engine/Tools/Signature).
bool MPQCloseArchive(_HARCHIVE* archive, const char* keyFile);

bool MPQAddFile(_HARCHIVE* archive, const char* fullPath, const char* relativePath, uint32_t flags);
bool MPQCreateFileFromMemory(_HARCHIVE* archive, const char* relativePath, uint32_t flags, const void* input, uint32_t inputSize);
// Port addition, after WoW's patches: the file is gone, also from the archives this one patches.
bool MPQAddDeleteMarker(_HARCHIVE* archive, const char* relativePath);
bool MPQIsDeleteMarker(_HARCHIVE* archive, const char* relativePath);
bool MPQDeleteFile(_HARCHIVE* archive, const char* relativePath);
// Pairs of names, "from\0to\0from\0to\0\0": to becomes another name of from.
bool MPQHardlinkFiles(_HARCHIVE* archive, const char* linksFromTo);

// Removes the holes that deleted and replaced files left.
bool MPQCompactArchive(_HARCHIVE* archive);
// Needs the list file.
bool MPQIncreaseMaxFiles(_HARCHIVE* archive, uint32_t maxFiles);
uint32_t MPQGetMaxFiles(_HARCHIVE* archive);

bool MPQFileExists(_HARCHIVE* archive, const char* relativePath);
uint32_t MPQGetFileSize(_HARCHIVE* archive, const char* relativePath);
bool MPQGetFileTime(_HARCHIVE* archive, const char* relativePath, uint64_t* time);
uint32_t MPQGetFileCrc(_HARCHIVE* archive, const char* relativePath);
bool MPQGetFileMD5(_HARCHIVE* archive, const char* relativePath, _MPQMD5* md5);
// The buffer is the caller's: SMemFree. It has a zero after the data.
bool MPQReadFileToMemory(_HARCHIVE* archive, const char* relativePath, uint8_t** buffer, uint32_t* size);
// Port addition: every name in the list file. The archive must not change meanwhile.
void MPQEnumFiles(_HARCHIVE* archive, void (*callback)(const char* relativePath, void* param), void* param);

// Of a file on disk
bool MPQCalcFileCrc(const char* fullPath, uint32_t* crc);
bool MPQCalcFileMD5(const char* fullPath, _MPQMD5* md5);

// For the files added after the call
bool MPQSetCompressionType(uint32_t compressionType);
bool MPQSetOptimizationType(uint32_t optimizationType);
void MPQSetLocale(uint32_t lcid);

#endif
