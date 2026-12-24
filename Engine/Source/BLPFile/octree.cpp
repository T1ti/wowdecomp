#include "Engine/Source/BLPFile/blp.h"
#include <cstring>
#include "Engine/Source/Storm/H/storm.h"

// The 256 colors of a paletted texture, by reducing an octree of all it has. From Warcraft III's Blip.exe, whose debug
// information names the file, the functions and the variables; the client has none of it.

struct _NODE {
    bool bIsLeaf;
    uint32_t nPixelCount;
    uint64_t nRedSum; // 32 bits in the original, which a flat 4096x4096 texture overflows
    uint64_t nGreenSum;
    uint64_t nBlueSum;
    _NODE* pChild[8];
    _NODE* pNext;
};

static const uint32_t COLOR_BITS = 8; // (inferred)

static _NODE* CreateNode(uint32_t nLevel, uint32_t nColorBits, uint32_t* pLeafCount, _NODE** pReducibleNodes) {
    _NODE* pNode = static_cast<_NODE*>(SMemAlloc(sizeof(_NODE), __FILE__, __LINE__, SMEM_FLAG_ZEROMEMORY));
    pNode->bIsLeaf = nLevel == nColorBits;

    if (pNode->bIsLeaf) {
        ++*pLeafCount;
    } else {
        pNode->pNext = pReducibleNodes[nLevel];
        pReducibleNodes[nLevel] = pNode;
    }

    return pNode;
}

static void AddColor(_NODE** ppNode, uint8_t r, uint8_t g, uint8_t b, uint32_t nColorBits, uint32_t nLevel, uint32_t* pLeafCount, _NODE** pReducibleNodes) {
    if (!*ppNode) {
        *ppNode = CreateNode(nLevel, nColorBits, pLeafCount, pReducibleNodes);
    }

    if ((*ppNode)->bIsLeaf) {
        (*ppNode)->nPixelCount++;
        (*ppNode)->nRedSum += r;
        (*ppNode)->nGreenSum += g;
        (*ppNode)->nBlueSum += b;
        return;
    }

    const uint32_t shift = 7 - nLevel;
    const uint32_t nIndex = (((r >> shift) & 1) << 2) | (((g >> shift) & 1) << 1) | ((b >> shift) & 1);
    AddColor(&(*ppNode)->pChild[nIndex], r, g, b, nColorBits, nLevel + 1, pLeafCount, pReducibleNodes);
}

// Makes a leaf of the last node added on the deepest level that has one to reduce.
static void ReduceTree(uint32_t nColorBits, uint32_t* pLeafCount, _NODE** pReducibleNodes) { // (inferred)
    uint32_t i = nColorBits - 1;

    while (i > 0 && !pReducibleNodes[i]) {
        i--;
    }

    _NODE* pNode = pReducibleNodes[i];
    pReducibleNodes[i] = pNode->pNext;
    uint32_t nChildren = 0;

    for (_NODE*& pChild : pNode->pChild) {
        if (pChild) {
            pNode->nRedSum += pChild->nRedSum;
            pNode->nGreenSum += pChild->nGreenSum;
            pNode->nBlueSum += pChild->nBlueSum;
            pNode->nPixelCount += pChild->nPixelCount;
            SMemFree(pChild, __FILE__, __LINE__, 0);
            pChild = nullptr;
            nChildren++;
        }
    }

    pNode->bIsLeaf = true;
    *pLeafCount -= nChildren - 1;
}

static void DeleteTree(_NODE** ppNode) {
    for (_NODE*& pChild : (*ppNode)->pChild) {
        if (pChild) {
            DeleteTree(&pChild);
        }
    }

    SMemFree(*ppNode, __FILE__, __LINE__, 0);
    *ppNode = nullptr;
}

static void GetPaletteColors(const _NODE* pTree, BlpPalPixel* pPalEntries, uint32_t* pIndex) {
    if (pTree->bIsLeaf) {
        BlpPalPixel& entry = pPalEntries[(*pIndex)++];
        entry.r = static_cast<uint8_t>(pTree->nRedSum / pTree->nPixelCount);
        entry.g = static_cast<uint8_t>(pTree->nGreenSum / pTree->nPixelCount);
        entry.b = static_cast<uint8_t>(pTree->nBlueSum / pTree->nPixelCount);
        return;
    }

    for (const _NODE* pChild : pTree->pChild) {
        if (pChild) {
            GetPaletteColors(pChild, pPalEntries, pIndex);
        }
    }
}

// Returns the number of colors. The original fills Windows palette entries, through pallib.cpp's color map.
uint32_t CBLPFile::GetOctreePal(BlpPalPixel* pal, uint32_t count) const {
    _NODE* pTree = nullptr;
    _NODE* pReducibleNodes[COLOR_BITS + 1] = {};
    uint32_t nLeafCount = 0;

    for (uint32_t level = 0; level < this->m_numLevels; level++) {
        const C4Pixel* pixel = this->m_images[level].mip[0];

        for (uint32_t i = this->Pixels(level); i; i--, pixel++) {
            AddColor(&pTree, pixel->r, pixel->g, pixel->b, COLOR_BITS, 0, &nLeafCount, pReducibleNodes);

            while (nLeafCount > count) {
                ReduceTree(COLOR_BITS, &nLeafCount, pReducibleNodes);
            }
        }
    }

    uint32_t nIndex = 0;

    if (pTree) {
        GetPaletteColors(pTree, pal, &nIndex);
        DeleteTree(&pTree);
    }

    return nIndex;
}
