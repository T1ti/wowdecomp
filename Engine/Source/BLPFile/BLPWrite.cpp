#include "Engine/Source/BLPFile/blp.h"
#include <cstring>
#include "Engine/Source/Images/DxtEncode.h"
#include "Engine/Source/Images/MippedImg.h"
#include "Engine/Source/Os/OsFile.h"
#include "Engine/Source/Storm/H/storm.h"

// Writing BLP files: what the client does not have, as it only reads them. From Warcraft III's Blip.exe, whose debug
// information names the file and the functions. That one writes BLP1; the differences for WoW's BLP2 are from its
// textures: the palette and the pixels are as in BLP1, paletted textures have PIXEL_UNSPECIFIED as their preferred
// format, and DXT textures (which Blip.exe cannot write to a BLP) the one they are in, after a palette that is not used.

bool CBLPFile::SetAlphaBits(uint32_t alphaBits) {
    if (alphaBits != ALPHA_0 && alphaBits != ALPHA_1 && alphaBits != ALPHA_4 && alphaBits != ALPHA_8) {
        return false;
    }

    this->m_header.alphaSize = static_cast<uint8_t>(alphaBits);
    return true;
}

void CBLPFile::SetHasMips(bool hasMips) {
    this->m_header.hasMips = hasMips;
}

// Level 0 first: it gives the size.
bool CBLPFile::SetImage(const void* image, uint32_t width, uint32_t height, uint32_t alphaBits, uint32_t mipLevel) {
    if (!image || !width || !height) {
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return false;
    }

    if (!mipLevel) {
        this->Close();
        this->m_header.width = width;
        this->m_header.height = height;
        this->m_numLevels = this->HasMips() ? CalcLevelCount(width, height) : 1;

        if (!this->SetAlphaBits(alphaBits) || this->m_numLevels > BLP_MIP_SLOTS) {
            SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
            return false;
        }

        this->m_images = MippedImgAllocA(PIXEL_ARGB8888, width, height, __FILE__, __LINE__);
    }

    if (!this->m_images || mipLevel >= this->m_numLevels || width != this->Width(mipLevel) || height != this->Height(mipLevel)) {
        return false;
    }

    memcpy(this->m_images[mipLevel].mip[0], image, sizeof(C4Pixel) * width * height);
    return true;
}

bool CBLPFile::GenerateMipLevel(uint32_t mipLevel, uint32_t sourceMipLevel) {
    if (!this->m_images || mipLevel <= sourceMipLevel || mipLevel >= this->m_numLevels) {
        return false;
    }

    // FullShrink takes whole pixels only.
    if (this->Width(sourceMipLevel) % this->Width(mipLevel) || this->Height(sourceMipLevel) % this->Height(mipLevel)) {
        return false;
    }

    FullShrink(this->m_images[mipLevel].mip[0], this->Width(mipLevel), this->Height(mipLevel), this->m_images[sourceMipLevel].mip[0], this->Width(sourceMipLevel), this->Height(sourceMipLevel));
    return true;
}

// The original also takes levels made by hand, from files next to the source (name_mip1.tga).
bool CBLPFile::GenerateMipLevels() {
    for (uint32_t level = 1; level < this->m_numLevels; level++) {
        if (!this->GenerateMipLevel(level, 0)) {
            return false;
        }
    }

    return true;
}

uint32_t CBLPFile::AlphaBytes(uint32_t mipLevel) const { // (inferred)
    const uint32_t bytes = this->Pixels(mipLevel) * this->m_header.alphaSize / 8;
    return !this->m_header.alphaSize ? 0 : bytes ? bytes : 1;
}

void CBLPFile::MakeAlpha(uint8_t* alphaData, uint32_t mipLevel) const {
    const C4Pixel* pixel = this->m_images[mipLevel].mip[0];
    const uint32_t alphaSize = this->m_header.alphaSize;
    memset(alphaData, 0, this->AlphaBytes(mipLevel));

    for (uint32_t i = 0, bit = 0; alphaSize && i < this->Pixels(mipLevel); i++, bit += alphaSize) {
        alphaData[bit / 8] |= static_cast<uint8_t>((pixel[i].a >> (8 - alphaSize)) << (bit % 8));
    }
}

// The nearest color of the palette for each pixel (pallib.cpp's MapNearest; Blip does not dither).
void CBLPFile::PalettizeSourceImage(uint8_t* imageData, uint32_t mipLevel, uint32_t numColors) const {
    struct MATCHCACHE {
        uint32_t color;
        uint32_t index;
    };

    static const uint32_t CACHE_SIZE = 256;
    MATCHCACHE cache[CACHE_SIZE];
    memset(cache, 0xFF, sizeof(cache));
    const BlpPalPixel* palette = this->m_header.m_extended.m_palette;
    const C4Pixel* pixel = this->m_images[mipLevel].mip[0];

    for (uint32_t i = this->Pixels(mipLevel); i; i--, pixel++) {
        const uint32_t color = pixel->b | (pixel->g << 8) | (pixel->r << 16);
        MATCHCACHE& match = cache[(pixel->b + 2 * (pixel->g + 2 * pixel->r)) % CACHE_SIZE];

        if (match.color != color) {
            int32_t best = INT32_MAX;
            match.color = color;

            for (uint32_t j = 0; j < numColors; j++) {
                const int32_t r = pixel->r - palette[j].r;
                const int32_t g = pixel->g - palette[j].g;
                const int32_t b = pixel->b - palette[j].b;
                const int32_t distance = r * r + g * g + b * b;

                if (distance < best) {
                    best = distance;
                    match.index = j;
                }
            }
        }

        *imageData++ = static_cast<uint8_t>(match.index);
    }
}

// format is COLOR_PAL or COLOR_DXT; dxtFormat, for the latter, PIXEL_DXT1, PIXEL_DXT3 or PIXEL_DXT5.
bool CBLPFile::Write(const char* fileName, COLOR_FILE_FORMAT format, PIXEL_FORMAT dxtFormat) {
    if (!fileName || (format != COLOR_PAL && format != COLOR_DXT) || (format == COLOR_DXT && dxtFormat != PIXEL_DXT1 && dxtFormat != PIXEL_DXT3 && dxtFormat != PIXEL_DXT5)) {
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return false;
    }

    if (!this->m_images) {
        return false;
    }

    // Not left half written: put together first.
    uint32_t numColors = 0;
    uint32_t size = sizeof(this->m_header);
    memset(this->m_header.mipOffsets, 0, sizeof(this->m_header.mipOffsets));
    memset(this->m_header.mipSizes, 0, sizeof(this->m_header.mipSizes));
    memset(&this->m_header.m_extended, 0, sizeof(this->m_header.m_extended));
    this->m_header.colorEncoding = format;
    this->m_header.preferredFormat = static_cast<uint8_t>(format == COLOR_DXT ? dxtFormat : PIXEL_UNSPECIFIED);

    if (format == COLOR_PAL) {
        numColors = this->GetOctreePal(this->m_header.m_extended.m_palette, BLP_PALETTE_ENTRIES);
    }

    for (uint32_t level = 0; level < this->m_numLevels; level++) {
        this->m_header.mipOffsets[level] = size;
        this->m_header.mipSizes[level] = format == COLOR_DXT ? ((this->Width(level) + 3) / 4) * ((this->Height(level) + 3) / 4) * (dxtFormat == PIXEL_DXT1 ? 8 : 16)
                                                             : this->Pixels(level) + this->AlphaBytes(level);
        size += this->m_header.mipSizes[level];
    }

    uint8_t* data = static_cast<uint8_t*>(SMemAlloc(size, __FILE__, __LINE__, 0));
    memcpy(data, &this->m_header, sizeof(this->m_header));

    for (uint32_t level = 0; level < this->m_numLevels; level++) {
        uint8_t* image = data + this->m_header.mipOffsets[level];

        if (format == COLOR_DXT) {
            DxtEncode(dxtFormat, this->m_images[level].mip[0], this->Width(level), this->Height(level), this->m_header.alphaSize != ALPHA_0, image);
        } else {
            this->PalettizeSourceImage(image, level, numColors);
            this->MakeAlpha(image + this->Pixels(level), level);
        }
    }

    HOSFILE file = OsCreateFile(fileName, OS_GENERIC_WRITE, 0, OS_CREATE_ALWAYS, OS_FILE_ATTRIBUTE_NORMAL, OS_FILE_TYPE_ANY);
    bool written = false;

    if (file != HOSFILE_INVALID) {
        uint32_t bytesWritten;
        written = OsWriteFile(file, data, size, &bytesWritten) && bytesWritten == size;
        OsCloseFile(file);

        if (!written) {
            OsDeleteFile(fileName);
        }
    }

    SMemFree(data, __FILE__, __LINE__, 0);
    return written;
}
