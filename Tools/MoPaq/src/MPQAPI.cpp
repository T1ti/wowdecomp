#include "Tools/MoPaq/h/mpqapi.h"
#include <cstring>
#include <windows.h>
#include "encrypt.h"
#include "sign.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Storm/Source/MD5.h"
#include "ThirdParty/zlib/zlib.h"

// See mpqapi.h.

namespace {

const uint32_t HEADER_SIGNATURE = 0x1A51504D; // 'MPQ\x1A'
const uint32_t SECTOR_SIZE_SHIFT = 3; // of new archives: 512 << 3
const uint32_t NO_BLOCK = 0xFFFFFFFF;      // the hash entry was never used
const uint32_t DELETED_BLOCK = 0xFFFFFFFE; // it was, and searches go on past it
const uint32_t MAX_BLOCK = 0xFFFFFFFD;

const char* const LISTFILE = "(listfile)";
const char* const ATTRIBUTES = "(attributes)";
const char* const SIGNATURE = "(signature)";

#pragma pack(push, 1)
struct _ARCHIVEHEADER {
    uint32_t signature;
    uint32_t headersize;
    uint32_t archivesize;
    uint16_t version;
    uint16_t sectorsizeshift;
    uint32_t hashoffset;
    uint32_t blockoffset;
    uint32_t hashcount;
    uint32_t blockcount;
    // Format 1
    uint64_t hiblockoffset;
    uint16_t hashoffsethi;
    uint16_t blockoffsethi;
};
#pragma pack(pop)

const uint32_t HEADER_SIZE_0 = 32;
const uint32_t HEADER_SIZE_1 = sizeof(_ARCHIVEHEADER);

struct _DISKBLOCKENTRY {
    uint32_t offset;
    uint32_t sizealloc;
    uint32_t sizefile;
    uint32_t flags;
};

// flags is 0 for free space, and everything is 0 for an entry not in use.
struct _BLOCKENTRY {
    uint32_t offset;
    uint32_t sizealloc;
    uint32_t sizefile;
    uint32_t flags;
    uint64_t time;
    uint32_t crc;
    _MPQMD5 md5;
};

struct _HASHENTRY {
    uint32_t hashcheck[2];
    uint32_t lcid;
    uint32_t block;
};

class LISTFILEENTRY : public TSHashObject<LISTFILEENTRY, HASHKEY_STRI> {};

struct ARCHIVE {
    HANDLE ioMPQ;
    uint32_t dwFlags;
    uint32_t dwAttribFlags;
    char szArchiveName[260];
    uint32_t dwHeaderOffset;
    uint16_t wVersion; // an archive keeps the one it has: format 1's header would not fit before format 0's files
    uint32_t dwHeaderSize;
    uint16_t wSectorSizeShift; // it keeps this one, too
    uint32_t dwNextFileStart; // where the files end; like all offsets, from the header
    TSGrowableArray<_BLOCKENTRY> blocks;
    uint32_t dwFirstUnused; // no unused block entry before this one
    TSGrowableArray<_HASHENTRY> hash;
    TSHashTable<LISTFILEENTRY, HASHKEY_STRI> filelist;
    bool filelistsuppress;
};

}

struct _HARCHIVE {
    ARCHIVE archive;
};

static uint32_t sgLcid;
static uint32_t scomp_compression = MPQ_COMPRESS_ZLIB;
static uint32_t scomp_optimization = MPQ_OPTIMIZE_DEFAULT;

static uint32_t GetSectorSize(const ARCHIVE* archive) {
    return 512 << archive->wSectorSizeShift;
}

// ---- Encryption

// The name without its path, which the key of a file comes from
static const char* GetFileName(const char* fullPath) {
    const char* name = fullPath;

    for (const char* c = fullPath; *c; c++) {
        if (*c == '\\' || *c == '/' || *c == ':') {
            name = c + 1;
        }
    }

    return name;
}

static uint32_t GetFileKey(const char* filename, const _BLOCKENTRY& block) {
    uint32_t key = Hash(GetFileName(filename), 3);
    return (block.flags & MPQ_FILE_FIXED_KEY) ? block.sizefile ^ (block.offset + key) : key;
}

// ---- Disk

static HANDLE OpenDiskFile(const char* path, uint32_t access, uint32_t disposition) {
    wchar_t wide[1024];

    if (!MultiByteToWideChar(CP_UTF8, 0, path, -1, wide, 1024)) {
        return INVALID_HANDLE_VALUE;
    }

    return CreateFileW(wide, access, FILE_SHARE_READ, nullptr, disposition, 0, nullptr);
}

static bool Seek(HANDLE file, uint64_t offset) {
    LARGE_INTEGER position;
    position.QuadPart = offset;
    return SetFilePointerEx(file, position, nullptr, FILE_BEGIN) != 0;
}

static bool ReadAt(ARCHIVE* archive, uint32_t offset, void* data, uint32_t bytes) {
    DWORD read;

    if (Seek(archive->ioMPQ, static_cast<uint64_t>(archive->dwHeaderOffset) + offset) && ReadFile(archive->ioMPQ, data, bytes, &read, nullptr) && read == bytes) {
        return true;
    }

    SetLastError(MPQ_ERROR_IO);
    return false;
}

static bool WriteAt(ARCHIVE* archive, uint32_t offset, const void* data, uint32_t bytes) {
    DWORD written;

    if (Seek(archive->ioMPQ, static_cast<uint64_t>(archive->dwHeaderOffset) + offset) && WriteFile(archive->ioMPQ, data, bytes, &written, nullptr) && written == bytes) {
        return true;
    }

    SetLastError(MPQ_ERROR_IO);
    return false;
}

static uint8_t* LoadDiskFile(const char* path, uint32_t* size, uint64_t* time) {
    HANDLE file = OpenDiskFile(path, GENERIC_READ, OPEN_EXISTING);

    if (file == INVALID_HANDLE_VALUE) {
        return nullptr;
    }

    uint8_t* data = nullptr;
    LARGE_INTEGER length;
    DWORD read;

    if (!GetFileSizeEx(file, &length)) {
        SetLastError(MPQ_ERROR_IO);
    } else if (length.QuadPart >= 0x7FFFFFFF) {
        SetLastError(MPQ_ERROR_TOO_BIG);
    } else {
        data = static_cast<uint8_t*>(SMemAlloc(static_cast<size_t>(length.QuadPart) + 1, __FILE__, __LINE__, 0));

        if (!ReadFile(file, data, length.LowPart, &read, nullptr) || read != length.LowPart) {
            SMemFree(data, __FILE__, __LINE__, 0);
            data = nullptr;
            SetLastError(MPQ_ERROR_IO);
        }
    }

    FILETIME filetime;

    if (time) {
        *time = GetFileTime(file, nullptr, nullptr, &filetime) ? (static_cast<uint64_t>(filetime.dwHighDateTime) << 32) | filetime.dwLowDateTime : 0;
    }

    CloseHandle(file);
    *size = length.LowPart;
    return data;
}

// ---- Tables

// The entry of the file, or else the free one where it would go; NO_BLOCK if there is neither.
static uint32_t HashName(ARCHIVE* archive, const char* filename, uint32_t lcid) {
    uint32_t mask = archive->hash.Count() - 1;
    uint32_t first = Hash(filename, 0) & mask;
    uint32_t check0 = Hash(filename, 1);
    uint32_t check1 = Hash(filename, 2);
    uint32_t free = NO_BLOCK;
    uint32_t index = first;

    do {
        const _HASHENTRY& entry = archive->hash[index];

        if (entry.block > MAX_BLOCK) {
            if (free == NO_BLOCK) {
                free = index;
            }

            if (entry.block == NO_BLOCK) {
                break;
            }
        } else if (entry.hashcheck[0] == check0 && entry.hashcheck[1] == check1 && entry.lcid == lcid) {
            return index;
        }

        index = (index + 1) & mask;
    } while (index != first);

    return free;
}

static bool HashAddEntry(ARCHIVE* archive, const char* filename, uint32_t block, uint32_t lcid) {
    uint32_t index = HashName(archive, filename, lcid);

    if (index == NO_BLOCK) {
        SetLastError(MPQ_ERROR_HASH_TABLE_FULL);
        return false;
    }

    _HASHENTRY& entry = archive->hash[index];

    if (entry.block <= MAX_BLOCK) {
        SetLastError(MPQ_ERROR_ALREADY_EXISTS);
        return false;
    }

    entry.hashcheck[0] = Hash(filename, 1);
    entry.hashcheck[1] = Hash(filename, 2);
    entry.lcid = lcid;
    entry.block = block;
    return true;
}

static _BLOCKENTRY* FindFile(ARCHIVE* archive, const char* filename) {
    uint32_t index = HashName(archive, filename, sgLcid);

    if (index != NO_BLOCK && archive->hash[index].block < archive->blocks.Count()) {
        _BLOCKENTRY* block = &archive->blocks[archive->hash[index].block];

        if (block->flags & MPQ_FILE_IN_USE) {
            return block;
        }
    }

    SetLastError(MPQ_ERROR_FILE_NOT_FOUND);
    return nullptr;
}

static uint32_t FindUnusedBlock(ARCHIVE* archive) {
    uint32_t index = archive->dwFirstUnused;

    while (index < archive->blocks.Count() && (archive->blocks[index].flags || archive->blocks[index].sizealloc)) {
        index++;
    }

    if (index == archive->blocks.Count()) {
        if (index == archive->blocks.m_alloc) {
            // TSGrowableArray grows by small steps.
            archive->blocks.Reserve(index + 1024, 1);
        }

        memset(archive->blocks.New(), 0, sizeof(_BLOCKENTRY));
    }

    archive->dwFirstUnused = index;
    return index;
}

static void ClearBlock(ARCHIVE* archive, uint32_t index) {
    memset(&archive->blocks[index], 0, sizeof(_BLOCKENTRY));

    if (index < archive->dwFirstUnused) {
        archive->dwFirstUnused = index;
    }
}

// Joins the free space around it, and gives it back to the end of the file area if it is there.
static void add_free_block(ARCHIVE* archive, uint32_t offset, uint32_t size) {
    if (!size) {
        return;
    }

    for (uint32_t i = 0; i < archive->blocks.Count(); i++) {
        const _BLOCKENTRY block = archive->blocks[i];

        if (block.flags || !block.sizealloc) {
            continue;
        }

        if (block.offset + block.sizealloc == offset) {
            offset = block.offset;
        } else if (offset + size != block.offset) {
            continue;
        }

        size += block.sizealloc;
        ClearBlock(archive, i);
    }

    if (offset + size == archive->dwNextFileStart) {
        archive->dwNextFileStart = offset;
        return;
    }

    _BLOCKENTRY& block = archive->blocks[FindUnusedBlock(archive)];
    block.offset = offset;
    block.sizealloc = size;
}

static uint32_t AllocateFileBlock(ARCHIVE* archive, uint32_t sizealloc, uint32_t sizefile, uint32_t flags) {
    uint32_t offset = archive->dwNextFileStart;
    uint32_t index = archive->blocks.Count();

    for (uint32_t i = 0; sizealloc && i < archive->blocks.Count(); i++) {
        if (!archive->blocks[i].flags && archive->blocks[i].sizealloc == sizealloc) {
            index = i;
            offset = archive->blocks[i].offset;
            break;
        }
    }

    if (index == archive->blocks.Count()) {
        // Room for the tables, too
        if (static_cast<uint64_t>(offset) + sizealloc > 0xF0000000) {
            SetLastError(MPQ_ERROR_TOO_BIG);
            return NO_BLOCK;
        }

        index = FindUnusedBlock(archive);
        archive->dwNextFileStart = offset + sizealloc;
    }

    _BLOCKENTRY& block = archive->blocks[index];
    memset(&block, 0, sizeof(block));
    block.offset = offset;
    block.sizealloc = sizealloc;
    block.sizefile = sizefile;
    block.flags = flags | MPQ_FILE_IN_USE;
    return index;
}

static void add_file_to_list(ARCHIVE* archive, const char* filename) {
    if (!archive->filelistsuppress && SStrCmpI(filename, LISTFILE, STORM_MAX_STR) && SStrCmpI(filename, ATTRIBUTES, STORM_MAX_STR) && !archive->filelist.Ptr(filename)) {
        archive->filelist.New(filename, 0, 0);
    }
}

static bool remove_file(ARCHIVE* archive, const char* filename) {
    if (!FindFile(archive, filename)) {
        return false;
    }

    uint32_t index = HashName(archive, filename, sgLcid);
    uint32_t block = archive->hash[index].block;
    archive->hash[index].block = DELETED_BLOCK;

    // Nothing to search past: the entries before it can be as if never used.
    uint32_t mask = archive->hash.Count() - 1;

    if (archive->hash[(index + 1) & mask].block == NO_BLOCK) {
        for (; archive->hash[index].block == DELETED_BLOCK; index = (index - 1) & mask) {
            archive->hash[index].block = NO_BLOCK;
        }
    }

    for (uint32_t i = 0; i < archive->hash.Count(); i++) {
        if (archive->hash[i].block == block) {
            // Another name, or another language's
            return true;
        }
    }

    _BLOCKENTRY freed = archive->blocks[block];
    ClearBlock(archive, block);

    if (!(freed.flags & MPQ_FILE_DELETED)) {
        add_free_block(archive, freed.offset, freed.sizealloc);
    }

    return true;
}

// ---- Files

// What the file is in the archive: for compressed files the sectors, after a table of where each starts, and then the
// checksums of those stored as they are (the others have zlib's or bzip2's own). Both are as the client expects them.
static uint8_t* ProcessBuffer(const uint8_t* source, uint32_t size, uint32_t sectorsize, uint32_t* flags, uint32_t* sizealloc) {
    // Too small to gain anything
    if (size < 4) {
        *flags &= ~MPQ_FILE_COMPRESSED;
    }

    uint32_t sectors = (size + sectorsize - 1) / sectorsize;

    if (!(*flags & MPQ_FILE_COMPRESSED)) {
        uint8_t* result = static_cast<uint8_t*>(SMemAlloc(size + 1, __FILE__, __LINE__, 0));
        memcpy(result, source, size);
        *sizealloc = size;
        return result;
    }

    // The checksums' key is not known, so encrypted files go without.
    bool checksums = !(*flags & MPQ_FILE_ENCRYPTED);
    uint32_t tablesize = 4 * (sectors + 1 + checksums);
    uint8_t* result = static_cast<uint8_t*>(SMemAlloc(tablesize + static_cast<size_t>(size) + 4 * sectors, __FILE__, __LINE__, 0));
    uint32_t* table = reinterpret_cast<uint32_t*>(result);
    uint32_t* sums = static_cast<uint32_t*>(SMemAlloc(4 * sectors, __FILE__, __LINE__, SMEM_FLAG_ZEROMEMORY));
    bool hassums = false;
    uint32_t offset = tablesize;

    for (uint32_t i = 0; i < sectors; i++) {
        uint32_t left = size - i * sectorsize;
        uint32_t bytes = left < sectorsize ? left : sectorsize;
        uint32_t stored = bytes;
        SCompCompress(result + offset, &stored, source + i * sectorsize, bytes, scomp_compression, 0, scomp_optimization);

        if (stored == bytes) {
            uint32_t sum = adler32(0, result + offset, stored);
            sums[i] = sum ? sum : 0xFFFFFFFF;
            hassums = true;
        }

        table[i] = offset;
        offset += stored;
    }

    table[sectors] = offset;

    if (checksums) {
        *flags |= MPQ_FILE_CHECKSUMS;

        if (hassums) {
            uint32_t stored = 4 * sectors;
            SCompCompress(result + offset, &stored, sums, 4 * sectors, MPQ_COMPRESS_ZLIB, 0, scomp_optimization);
            offset += stored;
        }

        table[sectors + 1] = offset;
    }

    SMemFree(sums, __FILE__, __LINE__, 0);
    *sizealloc = offset;
    return result;
}

// Both ways: the table with the key before the file's, then each sector with the next.
static void CryptBuffer(uint8_t* data, const _BLOCKENTRY& block, uint32_t sectorsize, uint32_t key, bool encrypt) {
    void (*crypt)(void*, uint32_t, uint32_t) = encrypt ? Encrypt : Decrypt;

    if (block.flags & MPQ_FILE_SINGLE) {
        crypt(data, block.sizealloc, key);
        return;
    }

    uint32_t sectors = (block.sizefile + sectorsize - 1) / sectorsize;

    if (!(block.flags & 0xFF00)) {
        for (uint32_t i = 0; i < sectors; i++) {
            uint32_t left = block.sizefile - i * sectorsize;
            crypt(data + i * sectorsize, left < sectorsize ? left : sectorsize, key + i);
        }

        return;
    }

    const uint32_t* table = reinterpret_cast<const uint32_t*>(data);
    uint32_t tablesize = 4 * (sectors + 1 + ((block.flags & MPQ_FILE_CHECKSUMS) != 0));

    if (!encrypt) {
        Decrypt(data, tablesize, key - 1);
    }

    for (uint32_t i = 0; i < sectors; i++) {
        if (table[i] > table[i + 1] || table[i + 1] > block.sizealloc) {
            break;
        }

        crypt(data + table[i], table[i + 1] - table[i], key + i);
    }

    if (encrypt) {
        Encrypt(data, tablesize, key - 1);
    }
}

static bool AddFileData(ARCHIVE* archive, const char* relativePath, uint32_t flags, const uint8_t* input, uint32_t inputSize, uint64_t time) {
    if (archive->dwFlags & MPQ_READ_ONLY) {
        SetLastError(MPQ_ERROR_READ_ONLY);
        return false;
    }

    uint32_t index = HashName(archive, relativePath, sgLcid);

    if (index == NO_BLOCK) {
        SetLastError(MPQ_ERROR_HASH_TABLE_FULL);
        return false;
    }

    if (archive->hash[index].block <= MAX_BLOCK) {
        if (!(flags & MPQ_FILE_REPLACE)) {
            SetLastError(MPQ_ERROR_ALREADY_EXISTS);
            return false;
        }

        remove_file(archive, relativePath);
    }

    flags &= MPQ_FILE_COMPRESSED | MPQ_FILE_ENCRYPTED | MPQ_FILE_FIXED_KEY;

    if (!(flags & MPQ_FILE_ENCRYPTED)) {
        flags &= ~MPQ_FILE_FIXED_KEY;
    }

    uint32_t sizealloc;
    uint8_t* data = ProcessBuffer(input, inputSize, GetSectorSize(archive), &flags, &sizealloc);
    uint32_t blockindex = AllocateFileBlock(archive, sizealloc, inputSize, flags);

    if (blockindex == NO_BLOCK) {
        SMemFree(data, __FILE__, __LINE__, 0);
        return false;
    }

    _BLOCKENTRY& block = archive->blocks[blockindex];

    // Its own attributes cannot be in it.
    if (SStrCmpI(relativePath, ATTRIBUTES, STORM_MAX_STR)) {
        block.time = time;
        SCrcCompute(input, inputSize, &block.crc, 7);
        MD5_CTX context;
        MD5Init(&context);
        MD5Update(&context, input, inputSize);
        MD5Final(block.md5.val, &context);
    }

    if (flags & MPQ_FILE_ENCRYPTED) {
        CryptBuffer(data, block, GetSectorSize(archive), GetFileKey(relativePath, block), true);
    }

    bool success = WriteAt(archive, block.offset, data, sizealloc);
    SMemFree(data, __FILE__, __LINE__, 0);

    if (!success) {
        add_free_block(archive, block.offset, block.sizealloc);
        ClearBlock(archive, blockindex);
        SetLastError(MPQ_ERROR_IO);
        return false;
    }

    HashAddEntry(archive, relativePath, blockindex, sgLcid);
    add_file_to_list(archive, relativePath);
    return true;
}

static bool DecompressSector(uint8_t* dest, uint32_t destsize, const uint8_t* source, uint32_t sourcesize) {
    uint32_t size = destsize;
    return SCompDecompress(dest, &size, source, sourcesize) && size == destsize;
}

static uint8_t* read_file(ARCHIVE* archive, const char* filename, uint32_t* outsize) {
    const _BLOCKENTRY* block = FindFile(archive, filename);

    if (!block) {
        return nullptr;
    }

    if (block->flags & MPQ_FILE_DELETED) {
        SetLastError(MPQ_ERROR_FILE_NOT_FOUND);
        return nullptr;
    }

    uint32_t size = block->sizefile;
    uint32_t sectorsize = GetSectorSize(archive);
    uint8_t* data = static_cast<uint8_t*>(SMemAlloc(static_cast<size_t>(block->sizealloc) + 4, __FILE__, __LINE__, 0));
    uint8_t* result = static_cast<uint8_t*>(SMemAlloc(static_cast<size_t>(size) + 1, __FILE__, __LINE__, 0));
    bool success = ReadAt(archive, block->offset, data, block->sizealloc);

    if (success && (block->flags & MPQ_FILE_ENCRYPTED)) {
        CryptBuffer(data, *block, GetSectorSize(archive), GetFileKey(filename, *block), false);
    }

    if (success && !(block->flags & 0xFF00)) {
        success = block->sizealloc >= size;
        memcpy(result, data, success ? size : 0);
    } else if (success && (block->flags & MPQ_FILE_SINGLE)) {
        success = DecompressSector(result, size, data, block->sizealloc);
    } else if (success) {
        uint32_t sectors = (size + sectorsize - 1) / sectorsize;
        const uint32_t* table = reinterpret_cast<const uint32_t*>(data);
        success = block->sizealloc >= 4 * (sectors + 1);

        for (uint32_t i = 0; success && i < sectors; i++) {
            uint32_t left = size - i * sectorsize;
            success = table[i] <= table[i + 1] && table[i + 1] <= block->sizealloc
                && DecompressSector(result + i * sectorsize, left < sectorsize ? left : sectorsize, data + table[i], table[i + 1] - table[i]);
        }
    }

    SMemFree(data, __FILE__, __LINE__, 0);

    if (!success) {
        SMemFree(result, __FILE__, __LINE__, 0);
        SetLastError(MPQ_ERROR_IO);
        return nullptr;
    }

    result[size] = 0;
    *outsize = size;
    return result;
}

// ---- The archive's own files

static void read_list_file(ARCHIVE* archive) {
    uint32_t size;
    uint8_t* data = read_file(archive, LISTFILE, &size);

    if (!data) {
        return;
    }

    for (char* line = reinterpret_cast<char*>(data); *line;) {
        size_t length = strcspn(line, ";\r\n");
        char* next = line + length;

        while (*next == ';' || *next == '\r' || *next == '\n') {
            *next++ = '\0';
        }

        if (length) {
            add_file_to_list(archive, line);
        }

        line = next;
    }

    SMemFree(data, __FILE__, __LINE__, 0);
}

static bool write_list_file(ARCHIVE* archive) {
    size_t size = 0;

    for (LISTFILEENTRY* entry = archive->filelist.Head(); entry; entry = archive->filelist.Next(entry)) {
        size += strlen(entry->m_key.m_str) + 2;
    }

    char* data = static_cast<char*>(SMemAlloc(size + 1, __FILE__, __LINE__, 0));
    char* cursor = data;

    for (LISTFILEENTRY* entry = archive->filelist.Head(); entry; entry = archive->filelist.Next(entry)) {
        size_t length = strlen(entry->m_key.m_str);
        memcpy(cursor, entry->m_key.m_str, length);
        memcpy(cursor + length, "\r\n", 2);
        cursor += length + 2;
    }

    bool success = AddFileData(archive, LISTFILE, MPQ_FILE_COMPRESSED, reinterpret_cast<uint8_t*>(data), static_cast<uint32_t>(size), 0);
    SMemFree(data, __FILE__, __LINE__, 0);
    return success;
}

static void ReadAdditionalAttributes(ARCHIVE* archive, uint32_t count) {
    uint32_t size;
    uint8_t* data = read_file(archive, ATTRIBUTES, &size);

    if (!data) {
        return;
    }

    uint32_t attrib = size >= 8 ? reinterpret_cast<uint32_t*>(data)[1] : 0;
    uint64_t expected = 8;
    expected += (attrib & MPQ_ATTRIBUTE_CRC) ? 4ull * count : 0;
    expected += (attrib & MPQ_ATTRIBUTE_TIME) ? 8ull * count : 0;
    expected += (attrib & MPQ_ATTRIBUTE_MD5) ? 16ull * count : 0;

    if (size == expected) {
        const uint8_t* cursor = data + 8;

        for (uint32_t i = 0; (attrib & MPQ_ATTRIBUTE_CRC) && i < count; i++, cursor += 4) {
            memcpy(&archive->blocks[i].crc, cursor, 4);
        }

        for (uint32_t i = 0; (attrib & MPQ_ATTRIBUTE_TIME) && i < count; i++, cursor += 8) {
            memcpy(&archive->blocks[i].time, cursor, 8);
        }

        for (uint32_t i = 0; (attrib & MPQ_ATTRIBUTE_MD5) && i < count; i++, cursor += 16) {
            memcpy(&archive->blocks[i].md5, cursor, 16);
        }
    }

    SMemFree(data, __FILE__, __LINE__, 0);
}

// The table has a line for every block, its own too: it takes the one CompactBlockTable adds at the end.
static bool WriteAdditionalAttributes(ARCHIVE* archive) {
    uint32_t count = archive->blocks.Count();
    uint32_t attrib = archive->dwAttribFlags;
    uint32_t size = 8;
    size += (attrib & MPQ_ATTRIBUTE_CRC) ? 4 * count : 0;
    size += (attrib & MPQ_ATTRIBUTE_TIME) ? 8 * count : 0;
    size += (attrib & MPQ_ATTRIBUTE_MD5) ? 16 * count : 0;
    uint8_t* data = static_cast<uint8_t*>(SMemAlloc(size, __FILE__, __LINE__, 0));
    uint8_t* cursor = data + 8;
    reinterpret_cast<uint32_t*>(data)[0] = 100;
    reinterpret_cast<uint32_t*>(data)[1] = attrib;

    for (uint32_t i = 0; (attrib & MPQ_ATTRIBUTE_CRC) && i < count; i++, cursor += 4) {
        memcpy(cursor, &archive->blocks[i].crc, 4);
    }

    for (uint32_t i = 0; (attrib & MPQ_ATTRIBUTE_TIME) && i < count; i++, cursor += 8) {
        memcpy(cursor, &archive->blocks[i].time, 8);
    }

    for (uint32_t i = 0; (attrib & MPQ_ATTRIBUTE_MD5) && i < count; i++, cursor += 16) {
        memcpy(cursor, &archive->blocks[i].md5, 16);
    }

    bool success = AddFileData(archive, ATTRIBUTES, MPQ_FILE_COMPRESSED, data, size, 0);
    SMemFree(data, __FILE__, __LINE__, 0);
    return success;
}

// ---- Opening and closing

// Finds the header, which is at a multiple of 512, or where the new archive goes. False on errors.
static bool FindHeader(HANDLE file, uint32_t flags, uint32_t padding, _ARCHIVEHEADER* header, uint32_t* offset) {
    LARGE_INTEGER size;
    *offset = 0;

    if (!GetFileSizeEx(file, &size)) {
        SetLastError(MPQ_ERROR_IO);
        return false;
    }

    if (flags & (MPQ_OPEN_EXISTING | MPQ_OPEN_ALWAYS)) {
        for (uint64_t position = 0; position + HEADER_SIZE_0 <= static_cast<uint64_t>(size.QuadPart) && position <= 0xFFFFFFFF; position += 512) {
            DWORD read;
            memset(header, 0, sizeof(*header));

            if (!Seek(file, position) || !ReadFile(file, header, sizeof(*header), &read, nullptr)) {
                SetLastError(MPQ_ERROR_IO);
                return false;
            }

            if (header->signature != HEADER_SIGNATURE) {
                continue;
            }

            if (header->version > 1 || header->sectorsizeshift > 15) {
                SetLastError(MPQ_ERROR_BAD_VERSION);
                return false;
            }

            if (header->version == 1 && (header->hiblockoffset || header->hashoffsethi || header->blockoffsethi)) {
                SetLastError(MPQ_ERROR_TOO_BIG);
                return false;
            }

            *offset = static_cast<uint32_t>(position);
            return true;
        }

        if ((flags & MPQ_OPEN_EXISTING) || size.QuadPart) {
            SetLastError(MPQ_ERROR_NOT_ARCHIVE);
            return false;
        }
    }

    memset(header, 0, sizeof(*header));

    // The file system fills the space before it with zeros.
    uint64_t start = (((flags & MPQ_APPEND_TO_FILE) ? size.QuadPart : 0) + static_cast<uint64_t>(padding) + 511) & ~511ull;

    if (start > 0xF0000000) {
        SetLastError(MPQ_ERROR_TOO_BIG);
        return false;
    }

    *offset = static_cast<uint32_t>(start);
    return true;
}

static bool ReadTables(ARCHIVE* archive, const _ARCHIVEHEADER& header) {
    if (!header.hashcount || (header.hashcount & (header.hashcount - 1)) || header.hashcount > 0x1000000 || header.blockcount > 0x1000000) {
        SetLastError(MPQ_ERROR_NOT_ARCHIVE);
        return false;
    }

    if (!ReadAt(archive, header.hashoffset, archive->hash.Ptr(), sizeof(_HASHENTRY) * header.hashcount)) {
        return false;
    }

    Decrypt(archive->hash.Ptr(), sizeof(_HASHENTRY) * header.hashcount, Hash("(hash table)", 3));

    // Changing an archive with a damaged table would destroy what is left of it.
    for (uint32_t i = 0; i < header.hashcount; i++) {
        if (archive->hash[i].block >= header.blockcount && archive->hash[i].block <= MAX_BLOCK) {
            SetLastError(MPQ_ERROR_NOT_ARCHIVE);
            return false;
        }
    }

    if (!header.blockcount) {
        return true;
    }

    uint32_t size = sizeof(_DISKBLOCKENTRY) * header.blockcount;
    _DISKBLOCKENTRY* blocks = static_cast<_DISKBLOCKENTRY*>(SMemAlloc(size, __FILE__, __LINE__, 0));
    bool success = ReadAt(archive, header.blockoffset, blocks, size);

    if (success) {
        Decrypt(blocks, size, Hash("(block table)", 3));
        archive->blocks.SetCount(header.blockcount);
        memset(archive->blocks.Ptr(), 0, sizeof(_BLOCKENTRY) * header.blockcount);

        for (uint32_t i = 0; i < header.blockcount; i++) {
            memcpy(&archive->blocks[i], &blocks[i], sizeof(_DISKBLOCKENTRY));
        }

        LARGE_INTEGER filesize;
        GetFileSizeEx(archive->ioMPQ, &filesize);

        for (uint32_t i = 0; success && i < header.blockcount; i++) {
            if (static_cast<uint64_t>(archive->dwHeaderOffset) + blocks[i].offset + blocks[i].sizealloc > static_cast<uint64_t>(filesize.QuadPart)) {
                SetLastError(MPQ_ERROR_NOT_ARCHIVE);
                success = false;
            }
        }

        if (success) {
            ReadAdditionalAttributes(archive, header.blockcount);
        }
    }

    SMemFree(blocks, __FILE__, __LINE__, 0);
    return success;
}

_HARCHIVE* MPQCreateArchive(const char* archiveName, uint32_t flags, uint32_t minFiles, uint32_t attribFlags, uint32_t padding) {
    if (!archiveName) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return nullptr;
    }

    if ((flags & (MPQ_READ_ONLY | MPQ_OPEN_EXISTING)) == MPQ_READ_ONLY) {
        SetLastError(MPQ_ERROR_READ_ONLY);
        return nullptr;
    }

    uint32_t hashcount = 16;

    while (hashcount < minFiles && hashcount < 0x1000000) {
        hashcount *= 2;
    }

    uint32_t disposition = CREATE_NEW;

    if (flags & (MPQ_OPEN_EXISTING | MPQ_APPEND_TO_FILE)) {
        disposition = OPEN_EXISTING;
    } else if (flags & MPQ_OPEN_ALWAYS) {
        disposition = OPEN_ALWAYS;
    } else if (flags & MPQ_CREATE_ALWAYS) {
        disposition = CREATE_ALWAYS;
    }

    HANDLE file = OpenDiskFile(archiveName, (flags & MPQ_READ_ONLY) ? GENERIC_READ : GENERIC_READ | GENERIC_WRITE, disposition);

    if (file == INVALID_HANDLE_VALUE) {
        return nullptr;
    }

    InitializeHashSource();
    _ARCHIVEHEADER header;
    uint32_t offset;

    if (!FindHeader(file, flags, padding, &header, &offset)) {
        uint32_t error = GetLastError();
        CloseHandle(file);
        SetLastError(error);
        return nullptr;
    }

    _HARCHIVE* handle = new _HARCHIVE;
    ARCHIVE* archive = &handle->archive;
    archive->ioMPQ = file;
    archive->dwFlags = flags;
    archive->dwAttribFlags = attribFlags & MPQ_ATTRIBUTE_ALL;
    SStrCopy(archive->szArchiveName, archiveName, sizeof(archive->szArchiveName));
    archive->dwHeaderOffset = offset;
    archive->wVersion = header.signature ? header.version : 1;
    archive->wSectorSizeShift = header.signature ? header.sectorsizeshift : SECTOR_SIZE_SHIFT;
    archive->dwHeaderSize = archive->wVersion ? HEADER_SIZE_1 : HEADER_SIZE_0;
    archive->dwNextFileStart = archive->dwHeaderSize;
    archive->dwFirstUnused = 0;
    archive->filelistsuppress = false;

    if (header.signature) {
        hashcount = header.hashcount;
    }

    archive->hash.SetCount(hashcount);
    memset(archive->hash.Ptr(), 0xFF, sizeof(_HASHENTRY) * hashcount);

    if (header.signature) {
        if (!ReadTables(archive, header)) {
            uint32_t error = GetLastError();
            CloseHandle(file);
            delete handle;
            SetLastError(error);
            return nullptr;
        }

        // The new files go after the last one, over the tables, which closing writes again.
        for (uint32_t i = 0; i < archive->blocks.Count(); i++) {
            const _BLOCKENTRY& block = archive->blocks[i];

            if (block.sizealloc && block.offset + block.sizealloc > archive->dwNextFileStart) {
                archive->dwNextFileStart = block.offset + block.sizealloc;
            }
        }

        read_list_file(archive);
    }

    // Only now: MPQCompactArchive and MPQIncreaseMaxFiles need the names in any case.
    archive->filelistsuppress = !(flags & MPQ_MAINTAIN_LISTFILE);
    return handle;
}

// Drops the unused entries. The free space is lost to the next one who opens the archive, until it is compacted.
static void CompactBlockTable(ARCHIVE* archive) {
    uint32_t count = archive->blocks.Count();
    uint32_t* moved = static_cast<uint32_t*>(SMemAlloc(4 * static_cast<size_t>(count) + 4, __FILE__, __LINE__, 0));
    uint32_t used = 0;

    for (uint32_t i = 0; i < count; i++) {
        moved[i] = used;

        if (archive->blocks[i].flags) {
            archive->blocks[used++] = archive->blocks[i];
        }
    }

    for (uint32_t i = 0; i < archive->hash.Count(); i++) {
        if (archive->hash[i].block < count) {
            archive->hash[i].block = moved[archive->hash[i].block];
        }
    }

    SMemFree(moved, __FILE__, __LINE__, 0);
    archive->blocks.SetCount(used);
    archive->dwFirstUnused = used;

    if (archive->dwAttribFlags) {
        memset(archive->blocks.New(), 0, sizeof(_BLOCKENTRY));
    }
}

static bool WriteTables(ARCHIVE* archive) {
    uint32_t hashsize = sizeof(_HASHENTRY) * archive->hash.Count();
    uint32_t blocksize = sizeof(_DISKBLOCKENTRY) * archive->blocks.Count();
    _ARCHIVEHEADER header = {};
    header.signature = HEADER_SIGNATURE;
    header.headersize = archive->dwHeaderSize;
    header.version = archive->wVersion;
    header.sectorsizeshift = archive->wSectorSizeShift;
    header.hashoffset = archive->dwNextFileStart;
    header.blockoffset = header.hashoffset + hashsize;
    header.hashcount = archive->hash.Count();
    header.blockcount = archive->blocks.Count();
    header.archivesize = header.blockoffset + blocksize;

    uint8_t* tables = static_cast<uint8_t*>(SMemAlloc(static_cast<size_t>(hashsize) + blocksize, __FILE__, __LINE__, 0));
    memcpy(tables, archive->hash.Ptr(), hashsize);

    for (uint32_t i = 0; i < archive->blocks.Count(); i++) {
        memcpy(tables + hashsize + i * sizeof(_DISKBLOCKENTRY), &archive->blocks[i], sizeof(_DISKBLOCKENTRY));
    }

    Encrypt(tables, hashsize, Hash("(hash table)", 3));
    Encrypt(tables + hashsize, blocksize, Hash("(block table)", 3));
    bool success = WriteAt(archive, header.hashoffset, tables, hashsize + blocksize) && WriteAt(archive, 0, &header, archive->dwHeaderSize);

    // The file ends where the tables do, without a signature, which would no longer be valid. Last, as it fails when
    // another program has the file mapped: the archive is good even so.
    if (success && !(Seek(archive->ioMPQ, static_cast<uint64_t>(archive->dwHeaderOffset) + header.archivesize) && SetEndOfFile(archive->ioMPQ))) {
        SetLastError(MPQ_ERROR_IO);
        success = false;
    }

    SMemFree(tables, __FILE__, __LINE__, 0);
    return success;
}

bool MPQCloseArchive(_HARCHIVE* handle, const char* keyFile) {
    ARCHIVE* archive = &handle->archive;
    bool success = true;

    if (!(archive->dwFlags & MPQ_READ_ONLY)) {
        uint32_t lcid = sgLcid;
        sgLcid = 0;
        remove_file(archive, SIGNATURE);
        remove_file(archive, ATTRIBUTES);
        remove_file(archive, LISTFILE);
        bool empty = true;

        for (uint32_t i = 0; empty && i < archive->blocks.Count(); i++) {
            empty = !archive->blocks[i].flags;
        }

        if (empty) {
            Seek(archive->ioMPQ, archive->dwHeaderOffset);
            SetEndOfFile(archive->ioMPQ);
            CloseHandle(archive->ioMPQ);
            wchar_t wide[260];

            if (!archive->dwHeaderOffset && MultiByteToWideChar(CP_UTF8, 0, archive->szArchiveName, -1, wide, 260)) {
                DeleteFileW(wide);
            }

            sgLcid = lcid;
            delete handle;
            return true;
        }

        if (!archive->filelistsuppress) {
            success = write_list_file(archive);
        }

        CompactBlockTable(archive);
        success = (!archive->dwAttribFlags || WriteAdditionalAttributes(archive)) && success;
        success = WriteTables(archive) && success;
        sgLcid = lcid;
    }

    uint32_t error = GetLastError();
    CloseHandle(archive->ioMPQ);

    if (success && keyFile && !(archive->dwFlags & MPQ_READ_ONLY) && !SignFile(archive->szArchiveName, archive->dwHeaderOffset, keyFile)) {
        success = false;
        error = MPQ_ERROR_SIGNING;
    }

    delete handle;

    if (!success) {
        SetLastError(error);
    }

    return success;
}

// ---- Adding and removing

bool MPQAddFile(_HARCHIVE* archive, const char* fullPath, const char* relativePath, uint32_t flags) {
    uint32_t size;
    uint64_t time;
    uint8_t* data = LoadDiskFile(fullPath, &size, &time);

    if (!data) {
        return false;
    }

    bool success = AddFileData(&archive->archive, relativePath, flags, data, size, time);
    SMemFree(data, __FILE__, __LINE__, 0);
    return success;
}

bool MPQCreateFileFromMemory(_HARCHIVE* archive, const char* relativePath, uint32_t flags, const void* input, uint32_t inputSize) {
    if (!relativePath || (!input && inputSize)) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return false;
    }

    return AddFileData(&archive->archive, relativePath, flags, static_cast<const uint8_t*>(input), inputSize, 0);
}

bool MPQAddDeleteMarker(_HARCHIVE* handle, const char* relativePath) {
    ARCHIVE* archive = &handle->archive;

    if (archive->dwFlags & MPQ_READ_ONLY) {
        SetLastError(MPQ_ERROR_READ_ONLY);
        return false;
    }

    remove_file(archive, relativePath);
    uint32_t index = FindUnusedBlock(archive);

    if (!HashAddEntry(archive, relativePath, index, sgLcid)) {
        return false;
    }

    // As in WoW's patches
    archive->blocks[index].offset = archive->dwHeaderSize;
    archive->blocks[index].flags = MPQ_FILE_IN_USE | MPQ_FILE_DELETED;
    add_file_to_list(archive, relativePath);
    return true;
}

bool MPQIsDeleteMarker(_HARCHIVE* archive, const char* relativePath) {
    const _BLOCKENTRY* block = FindFile(&archive->archive, relativePath);
    return block && (block->flags & MPQ_FILE_DELETED);
}

bool MPQDeleteFile(_HARCHIVE* handle, const char* relativePath) {
    ARCHIVE* archive = &handle->archive;

    if (archive->dwFlags & MPQ_READ_ONLY) {
        SetLastError(MPQ_ERROR_READ_ONLY);
        return false;
    }

    if (!remove_file(archive, relativePath)) {
        return false;
    }

    if (LISTFILEENTRY* entry = archive->filelist.Ptr(relativePath)) {
        archive->filelist.Delete(entry);
    }

    return true;
}

bool MPQHardlinkFiles(_HARCHIVE* handle, const char* linksFromTo) {
    ARCHIVE* archive = &handle->archive;

    while (*linksFromTo) {
        const char* from = linksFromTo;
        const char* to = from + strlen(from) + 1;
        linksFromTo = to + strlen(to) + 1;
        const _BLOCKENTRY* block = FindFile(archive, from);

        if (!block) {
            return false;
        }

        // An encrypted file's key comes from its name.
        if ((block->flags & MPQ_FILE_ENCRYPTED) && SStrCmpI(GetFileName(from), GetFileName(to), STORM_MAX_STR)) {
            SetLastError(ERROR_INVALID_PARAMETER);
            return false;
        }

        if (!HashAddEntry(archive, to, static_cast<uint32_t>(block - archive->blocks.Ptr()), sgLcid)) {
            return false;
        }

        add_file_to_list(archive, to);
    }

    return true;
}

static int CompareOffsets(const void* a, const void* b) {
    uint32_t left = (*static_cast<const _BLOCKENTRY* const*>(a))->offset;
    uint32_t right = (*static_cast<const _BLOCKENTRY* const*>(b))->offset;
    return left < right ? -1 : left > right;
}

bool MPQCompactArchive(_HARCHIVE* handle) {
    ARCHIVE* archive = &handle->archive;

    if (archive->dwFlags & MPQ_READ_ONLY) {
        SetLastError(MPQ_ERROR_READ_ONLY);
        return false;
    }

    uint32_t count = 0;
    _BLOCKENTRY** order = static_cast<_BLOCKENTRY**>(SMemAlloc(sizeof(_BLOCKENTRY*) * (archive->blocks.Count() + 1), __FILE__, __LINE__, 0));

    for (uint32_t i = 0; i < archive->blocks.Count(); i++) {
        _BLOCKENTRY* block = &archive->blocks[i];

        if (!block->flags) {
            ClearBlock(archive, i);
        } else if (!(block->flags & MPQ_FILE_DELETED)) {
            order[count++] = block;
        }
    }

    qsort(order, count, sizeof(order[0]), CompareOffsets);
    uint32_t next = archive->dwHeaderSize;
    bool success = true;

    for (uint32_t i = 0; success && i < count; i++) {
        _BLOCKENTRY* block = order[i];

        // Files that share data are not this library's.
        if (block->offset < next) {
            next = block->offset + block->sizealloc > next ? block->offset + block->sizealloc : next;
            continue;
        }

        // Moving it changes the key, which takes the name.
        if (block->offset != next && (block->flags & MPQ_FILE_FIXED_KEY)) {
            const char* name = nullptr;

            for (LISTFILEENTRY* entry = archive->filelist.Head(); entry && !name; entry = archive->filelist.Next(entry)) {
                name = FindFile(archive, entry->m_key.m_str) == block ? entry->m_key.m_str : nullptr;
            }

            if (!name) {
                SetLastError(MPQ_ERROR_NO_LISTFILE);
                success = false;
                break;
            }

            uint8_t* data = static_cast<uint8_t*>(SMemAlloc(static_cast<size_t>(block->sizealloc) + 4, __FILE__, __LINE__, 0));
            success = ReadAt(archive, block->offset, data, block->sizealloc);

            if (success) {
                CryptBuffer(data, *block, GetSectorSize(archive), GetFileKey(name, *block), false);
                block->offset = next;
                CryptBuffer(data, *block, GetSectorSize(archive), GetFileKey(name, *block), true);
                success = WriteAt(archive, next, data, block->sizealloc);
            }

            SMemFree(data, __FILE__, __LINE__, 0);
        } else if (block->offset != next) {
            uint8_t buffer[65536];

            for (uint32_t done = 0; success && done < block->sizealloc;) {
                uint32_t left = block->sizealloc - done;
                uint32_t bytes = left < sizeof(buffer) ? left : sizeof(buffer);
                success = ReadAt(archive, block->offset + done, buffer, bytes) && WriteAt(archive, next + done, buffer, bytes);
                done += bytes;
            }

            block->offset = next;
        }

        next += block->sizealloc;
    }

    SMemFree(order, __FILE__, __LINE__, 0);

    if (success) {
        archive->dwNextFileStart = next;
    }

    return success;
}

bool MPQIncreaseMaxFiles(_HARCHIVE* handle, uint32_t maxFiles) {
    ARCHIVE* archive = &handle->archive;
    uint32_t count = archive->hash.Count();
    uint32_t newcount = count;

    while (newcount < maxFiles && newcount < 0x1000000) {
        newcount *= 2;
    }

    if (newcount == count) {
        return true;
    }

    // The entries only have hashes: where one goes in a bigger table takes its name.
    _HASHENTRY* old = static_cast<_HASHENTRY*>(SMemAlloc(sizeof(_HASHENTRY) * count, __FILE__, __LINE__, 0));
    memcpy(old, archive->hash.Ptr(), sizeof(_HASHENTRY) * count);
    _HASHENTRY* original = static_cast<_HASHENTRY*>(SMemAlloc(sizeof(_HASHENTRY) * count, __FILE__, __LINE__, 0));
    memcpy(original, old, sizeof(_HASHENTRY) * count);
    archive->hash.SetCount(newcount);
    memset(archive->hash.Ptr(), 0xFF, sizeof(_HASHENTRY) * newcount);

    TSGrowableArray<const char*> names;

    for (LISTFILEENTRY* entry = archive->filelist.Head(); entry; entry = archive->filelist.Next(entry)) {
        *names.New() = entry->m_key.m_str;
    }

    *names.New() = LISTFILE;
    *names.New() = ATTRIBUTES;

    for (uint32_t i = 0; i < names.Count(); i++) {
        uint32_t check0 = Hash(names[i], 1);
        uint32_t check1 = Hash(names[i], 2);
        uint32_t index = Hash(names[i], 0) & (count - 1);

        // Every language's
        for (uint32_t n = 0; n < count && old[index].block != NO_BLOCK; n++, index = (index + 1) & (count - 1)) {
            if (old[index].block <= MAX_BLOCK && old[index].hashcheck[0] == check0 && old[index].hashcheck[1] == check1) {
                HashAddEntry(archive, names[i], old[index].block, old[index].lcid);
                old[index].block = DELETED_BLOCK;
            }
        }
    }

    for (uint32_t i = 0; i < count; i++) {
        if (old[i].block <= MAX_BLOCK) {
            // One without a name: back to the table as it was
            memcpy(archive->hash.Ptr(), original, sizeof(_HASHENTRY) * count);
            archive->hash.SetCount(count);
            SMemFree(original, __FILE__, __LINE__, 0);
            SMemFree(old, __FILE__, __LINE__, 0);
            SetLastError(MPQ_ERROR_NO_LISTFILE);
            return false;
        }
    }

    SMemFree(original, __FILE__, __LINE__, 0);

    SMemFree(old, __FILE__, __LINE__, 0);
    return true;
}

uint32_t MPQGetMaxFiles(_HARCHIVE* archive) {
    return archive->archive.hash.Count();
}

// ---- Queries

bool MPQFileExists(_HARCHIVE* archive, const char* relativePath) {
    const _BLOCKENTRY* block = FindFile(&archive->archive, relativePath);
    return block && !(block->flags & MPQ_FILE_DELETED);
}

uint32_t MPQGetFileSize(_HARCHIVE* archive, const char* relativePath) {
    const _BLOCKENTRY* block = FindFile(&archive->archive, relativePath);
    return block ? block->sizefile : 0;
}

bool MPQGetFileTime(_HARCHIVE* archive, const char* relativePath, uint64_t* time) {
    const _BLOCKENTRY* block = FindFile(&archive->archive, relativePath);
    *time = block ? block->time : 0;
    return block != nullptr;
}

uint32_t MPQGetFileCrc(_HARCHIVE* archive, const char* relativePath) {
    const _BLOCKENTRY* block = FindFile(&archive->archive, relativePath);
    return block ? block->crc : 0;
}

bool MPQGetFileMD5(_HARCHIVE* archive, const char* relativePath, _MPQMD5* md5) {
    const _BLOCKENTRY* block = FindFile(&archive->archive, relativePath);

    if (block) {
        *md5 = block->md5;
    }

    return block != nullptr;
}

bool MPQReadFileToMemory(_HARCHIVE* archive, const char* relativePath, uint8_t** buffer, uint32_t* size) {
    *buffer = read_file(&archive->archive, relativePath, size);
    return *buffer != nullptr;
}

void MPQEnumFiles(_HARCHIVE* archive, void (*callback)(const char* relativePath, void* param), void* param) {
    for (LISTFILEENTRY* entry = archive->archive.filelist.Head(); entry; entry = archive->archive.filelist.Next(entry)) {
        callback(entry->m_key.m_str, param);
    }
}

bool MPQCalcFileCrc(const char* fullPath, uint32_t* crc) {
    uint32_t size;
    uint8_t* data = LoadDiskFile(fullPath, &size, nullptr);

    if (data) {
        SCrcCompute(data, size, crc, 7);
        SMemFree(data, __FILE__, __LINE__, 0);
    }

    return data != nullptr;
}

bool MPQCalcFileMD5(const char* fullPath, _MPQMD5* md5) {
    uint32_t size;
    uint8_t* data = LoadDiskFile(fullPath, &size, nullptr);

    if (data) {
        MD5_CTX context;
        MD5Init(&context);
        MD5Update(&context, data, size);
        MD5Final(md5->val, &context);
        SMemFree(data, __FILE__, __LINE__, 0);
    }

    return data != nullptr;
}

// ---- Settings

bool MPQSetCompressionType(uint32_t compressionType) {
    if (compressionType != MPQ_COMPRESS_ZLIB && compressionType != MPQ_COMPRESS_BZIP2) {
        return false;
    }

    scomp_compression = compressionType;
    return true;
}

bool MPQSetOptimizationType(uint32_t optimizationType) {
    if (optimizationType > MPQ_OPTIMIZE_SPEED) {
        return false;
    }

    scomp_optimization = optimizationType;
    return true;
}

void MPQSetLocale(uint32_t lcid) {
    sgLcid = lcid;
}
