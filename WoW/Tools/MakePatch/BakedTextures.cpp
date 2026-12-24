#include "BakedTextures.h"
#include <cstdio>
#include <cstring>
#include <set>

static const char s_table[] = "DBFilesClient\\CreatureDisplayInfoExtra.dbc";
static const uint32_t BAKE_NAME_COLUMN = 20; // CreatureDisplayInfoExtraRec::m_BakeName
static const uint32_t SHOWN = 10;

struct DBCHeader {
    char magic[4];
    uint32_t rows;
    uint32_t columns;
    uint32_t rowSize;
    uint32_t stringSize;
};

static bool GetBakeNames(const ByteArray& data, std::set<std::string, FileNameLess>& names) {
    DBCHeader header;

    if (data.size() < sizeof(header)) {
        return false;
    }

    memcpy(&header, data.data(), sizeof(header));
    const uint64_t strings = sizeof(header) + static_cast<uint64_t>(header.rows) * header.rowSize;

    if (memcmp(header.magic, "WDBC", 4) || header.columns <= BAKE_NAME_COLUMN || header.rowSize < 4 * header.columns || !header.stringSize
        || strings + header.stringSize != data.size() || data.back()) {
        return false;
    }

    for (uint32_t i = 0; i < header.rows; i++) {
        uint32_t offset;
        memcpy(&offset, &data[sizeof(header) + static_cast<size_t>(i) * header.rowSize + 4 * BAKE_NAME_COLUMN], sizeof(offset));

        if (offset < header.stringSize && data[strings + offset]) {
            names.insert(reinterpret_cast<const char*>(&data[strings + offset]));
        }
    }

    return true;
}

void CheckBakedTextures(const GameFiles& files) {
    ByteArray data;
    std::set<std::string, FileNameLess> names;
    std::set<std::string, FileNameLess> gameNames;

    if (!files.m_patchFiles.count(s_table) || !files.Read(s_table, data)) {
        return;
    }

    if (!GetBakeNames(data, names)) {
        fprintf(stderr, "Warning: %s is not the table 3.3.5 has\n", s_table);
        return;
    }

    // The game lacks a few of its own.
    if (files.ReadUnderPatch(s_table, data)) {
        GetBakeNames(data, gameNames);
    }

    uint32_t missing = 0;

    for (const std::string& name : names) {
        if (!gameNames.count(name) && !files.Exists("Textures\\BakedNpcTextures\\" + name) && ++missing <= SHOWN) {
            fprintf(stderr, "Warning: Textures\\BakedNpcTextures\\%s is missing: the NPCs that have it will have no skin\n", name.c_str());
        }
    }

    if (missing > SHOWN) {
        fprintf(stderr, "Warning: and %u more of them\n", missing - SHOWN);
    }
}
