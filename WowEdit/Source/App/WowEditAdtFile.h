#ifndef WOWEDIT_SOURCE_APP_WOWEDITADTFILE_H
#define WOWEDIT_SOURCE_APP_WOWEDITADTFILE_H

// WowEdit: map tile (ADT) files as the editor writes them (port).
//
// A tile is read the way the client reads it (CMapArea::ProcessIffChunks, CMapChunk::ProcessIffChunks): MVER (18) and
// MHDR, MCIN through the header's offset, each MCNK through its MCIN entry, then the MCNK's sub-chunks in file order
// with the sizes the client walks them with: MCNR as 448 bytes (the 435 bytes of normals and 13 of padding its size
// leaves out), MCAL from the MCNK header's sizeAlpha, MCLQ from its sizeLiquid. The same view works on a file read for
// saving and on a loaded area's copy of its file (CMapArea::rawAreaData), which the client's reader has changed only in
// those sizes and the MCIN flags.
//
// The editor's edits have a fixed size in the file (the MCNK area ID, the MCVT heights, the MCNR normals), so a save
// writes them in place: every chunk and offset of the tile stays as it was read, including data the client does not
// read. Save stages each edited tile beside its target in the project folder and replaces the targets only once all of
// them are written (CWowEditTileWriter).

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstdint>
#include <windows.h>
#include "Engine/Source/Storm/H/stpl.h"
#include "WoW/Common/MapDefs.h"

struct SMChunk;
struct SMMapObjDef;

// Map-wide chunk coordinates as a key (x + y * 1024); they stay valid while tiles stream in and out.
uint32_t WowEditChunkKey(int32_t chunkX, int32_t chunkY);
int32_t WowEditChunkKeyX(uint32_t key);
int32_t WowEditChunkKeyY(uint32_t key);
// The tile holding a chunk (tile x + tile y * 64), and a tile's file in the client's layout (World\Maps\<map>\...).
uint32_t WowEditChunkTile(uint32_t key);
void WowEditTilePath(uint32_t tile, char (&path)[260]);

// The data and size of the map file chunk at the offset, when it has the token and fits, with at least the minimum size.
uint8_t* WowEditIffChunkAt(uint8_t* data, uint32_t size, uint64_t offset, uint32_t token, uint32_t minimum, uint32_t* length);

// One MCNK of a tile: its header and the data the editor writes.
struct WowEditAdtChunk {
    SMChunk* header;
    float* height; // MCVT: TERRAIN_CHUNK_VERTEX_COUNT heights, from the MCNK position's z
    int8_t* normals; // MCNR: TERRAIN_CHUNK_VERTEX_COUNT normals, x y z each scaled to 127
};

static const uint32_t WOWEDIT_ADT_NORMALS_SIZE = TERRAIN_CHUNK_VERTEX_COUNT * 3;

class CWowEditAdtView {
    public:
    // False when the data is not a version 18 ADT with its chunk index.
    bool Open(void* data, uint32_t size);
    // Chunk x and y within the tile (0 to 15). False when its MCNK, MCVT or MCNR is missing or does not fit.
    bool GetChunk(int32_t x, int32_t y, WowEditAdtChunk& chunk) const;
    // The WMOs the tile places (MODF), with the file each names. False when the entry or its name does not fit.
    uint32_t GetMapObjCount() const;
    bool GetMapObj(uint32_t index, char (&name)[260], SMMapObjDef& def) const;

    private:
    const uint8_t* HeaderChunk(uint32_t field, uint32_t token, uint32_t* length) const;

    uint8_t* m_data = nullptr;
    uint32_t m_size = 0;
    const uint8_t* m_header = nullptr; // MHDR
    const uint8_t* m_chunkInfo = nullptr; // MCIN: SMChunkInfo for the 256 chunks
};

// Writes files beside their targets first and moves them over the targets once all are written, so that a failed save
// replaces nothing it had not finished; the staged files left over are deleted.
class CWowEditTileWriter {
    public:
    CWowEditTileWriter() = default;
    CWowEditTileWriter(const CWowEditTileWriter&) = delete;
    CWowEditTileWriter& operator=(const CWowEditTileWriter&) = delete;
    ~CWowEditTileWriter();

    // Creates the target's folders as needed.
    bool Stage(const char* target, const void* data, uint32_t size);
    // After the reads in flight, which may hold a target open. False when a target could not be replaced: saving again
    // is safe, as the edits patch the same bytes with the same values.
    bool Publish();

    private:
    struct Staged {
        char target[MAX_PATH];
        char temp[MAX_PATH];
    };

    TSGrowableArray<Staged> m_staged;
};

#endif

#endif
