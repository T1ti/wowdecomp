#include <cstdint>
#include "Engine/Source/ComSat/SPIRIT/ipmr.h"

extern "C" {

// STATIC: 0x00B235A0
const uint8_t s_ipmrTableB235A0[11] = {
    0x01, 0x01, 0x01, 0x02, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05,
};

// STATIC: 0x00B235D8
const uint8_t s_ipmrTableB235D8[12] = {
    0x06, 0x06, 0x06, 0x0A, 0x13, 0x12, 0x14, 0x14, 0x14, 0x14, 0x14, 0x00,
};

// STATIC: 0x00B235E4
const uint8_t s_ipmrTableB235E4[12] = {
    0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x00,
};

// STATIC: 0x00B235F0
const uint8_t s_ipmrTableB235F0[12] = {
    0x01, 0x01, 0x01, 0x02, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x00,
};

// STATIC: 0x00B23754
const uint8_t s_ipmrTableB23754[4] = {
    0x07, 0x07, 0x07, 0x06,
};

// STATIC: 0x00B23768
const uint8_t s_ipmrTableB23768[4] = {
    0x07, 0x07, 0x06, 0x01,
};

// STATIC: 0x00B235FC
const uint8_t s_ipmrTableB235FC[11][4] = {
    { 0x00, 0x01, 0x00, 0x01 },
    { 0x00, 0x01, 0x00, 0x01 },
    { 0x00, 0x00, 0x00, 0x03 },
    { 0x00, 0x01, 0x00, 0x01 },
    { 0x00, 0x01, 0x00, 0x01 },
    { 0x00, 0x00, 0x00, 0x03 },
    { 0x00, 0x01, 0x00, 0x01 },
    { 0x00, 0x01, 0x00, 0x01 },
    { 0x00, 0x01, 0x00, 0x01 },
    { 0x00, 0x01, 0x00, 0x01 },
    { 0x00, 0x01, 0x00, 0x01 },
};

// STATIC: 0x00B23628
const uint32_t s_ipmrTableB23628[33] = {
    0x00000000, 0x00000001, 0x00000003, 0x00000007, 0x0000000F, 0x0000001F, 0x0000003F, 0x0000007F,
    0x000000FF, 0x000001FF, 0x000003FF, 0x000007FF, 0x00000FFF, 0x00001FFF, 0x00003FFF, 0x00007FFF,
    0x0000FFFF, 0x0001FFFF, 0x0003FFFF, 0x0007FFFF, 0x000FFFFF, 0x001FFFFF, 0x003FFFFF, 0x007FFFFF,
    0x00FFFFFF, 0x01FFFFFF, 0x03FFFFFF, 0x07FFFFFF, 0x0FFFFFFF, 0x1FFFFFFF, 0x3FFFFFFF, 0x7FFFFFFF,
    0xFFFFFFFF,
};

// VERIFY: 0f7acabc manual
// OFFSET: 0x008998E0
int32_t SPIRIT_IP_MR_V3_GetBits(SPIRIT_IPMR_STREAM* stream, int16_t count) {
    int32_t result = 0;
    int16_t index = static_cast<int16_t>(stream->m_bits) >> 3;
    int32_t shift = static_cast<int32_t>(stream->m_bits) % 8;
    int16_t remaining = count;
    int16_t bits = 8 - shift < count ? static_cast<int16_t>(8 - shift) : count;
    int32_t position = 0;

    while (true) {
        uint32_t value = stream->m_data[index];
        stream->m_bits += bits;
        remaining -= bits;
        result |= ((value >> shift) & ((1 << bits) - 1)) << position;

        if (remaining <= 0) {
            break;
        }

        position += bits;
        bits = remaining > 8 ? 8 : remaining;
        shift = 0;
        index++;
    }

    return result;
}

// VERIFY: 14a25117 auto
// OFFSET: 0x00899990
void SPIRIT_IP_MR_V3_ReadFrameHeader(SPIRIT_IPMR_FRAME* frame, SPIRIT_IPMR_STREAM* stream) {
    if (frame->unk_02A8) {
        frame->unk_0288 = SPIRIT_IP_MR_V3_GetBits(stream, 2);
    } else if (frame->m_mode == 0) {
        frame->unk_0288 = 0;
    } else if (frame->m_mode == 1) {
        frame->unk_0288 = 1;
    }

    if (frame->m_frameType) {
        int16_t flag = static_cast<int16_t>(SPIRIT_IP_MR_V3_GetBits(stream, 1));
        frame->unk_0294 = flag;
        frame->m_frameType = 2 * (flag == 0) + 1;
    } else {
        frame->unk_0294 = 1;
    }
}

// VERIFY: af3a02c9 manual
// OFFSET: 0x00899EE0
void SPIRIT_IP_MR_V3_ValidateStreamIndex(int16_t count, int16_t* index) {
    if (count == 0) {
        return;
    }

    if (count == 1 || *index > count - 2) {
        *index = -1;
    }
}

// VERIFY: b2932813 manual
// OFFSET: 0x00899E60
void SPIRIT_IP_MR_V3_ReadFrameFlags(SPIRIT_IPMR_FRAME* frame, SPIRIT_IPMR_STREAM* stream) {
    const uint8_t* widths = frame->m_lsfInterpolation >= 0 || frame->m_frameType == 3 ? s_ipmrTableB23754 : s_ipmrTableB23768;

    for (int32_t i = 0; i < 4; i++) {
        frame->m_lsfIndices[i] = SPIRIT_IP_MR_V3_GetBits(stream, widths[i]);
    }
}

// VERIFY: eba06dee manual
// OFFSET: 0x00899B80
int32_t SPIRIT_IP_MR_V3_NAME_68(int16_t kind, const SPIRIT_IPMR_FRAME* frame, int16_t index) {
    switch (kind) {
        case 0:
            if (frame->m_frameType == 3) {
                return 0;
            }

            return frame->m_lsfInterpolation >= 0 ? 0 : 4;

        case 1:
            return frame->m_voiced[index] != 0 ? 1 : 6;

        case 2:
            return frame->m_voiced[index] == 0 ? 6 : 2;

        case 3:
            return frame->m_strongPitch[index] == 0 ? 5 : 3;
    }

    return 6;
}

// VERIFY: 0bd3b66c manual
// OFFSET: 0x00899A80
int16_t SPIRIT_IP_MR_V3_NAME_152(SPIRIT_IPMR_FRAME* frame, SPIRIT_IPMR_STREAM* stream) {
    int16_t start = static_cast<int16_t>(stream->m_bits);

    if (static_cast<uint32_t>(frame->m_frameType) < 2) {
        for (int32_t i = 0; i < 4; i++) {
            frame->m_voiced[i] = static_cast<int16_t>(SPIRIT_IP_MR_V3_GetBits(stream, 1));
            frame->m_strongPitch[i] = static_cast<int16_t>(SPIRIT_IP_MR_V3_GetBits(stream, 1));
        }
    } else {
        frame->m_voiced[3] = 0;
        frame->m_voiced[2] = 0;
        frame->m_voiced[1] = 0;
        frame->m_voiced[0] = 0;
        frame->m_strongPitch[3] = 0;
        frame->m_strongPitch[2] = 0;
        frame->m_strongPitch[1] = 0;
        frame->m_strongPitch[0] = 0;
    }

    if (frame->m_frameType == 3) {
        frame->m_lsfInterpolation = 2;
    } else {
        frame->m_lsfInterpolation = static_cast<int16_t>((SPIRIT_IP_MR_V3_GetBits(stream, 2) - 1) % 4);

        if (frame->m_lsfInterpolation == 3) {
            frame->m_lsfInterpolation = -1;
        }
    }

    return static_cast<int16_t>(stream->m_bits - start);
}

// VERIFY: 69ac0237 manual
// OFFSET: 0x0089A0B0
int16_t SPIRIT_IP_MR_V3_NAME_67(const SPIRIT_IPMR_FRAME* frame, int16_t* sizes, int16_t* primary) {
    *primary = 1;

    for (int32_t i = 0; i < 7; i++) {
        sizes[i] = 0;
    }

    int16_t header = 0;

    if (frame->m_frameType == 4) {
        return 0;
    }

    if (frame->m_frameType != 0) {
        header = 1;
    }

    if (frame->m_frameType == 0 || frame->m_frameType == 1) {
        header += 8;
    }

    if (frame->m_frameType != 3) {
        header += 2;
    }

    if (*primary) {
        sizes[0] += header;
    } else {
        sizes[1] += header;
    }

    const uint8_t* widths = frame->m_lsfInterpolation >= 0 || frame->m_frameType == 3 ? s_ipmrTableB23754 : s_ipmrTableB23768;
    int16_t lsf = 0;

    for (int32_t i = 0; i < 4; i++) {
        lsf += widths[i];
    }

    sizes[SPIRIT_IP_MR_V3_NAME_68(0, frame, 0)] += lsf;

    if (frame->m_frameType == 3) {
        sizes[0] += 5;
        return sizes[0];
    }

    int16_t toggle = 0;

    for (int16_t i = 0; i < 4; i++) {
        int16_t next = 1 - toggle;

        if (frame->m_voiced[i]) {
            const int16_t* previous = &frame->m_lsfInterpolation;
            int16_t bits = next ? 8 : static_cast<int16_t>(2 * (previous[i] == 0) + 6);
            sizes[SPIRIT_IP_MR_V3_NAME_68(1, frame, i)] += bits;
            sizes[SPIRIT_IP_MR_V3_NAME_68(2, frame, i)] += 4;
        }

        toggle = next;
    }

    for (int16_t i = 0; i < 4; i++) {
        int16_t bits = frame->m_strongPitch[i] ? 26 : static_cast<int16_t>(s_ipmrTableB235D8[0] + s_ipmrTableB235E4[0] + s_ipmrTableB235F0[0]);
        sizes[SPIRIT_IP_MR_V3_NAME_68(3, frame, i)] += bits;
    }

    int16_t total = sizes[0];

    for (int32_t i = 1; i < 7; i++) {
        total += sizes[i];
    }

    return total;
}

// VERIFY: a5cfc0b4 manual
// OFFSET: 0x0089A78E
int16_t SPIRIT_IP_MR_V3_NAME_155(SPIRIT_IPMR_FRAME* frame, SPIRIT_IPMR_STREAM* stream, int16_t lost) {
    SPIRIT_IPMR_STREAM streams[7];
    streams[0] = *stream;
    int16_t sizes[8];
    int16_t primary;
    SPIRIT_IP_MR_V3_NAME_67(frame, sizes, &primary);
    int16_t secondary = primary == 0;

    if (frame->m_frameType == 0 || frame->m_frameType == 1) {
        sizes[secondary] -= 8;
    }

    if (frame->m_frameType != 3) {
        sizes[secondary] -= 2;
    }

    if (lost >= 2) {
        SPIRIT_IP_MR_V3_NAME_334(&sizes[lost - 1], 2 * (8 - lost));
    }

    for (int32_t i = 0; i < 6; i++) {
        streams[i + 1].m_data = stream->m_data;
        streams[i + 1].m_bits = streams[i].m_bits + sizes[i];
        streams[i + 1].m_size = stream->m_size;
    }

    int16_t index = static_cast<int16_t>(SPIRIT_IP_MR_V3_NAME_68(0, frame, 0));
    SPIRIT_IP_MR_V3_ValidateStreamIndex(lost, &index);

    if (index != -1) {
        SPIRIT_IP_MR_V3_ReadFrameFlags(frame, &streams[index]);
    }

    if (frame->m_frameType == 3) {
        frame->unk_9418 = static_cast<int16_t>(SPIRIT_IP_MR_V3_GetBits(&streams[0], 5));
        stream->m_bits = streams[0].m_bits;
        return static_cast<int16_t>(streams[0].m_bits);
    }

    int16_t toggle = 0;
    int16_t bits[4];
    const int16_t* previous = &frame->m_lsfInterpolation;

    for (int16_t i = 0; i < 4; i++) {
        toggle = 1 - toggle;

        if (frame->m_voiced[i]) {
            bits[i] = toggle ? 8 : static_cast<int16_t>(2 * (previous[i] == 0) + 6);
            index = static_cast<int16_t>(SPIRIT_IP_MR_V3_NAME_68(1, frame, i));
            SPIRIT_IP_MR_V3_ValidateStreamIndex(lost, &index);

            if (index != -1) {
                frame->m_subframes[i].m_lagIndex = static_cast<int16_t>(SPIRIT_IP_MR_V3_GetBits(&streams[index], bits[i]));
            }

            index = static_cast<int16_t>(SPIRIT_IP_MR_V3_NAME_68(2, frame, i));
            SPIRIT_IP_MR_V3_ValidateStreamIndex(lost, &index);

            if (index != -1) {
                frame->m_subframes[i].m_gainIndex = static_cast<int16_t>(SPIRIT_IP_MR_V3_GetBits(&streams[index], 4));
            }
        }
    }

    for (int16_t i = 0; i < 4; i++) {
        index = static_cast<int16_t>(SPIRIT_IP_MR_V3_NAME_68(3, frame, i));
        SPIRIT_IP_MR_V3_ValidateStreamIndex(lost, &index);

        if (index != -1) {
            SPIRIT_IPMR_STREAM* source = &streams[index];
            SPIRIT_IPMR_TRACK* track = &frame->m_tracks[i][0];

            if (frame->m_strongPitch[i]) {
                track->m_positionCode = SPIRIT_IP_MR_V3_GetBits(source, 17);
                track->m_gainIndex = static_cast<int16_t>(SPIRIT_IP_MR_V3_GetBits(source, 5));
                track->m_signs = static_cast<int16_t>(SPIRIT_IP_MR_V3_GetBits(source, 4));
            } else {
                track->m_positionCode = SPIRIT_IP_MR_V3_GetBits(source, s_ipmrTableB235D8[0]);
                track->m_gainIndex = static_cast<int16_t>(SPIRIT_IP_MR_V3_GetBits(source, s_ipmrTableB235E4[0]));
                track->m_signs = static_cast<int16_t>(SPIRIT_IP_MR_V3_GetBits(source, s_ipmrTableB235F0[0]));
            }
        }
    }

    stream->m_bits = streams[6].m_bits;

    if (!lost) {
        for (int16_t t = 1; t < frame->m_trackCount; t++) {
            for (int32_t i = 0; i < 4; i++) {
                SPIRIT_IPMR_TRACK* track = &frame->m_tracks[i][t];
                track->m_positionCode = SPIRIT_IP_MR_V3_GetBits(stream, static_cast<int16_t>(s_ipmrTableB235D8[t] - s_ipmrTableB235FC[t][i]));
                track->m_gainIndex = static_cast<int16_t>(SPIRIT_IP_MR_V3_GetBits(stream, s_ipmrTableB235E4[t]));
                track->m_signs = static_cast<int16_t>(SPIRIT_IP_MR_V3_GetBits(stream, s_ipmrTableB235F0[t]));
            }
        }
    }

    return 1;
}

// VERIFY: 8aa9f311 manual
// OFFSET: 0x00899EFF
void SPIRIT_IP_MR_V3_NAME_38(SPIRIT_IPMR_FRAME* frame, int16_t start) {
    for (int16_t t = start; t < frame->m_trackCount; t++) {
        int16_t shift = s_ipmrTableB235D8[t] - 6;
        int32_t mask = static_cast<int32_t>(s_ipmrTableB23628[shift]);

        if (t == 2 || t == 5) {
            int32_t* c0 = &frame->m_tracks[0][t].m_positionCode;
            int32_t* c1 = &frame->m_tracks[1][t].m_positionCode;
            int32_t* c2 = &frame->m_tracks[2][t].m_positionCode;
            int32_t* c3 = &frame->m_tracks[3][t].m_positionCode;
            int32_t value = ((((*c1 >> shift) + (((*c2 >> shift) + ((*c3 >> shift) << 6)) << 6)) << 6) + (*c0 >> shift));
            int32_t digit = value % 38;
            value = (value - digit) / 38;
            *c3 = (digit << shift) + (*c3 & mask);
            digit = value % 38;
            value = (value - digit) / 38;
            *c2 = (digit << shift) + (mask & *c2);
            *c1 = ((value % 38) << shift) + (*c1 & mask);
            *c0 = (*c0 & mask) + ((((value - value % 38) / 38) % 38) << shift);
        } else {
            for (int32_t pair = 0; pair < 2; pair++) {
                int32_t* a = &frame->m_tracks[pair * 2][t].m_positionCode;
                int32_t* b = &frame->m_tracks[pair * 2 + 1][t].m_positionCode;
                int32_t value = (*a >> shift) + ((*b >> shift) << 6);
                int32_t high = *b;
                *a = (mask & *a) + (((value - value % 45) / 45) << shift);
                *b = ((value % 45) << shift) + (mask & high);
            }
        }
    }
}

// VERIFY: 5c2d5821 auto
// OFFSET: 0x00896950
void SPIRIT_IP_MR_V3_UnpackFrameParameters(SPIRIT_IPMR_FRAME* frame, SPIRIT_IPMR_STREAM* stream) {
    if (frame->unk_02AC) {
        SPIRIT_IP_MR_V3_NAME_152(frame, stream);
        SPIRIT_IP_MR_V3_NAME_155(frame, stream, static_cast<int16_t>(frame->m_lost));

        if (!frame->m_lost) {
            SPIRIT_IP_MR_V3_NAME_38(frame, 1);
        }
    }
}

// VERIFY: 5676890b manual
// OFFSET: 0x00896990
int32_t SPIRIT_IP_MR_V3_Reconfigure(SPIRIT_IPMR_DECODER* decoder, int32_t rateIn, uint32_t mode) {
    if (decoder->unk_0004 == SPIRIT_IP_MR_V3_NAME_66(rateIn) && decoder->unk_0010 == static_cast<int32_t>(mode)) {
        return 0;
    }

    return SPIRIT_IP_MR_V3_NAME_194(decoder, decoder->m_tables, rateIn, SPIRIT_IP_MR_V3_NAME_65(decoder->unk_000C), mode);
}

// VERIFY: 9e292457 auto
// OFFSET: 0x008969E0
void SPIRIT_IP_MR_V3_SaveFrameState(const SPIRIT_IPMR_FRAME* frame, SPIRIT_IPMR_DECODER* decoder) {
    decoder->unk_0014 = frame->m_rateIndex;
    decoder->unk_0018 = frame->unk_0292;
    decoder->unk_001A = frame->unk_0296;

    switch (frame->unk_0288) {
        case 0:
        case 3:
            decoder->unk_001C = 0;
            break;

        case 1:
        case 2:
            decoder->unk_001C = 1;
            break;
    }
}

// VERIFY: f07a19d6 manual
// OFFSET: 0x00896A40
void SPIRIT_IP_MR_V3_RestoreFrameState(const SPIRIT_IPMR_DECODER* decoder, SPIRIT_IPMR_FRAME* frame) {
    frame->unk_0288 = decoder->unk_001C;
    frame->m_rateIndex = decoder->unk_0014;
    SPIRIT_IP_MR_V3_NAME_309(decoder->unk_0014, frame);
    SPIRIT_IP_MR_V3_NAME_334(frame->m_voiced, sizeof(frame->m_voiced));

    for (int16_t i = 0; i < frame->m_frameCount; i++) {
        frame->unk_942C[i] = 0;
        frame->unk_9430[i][0] = 0;
    }
}

}

extern "C" {

// VERIFY: b01f7f01 manual
// OFFSET: 0x00899830
void SPIRIT_IP_MR_V3_PutBits(int32_t value, SPIRIT_IPMR_STREAM* stream, int16_t count, int16_t skip) {
    if (skip) {
        stream->m_bits += count;
        return;
    }

    uint8_t* data = const_cast<uint8_t*>(stream->m_data);
    int16_t index = static_cast<int16_t>(stream->m_bits) >> 3;
    int32_t shift = static_cast<int32_t>(stream->m_bits) % 8;
    int16_t remaining = count;
    int16_t bits = 8 - shift < count ? static_cast<int16_t>(8 - shift) : count;

    while (true) {
        remaining -= bits;
        data[index] |= static_cast<uint8_t>(((1 << bits) - 1) & value) << shift;
        stream->m_bits += bits;

        if (remaining <= 0) {
            break;
        }

        index++;
        value >>= bits;
        bits = remaining > 8 ? 8 : remaining;
        shift = 0;
    }
}

// VERIFY: bceb97dd manual
// OFFSET: 0x00899A10
void SPIRIT_IP_MR_V3_WriteFrameHeader(const SPIRIT_IPMR_FRAME* frame, SPIRIT_IPMR_STREAM* stream, int16_t* counter, int16_t skip) {
    uint32_t start = stream->m_bits;

    if (frame->unk_02A8) {
        SPIRIT_IP_MR_V3_PutBitsClear(frame->unk_0288, stream, 2, skip);
    }

    if (frame->m_frameType) {
        SPIRIT_IP_MR_V3_PutBitsClear(frame->unk_0294 ? 1 : 0, stream, 1, skip);
    }

    *counter += static_cast<int16_t>(stream->m_bits - start);
}

// VERIFY: 41ba366f manual
// OFFSET: 0x00899C30
void SPIRIT_IP_MR_V3_WriteFrameFlags(const SPIRIT_IPMR_FRAME* frame, SPIRIT_IPMR_STREAM* stream, int16_t skip) {
    const uint8_t* widths = frame->m_lsfInterpolation >= 0 || frame->m_frameType == 3 ? s_ipmrTableB23754 : s_ipmrTableB23768;

    for (int32_t i = 0; i < 4; i++) {
        SPIRIT_IP_MR_V3_PutBits(frame->m_lsfIndices[i], stream, widths[i], skip);
    }
}

// VERIFY: e698e41e manual
// OFFSET: 0x00899CD0
void SPIRIT_IP_MR_V3_NAME_31(SPIRIT_IPMR_FRAME* frame, int16_t start) {
    for (int16_t t = start; t < frame->m_trackCount; t++) {
        int16_t shift = s_ipmrTableB235D8[t] - 6;
        int32_t mask = static_cast<int32_t>(s_ipmrTableB23628[shift]);
        int32_t low = static_cast<int32_t>(s_ipmrTableB23628[6]);

        if (t == 2 || t == 5) {
            int32_t* c0 = &frame->m_tracks[0][t].m_positionCode;
            int32_t* c1 = &frame->m_tracks[1][t].m_positionCode;
            int32_t* c2 = &frame->m_tracks[2][t].m_positionCode;
            int32_t* c3 = &frame->m_tracks[3][t].m_positionCode;
            int32_t value = (*c3 >> shift) + 38 * ((*c2 >> shift) + 38 * ((*c1 >> shift) + 38 * (*c0 >> shift)));
            *c0 = ((value & low) << shift) + (mask & *c0);
            value >>= 6;
            *c1 = ((value & low) << shift) + (mask & *c1);
            value >>= 6;
            *c2 = (mask & *c2) + ((value & low) << shift);
            *c3 = ((low & (value >> 6)) << shift) + (mask & *c3);
        } else {
            for (int32_t pair = 0; pair < 2; pair++) {
                int32_t* a = &frame->m_tracks[pair * 2][t].m_positionCode;
                int32_t* b = &frame->m_tracks[pair * 2 + 1][t].m_positionCode;
                int32_t high = *b;
                int32_t value = (high >> shift) + 45 * (*a >> shift);
                *a = ((low & value) << shift) + (mask & *a);
                *b = ((value >> 6) << shift) + (mask & high);
            }
        }
    }
}

// VERIFY: c29a08c9 manual
// OFFSET: 0x0089A2C0
int16_t SPIRIT_IP_MR_V3_NAME_107(SPIRIT_IPMR_FRAME* frame, SPIRIT_IPMR_STREAM* stream, int16_t* sizes, int16_t* counters, int16_t skip) {
    if (frame->m_frameType == 4) {
        for (int32_t i = 0; i < 7; i++) {
            sizes[i] = 0;
        }

        return 0;
    }

    uint32_t start = stream->m_bits;
    uint8_t buffer[44];
    SPIRIT_IPMR_STREAM streams[7];
    streams[0].m_data = buffer;
    streams[0].m_bits = 0;
    streams[0].m_size = 43;
    int16_t primary;
    SPIRIT_IP_MR_V3_NAME_67(frame, sizes, &primary);

    for (int32_t i = 0; i < 6; i++) {
        streams[i + 1].m_data = buffer;
        streams[i + 1].m_bits = streams[i].m_bits + sizes[i];
        streams[i + 1].m_size = 43;
    }

    SPIRIT_IP_MR_V3_NAME_334(buffer, 43);
    int16_t secondary = primary == 0;

    if (static_cast<uint32_t>(frame->m_frameType) <= 1) {
        for (int32_t i = 0; i < 4; i++) {
            SPIRIT_IP_MR_V3_PutBits(frame->m_voiced[i], &streams[secondary], 1, skip);
            SPIRIT_IP_MR_V3_PutBits(frame->m_strongPitch[i], &streams[secondary], 1, skip);
        }
    }

    if (frame->m_frameType != 3) {
        SPIRIT_IP_MR_V3_PutBits((frame->m_lsfInterpolation + 1) % 4, &streams[secondary], 2, skip);
    }

    SPIRIT_IP_MR_V3_WriteFrameFlags(frame, &streams[SPIRIT_IP_MR_V3_NAME_68(0, frame, 0)], skip);

    if (frame->m_frameType == 3) {
        SPIRIT_IP_MR_V3_PutBits(frame->unk_9418, &streams[0], 5, skip);
        int16_t bits = static_cast<int16_t>(streams[0].m_bits);
        sizes[0] = 0;
        sizes[1] = bits;
        SPIRIT_IP_MR_V3_CopyBits(stream, buffer, 0, bits);
        *counters += static_cast<int16_t>(stream->m_bits - start);
        return static_cast<int16_t>(stream->m_bits - start);
    }

    int16_t toggle = 0;
    const int16_t* previous = &frame->m_lsfInterpolation;

    for (int16_t i = 0; i < 4; i++) {
        int16_t next = 1 - toggle;

        if (frame->m_voiced[i]) {
            int16_t bits = next ? 8 : static_cast<int16_t>(2 * (previous[i] == 0) + 6);
            SPIRIT_IP_MR_V3_PutBits(frame->m_subframes[i].m_lagIndex, &streams[SPIRIT_IP_MR_V3_NAME_68(1, frame, i)], bits, skip);
            SPIRIT_IP_MR_V3_PutBits(frame->m_subframes[i].m_gainIndex, &streams[SPIRIT_IP_MR_V3_NAME_68(2, frame, i)], 4, skip);
        }

        toggle = next;
    }

    for (int16_t i = 0; i < 4; i++) {
        SPIRIT_IPMR_STREAM* target = &streams[SPIRIT_IP_MR_V3_NAME_68(3, frame, i)];
        const SPIRIT_IPMR_TRACK* track = &frame->m_tracks[i][0];

        if (frame->m_strongPitch[i]) {
            SPIRIT_IP_MR_V3_PutBits(track->m_positionCode, target, 17, skip);
            SPIRIT_IP_MR_V3_PutBits(track->m_gainIndex, target, 5, skip);
            SPIRIT_IP_MR_V3_PutBits(track->m_signs, target, 4, skip);
        } else {
            SPIRIT_IP_MR_V3_PutBits(track->m_positionCode, target, s_ipmrTableB235D8[0], skip);
            SPIRIT_IP_MR_V3_PutBits(track->m_gainIndex, target, s_ipmrTableB235E4[0], skip);
            SPIRIT_IP_MR_V3_PutBits(track->m_signs, target, s_ipmrTableB235F0[0], skip);
        }
    }

    if (skip) {
        stream->m_bits += static_cast<int16_t>(streams[6].m_bits);
    } else {
        SPIRIT_IP_MR_V3_CopyBits(stream, buffer, 0, static_cast<int16_t>(streams[6].m_bits));
    }

    *counters += static_cast<int16_t>(stream->m_bits - start);

    for (int16_t t = 1; t < frame->m_trackCount; t++) {
        uint32_t before = stream->m_bits;

        for (int32_t i = 0; i < 4; i++) {
            const SPIRIT_IPMR_TRACK* track = &frame->m_tracks[i][t];
            SPIRIT_IP_MR_V3_PutBitsClear(track->m_positionCode, stream, static_cast<int16_t>(s_ipmrTableB235D8[t] - s_ipmrTableB235FC[t][i]), skip);
            SPIRIT_IP_MR_V3_PutBitsClear(track->m_gainIndex, stream, s_ipmrTableB235E4[t], skip);
            SPIRIT_IP_MR_V3_PutBitsClear(track->m_signs, stream, s_ipmrTableB235F0[t], skip);
        }

        counters[t] += static_cast<int16_t>(stream->m_bits - before);
    }

    return static_cast<int16_t>(stream->m_bits - start);
}

}
