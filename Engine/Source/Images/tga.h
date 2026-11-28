#ifndef ENGINE_SOURCE_IMAGES_TGA_H
#define ENGINE_SOURCE_IMAGES_TGA_H

#include <cstddef>
#include <cstdint>
#include <windows.h>

class SFileImpl;

enum TGA_IMAGE_TYPE : uint8_t {
    TGA_NO_IMAGE_DATA = 0,
    TGA_COLOR_MAPPED = 1,
    TGA_TRUE_COLOR = 2,
    TGA_BLACK_N_WHITE = 3,
    TGA_RLE_COLOR_MAPPED = 9,
    TGA_RLE_TRUE_COLOR = 10,
    TGA_RLE_BLACK_N_WHITE = 11,
};

struct TGA32Pixel {
    /* 0000 */ uint8_t b;
    /* 0001 */ uint8_t g;
    /* 0002 */ uint8_t r;
    /* 0003 */ uint8_t a;
};

struct TGAImageDesc {
    /* 0000 */ uint8_t m_bAlphaChannelBits : 4;
    /* 0000 */ uint8_t m_bLeftRightOrder : 1;
    /* 0000 */ uint8_t m_bTopBottomOrder : 1;
    /* 0000 */ uint8_t m_bReserved : 2;
};

#pragma pack(push, 1)

struct TGAHeader {
    /* 0000 */ uint8_t bIDLength;
    /* 0001 */ uint8_t bColorMapType;
    /* 0002 */ uint8_t bImageType;
    /* 0003 */ uint16_t wColorMapStartIndex;
    /* 0005 */ uint16_t wColorMapEntries;
    /* 0007 */ uint8_t bColorMapEntrySize;
    /* 0008 */ uint16_t wXOrigin;
    /* 000A */ uint16_t wYOrigin;
    /* 000C */ uint16_t wWidth;
    /* 000E */ uint16_t wHeight;
    /* 0010 */ uint8_t bPixelDepth;
    /* 0011 */ TGAImageDesc desc;
};

struct TGAFooter {
    /* 0000 */ uint32_t dwExtensionOffset;
    /* 0004 */ uint32_t dwDeveloperOffset;
    /* 0008 */ char szSigniture[18];
};

#pragma pack(pop)

class CTgaFile {
    public:
    /* 0000 */ SFileImpl* m_file;
    /* 0004 */ uint8_t* m_image;
    /* 0008 */ TGAHeader m_header;
    /* 001C */ uint8_t* m_addlHeaderData;
    /* 0020 */ TGAFooter m_footer;
    /* 003C */ uint32_t m_imageBytes;
    /* 0040 */ uint8_t* m_colorMap;

    CTgaFile();
    ~CTgaFile();
    int32_t AddAlphaChannel(const void* pImg);
    void AddAlphaChannel(uint8_t* pAlphaData, uint8_t* pNoAlphaData, const uint8_t* alpha);
    uint32_t AlphaBits() const;
    int32_t BytesPerPixel() const;
    void Close();
    uint32_t ColorMapBytes();
    uint32_t ColorMapEntryBytes();
    int32_t Compress();
    uint32_t Height() const;
    uint8_t* Image();
    TGA32Pixel* ImageTGA32Pixel();
    BOOL IsTopDown() const;
    int32_t LoadImageData(uint32_t flags);
    int32_t Open(const char* fileName, int32_t flags);
    int32_t RemoveAlphaChannels();
    int32_t SetImage(const void* bits, uint16_t width, uint16_t height, uint8_t pixelDepth, uint8_t alphaBits, int32_t topBottomOrder, int32_t leftRightOrder);
    int32_t SetTopDown(int32_t set);
    uint32_t Width() const;
    int32_t Write(const char* path);

    private:
    void ConvertColorMapped(uint32_t flags);
    int32_t CountRun(const uint8_t* pImage, int32_t nMax);
    uint32_t PreImageBytes();
    int32_t ReadColorMappedImage(uint32_t flags);
    int32_t ReadRawImage(uint32_t flags);
    int32_t ReadRleImage(uint32_t flags);
    int32_t RleCompressLine(uint8_t** uncompressed, uint8_t** compressed);
    int32_t RLEDecompressImage(uint8_t* rleData, uint8_t* data);
    int32_t ValidateColorDepth();
};

#endif
