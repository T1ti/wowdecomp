#ifndef ENGINE_SOURCE_BLPFILE_BLP_H
#define ENGINE_SOURCE_BLPFILE_BLP_H

#include <cstddef>
#include <cstdint>
#include <windows.h>
#include "Engine/Source/BLPFile/Types.h"
#include "Engine/Source/Services/Types.h"

class CBLPFile {

    public:
    /* 0000 */ MipBits* m_images;
    /* 0004 */ BLPHeader m_header;
    /* 0498 */ void* m_inMemoryImage;
    /* 049C */ BOOL m_inMemoryNeedsFree;
    /* 04A0 */ uint32_t m_numLevels;
    /* 04A4 */ uint32_t m_quality;
    /* 04A8 */ uint32_t m_colorMapping;
    /* 04AC */ MipMapAlgorithm m_mipMapAlgorithm;
    /* 04B0 */ uint8_t* m_lockDecompMem;

    static int32_t ValidateHeader(const BLPHeader& header);

    CBLPFile();
    ~CBLPFile();

    void Close();
    uint32_t HasMips() const;
    uint32_t Height(uint32_t mipLevel) const;
    int32_t Lock(PIXEL_FORMAT format, uint32_t mipLevel, uint8_t*& data, uint32_t& stride);
    int32_t LockChain(PIXEL_FORMAT pixelFormat, MipBits*& images, uint32_t mipLevel);
    int32_t LockChain2(const char* fileName, PIXEL_FORMAT format, MipBits*& images, uint32_t mipLevel, int32_t inPlace);
    int32_t Open(const char* fileName, int32_t flags);
    uint32_t Pixels(uint32_t mipLevel) const;
    int32_t Source(void* data);
    int32_t Unlock(uint32_t mipLevel);
    uint32_t Width(uint32_t mipLevel) const;

    // For the tools (BLPWrite.cpp, octree.cpp); not in the client. SetHasMips and SetImage, then Write.
    bool GenerateMipLevel(uint32_t mipLevel, uint32_t sourceMipLevel);
    bool GenerateMipLevels();
    bool SetAlphaBits(uint32_t alphaBits);
    void SetHasMips(bool hasMips);
    bool SetImage(const void* image, uint32_t width, uint32_t height, uint32_t alphaBits, uint32_t mipLevel);
    bool Write(const char* fileName, COLOR_FILE_FORMAT format, PIXEL_FORMAT dxtFormat = PIXEL_DXT1);

    protected:
    void DecompPalARGB1555DitherFloydSteinberg(uint8_t* out, const void* in, uint32_t width, uint32_t height);
    void DecompPalARGB2565DitherFloydSteinberg(uint8_t* out, const void* in, uint32_t width, uint32_t height);
    void DecompPalARGB4444DitherFloydSteinberg(uint8_t* out, const void* in, uint32_t width, uint32_t height);
    void DecompPalARGB565DitherFloydSteinberg(uint8_t* out, const void* in, uint32_t width, uint32_t height);
    void DecompPalARGB8888(uint8_t* out, const void* tempBuffer, uint32_t colorSize);
    int32_t DecompPalDither(PIXEL_FORMAT format, uint32_t mipLevel, uint8_t* out, const void* in);
    void DecompPalFastPath(uint8_t* data, const void* tempbuffer, uint32_t colorSize);
    int32_t GetFormatSize(PIXEL_FORMAT format, uint32_t mipLevel, uint32_t* size, uint32_t* stride) const;
    BOOL IsValidMip(uint32_t mipLevel) const;

    uint32_t AlphaBytes(uint32_t mipLevel) const;
    uint32_t GetOctreePal(BlpPalPixel* pal, uint32_t count) const;
    void MakeAlpha(uint8_t* alphaData, uint32_t mipLevel) const;
    void PalettizeSourceImage(uint8_t* imageData, uint32_t mipLevel, uint32_t numColors) const;

    private:
    int32_t Lock2(const char* fileName, PIXEL_FORMAT format, uint32_t mipLevel, uint8_t* data, uint32_t& stride);

    protected:
    static uint8_t s_eightBitAlphaLookup[16];
    static uint8_t s_oneBitAlphaLookup[2];
};

#endif
