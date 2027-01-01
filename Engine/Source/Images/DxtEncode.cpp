#include "Engine/Source/Images/DxtEncode.h"
#include "Engine/Source/Tempest/cmath.h"
#include <cfloat>
#include <cmath>
#include <cstring>

// Port addition; see DxtEncode.h.

static const uint32_t BLOCK_PIXELS = 16;
static const uint32_t REFINE_PASSES = 4;

struct ColorBlock {
    float color[BLOCK_PIXELS][3]; // r, g, b, 0 to 255
    bool used[BLOCK_PIXELS]; // not transparent
};

struct ColorChoice {
    uint16_t endpoints[2];
    uint8_t indices[BLOCK_PIXELS];
    float error;
};

static uint32_t Quantize(float value, uint32_t max) {
    const float scaled = value * static_cast<float>(max) / 255.0f + 0.5f;
    return scaled <= 0.0f ? 0 : scaled >= static_cast<float>(max) ? max : static_cast<uint32_t>(scaled);
}

static uint16_t Pack565(const float* color) {
    return static_cast<uint16_t>((Quantize(color[0], 31) << 11) | (Quantize(color[1], 63) << 5) | Quantize(color[2], 31));
}

static void Unpack565(uint16_t packed, float* color) {
    const uint32_t r = packed >> 11;
    const uint32_t g = (packed >> 5) & 0x3F;
    const uint32_t b = packed & 0x1F;
    color[0] = static_cast<float>((r << 3) | (r >> 2));
    color[1] = static_cast<float>((g << 2) | (g >> 4));
    color[2] = static_cast<float>((b << 3) | (b >> 2));
}

// The nearest of the block's colors for each pixel. The first endpoint is the larger one for four colors, and is not
// for three and transparent.
static void ChooseIndices(const ColorBlock& block, uint16_t first, uint16_t second, bool threeColors, ColorChoice& choice) {
    if (threeColors ? first > second : first < second) {
        const uint16_t swap = first;
        first = second;
        second = swap;
    }

    float palette[4][3];
    Unpack565(first, palette[0]);
    Unpack565(second, palette[1]);
    // Equal endpoints read as three colors, which here are all the same one.
    const uint32_t colors = threeColors || first == second ? 3 : 4;

    for (uint32_t c = 0; c < 3; c++) {
        if (colors == 3) {
            palette[2][c] = (palette[0][c] + palette[1][c]) / 2.0f;
        } else {
            palette[2][c] = (2.0f * palette[0][c] + palette[1][c]) / 3.0f;
            palette[3][c] = (palette[0][c] + 2.0f * palette[1][c]) / 3.0f;
        }
    }

    choice.endpoints[0] = first;
    choice.endpoints[1] = second;
    choice.error = 0.0f;

    for (uint32_t i = 0; i < BLOCK_PIXELS; i++) {
        choice.indices[i] = 3;

        if (!block.used[i]) {
            continue;
        }

        float best = FLT_MAX;

        for (uint32_t j = 0; j < colors; j++) {
            float distance = 0.0f;

            for (uint32_t c = 0; c < 3; c++) {
                const float difference = block.color[i][c] - palette[j][c];
                distance += difference * difference;
            }

            if (distance < best) {
                best = distance;
                choice.indices[i] = static_cast<uint8_t>(j);
            }
        }

        choice.error += best;
    }
}

// The endpoints that fit the pixels best with the indices they have (least squares).
static bool FitEndpoints(const ColorBlock& block, const ColorChoice& choice, bool threeColors, float* first, float* second) {
    static const float s_weights[2][4] = { { 1.0f, 0.0f, 2.0f / 3.0f, 1.0f / 3.0f }, { 1.0f, 0.0f, 0.5f, 0.0f } };
    float aa = 0.0f;
    float ab = 0.0f;
    float bb = 0.0f;
    float ax[3] = {};
    float bx[3] = {};

    for (uint32_t i = 0; i < BLOCK_PIXELS; i++) {
        if (!block.used[i]) {
            continue;
        }

        const float a = s_weights[threeColors][choice.indices[i]];
        const float b = 1.0f - a;
        aa += a * a;
        ab += a * b;
        bb += b * b;

        for (uint32_t c = 0; c < 3; c++) {
            ax[c] += a * block.color[i][c];
            bx[c] += b * block.color[i][c];
        }
    }

    const float determinant = aa * bb - ab * ab;

    if (CMath::fequalz_(determinant, 0.0f, 1e-4f)) {
        return false;
    }

    for (uint32_t c = 0; c < 3; c++) {
        first[c] = (ax[c] * bb - bx[c] * ab) / determinant;
        second[c] = (bx[c] * aa - ax[c] * ab) / determinant;
    }

    return true;
}

// The two endpoints whose blend by a third (or a half) is nearest to a value: a flat block is not limited to the 565
// colors.
static void FitValue(float value, uint32_t max, bool threeColors, uint32_t& first, uint32_t& second) {
    float best = FLT_MAX;
    const uint32_t low = Quantize(value, max);

    for (uint32_t a = low > 2 ? low - 2 : 0; a <= low + 2 && a <= max; a++) {
        for (uint32_t b = low > 2 ? low - 2 : 0; b <= low + 2 && b <= max; b++) {
            const float expandedA = static_cast<float>(max == 31 ? (a << 3) | (a >> 2) : (a << 2) | (a >> 4));
            const float expandedB = static_cast<float>(max == 31 ? (b << 3) | (b >> 2) : (b << 2) | (b >> 4));
            const float blend = threeColors ? (expandedA + expandedB) / 2.0f : (2.0f * expandedA + expandedB) / 3.0f;
            // Close endpoints when it is all the same: hardware does not blend far ones alike.
            const float error = fabsf(blend - value) + 0.01f * fabsf(expandedA - expandedB);

            if (error < best) {
                best = error;
                first = a;
                second = b;
            }
        }
    }
}

static void EncodeColor(const ColorBlock& block, bool threeColors, uint8_t* out) {
    float mean[3] = {};
    uint32_t count = 0;

    for (uint32_t i = 0; i < BLOCK_PIXELS; i++) {
        if (block.used[i]) {
            count++;

            for (uint32_t c = 0; c < 3; c++) {
                mean[c] += block.color[i][c];
            }
        }
    }

    ColorChoice best;
    best.error = FLT_MAX;

    if (!count) {
        memset(&best, 0, sizeof(best));
        memset(best.indices, 3, sizeof(best.indices));
        threeColors = true;
    } else {
        float covariance[3][3] = {};

        for (uint32_t c = 0; c < 3; c++) {
            mean[c] /= static_cast<float>(count);
        }

        for (uint32_t i = 0; i < BLOCK_PIXELS; i++) {
            for (uint32_t c = 0; block.used[i] && c < 9; c++) {
                covariance[c / 3][c % 3] += (block.color[i][c / 3] - mean[c / 3]) * (block.color[i][c % 3] - mean[c % 3]);
            }
        }

        // The direction the colors spread in: the covariance's largest eigenvector, by the power method.
        uint32_t widest = covariance[1][1] > covariance[0][0] ? 1 : 0;
        widest = covariance[2][2] > covariance[widest][widest] ? 2 : widest;
        float axis[3] = { covariance[widest][0], covariance[widest][1], covariance[widest][2] };

        for (uint32_t pass = 0; pass < 8; pass++) {
            float next[3];
            float length = 0.0f;

            for (uint32_t c = 0; c < 3; c++) {
                next[c] = covariance[c][0] * axis[0] + covariance[c][1] * axis[1] + covariance[c][2] * axis[2];
                length = fabsf(next[c]) > length ? fabsf(next[c]) : length;
            }

            if (length < 1e-6f) {
                break;
            }

            for (uint32_t c = 0; c < 3; c++) {
                axis[c] = next[c] / length;
            }
        }

        const float squared = axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2];
        float low = 0.0f;
        float high = 0.0f;

        for (uint32_t i = 0; squared > 0.0f && i < BLOCK_PIXELS; i++) {
            if (block.used[i]) {
                const float along = ((block.color[i][0] - mean[0]) * axis[0] + (block.color[i][1] - mean[1]) * axis[1] + (block.color[i][2] - mean[2]) * axis[2]) / squared;
                low = along < low ? along : low;
                high = along > high ? along : high;
            }
        }

        float first[3];
        float second[3];

        for (uint32_t c = 0; c < 3; c++) {
            first[c] = mean[c] + high * axis[c];
            second[c] = mean[c] + low * axis[c];
        }

        for (uint32_t pass = 0; pass < REFINE_PASSES; pass++) {
            ColorChoice choice;
            ChooseIndices(block, Pack565(first), Pack565(second), threeColors, choice);

            if (choice.error >= best.error) {
                break;
            }

            best = choice;

            if (!FitEndpoints(block, best, threeColors || best.endpoints[0] == best.endpoints[1], first, second)) {
                break;
            }
        }

        uint32_t r[2];
        uint32_t g[2];
        uint32_t b[2];
        FitValue(mean[0], 31, threeColors, r[0], r[1]);
        FitValue(mean[1], 63, threeColors, g[0], g[1]);
        FitValue(mean[2], 31, threeColors, b[0], b[1]);
        ColorChoice flat;
        ChooseIndices(block, static_cast<uint16_t>((r[0] << 11) | (g[0] << 5) | b[0]), static_cast<uint16_t>((r[1] << 11) | (g[1] << 5) | b[1]), threeColors, flat);

        if (flat.error < best.error) {
            best = flat;
        }
    }

    uint32_t indices = 0;

    for (uint32_t i = 0; i < BLOCK_PIXELS; i++) {
        indices |= static_cast<uint32_t>(best.indices[i]) << (2 * i);
    }

    memcpy(out, best.endpoints, sizeof(best.endpoints));
    memcpy(out + sizeof(best.endpoints), &indices, sizeof(indices));
}

static void EncodeAlpha3(const uint8_t* alpha, uint8_t* out) {
    for (uint32_t i = 0; i < BLOCK_PIXELS; i += 2) {
        out[i / 2] = static_cast<uint8_t>(((alpha[i] * 15 + 127) / 255) | (((alpha[i + 1] * 15 + 127) / 255) << 4));
    }
}

static uint32_t TryAlpha5(const uint8_t* alpha, uint32_t first, uint32_t second, uint8_t* out) {
    int32_t levels[8] = { static_cast<int32_t>(first), static_cast<int32_t>(second) };

    if (first > second) {
        for (int32_t i = 1; i < 7; i++) {
            levels[i + 1] = ((7 - i) * levels[0] + i * levels[1]) / 7;
        }
    } else {
        for (int32_t i = 1; i < 5; i++) {
            levels[i + 1] = ((5 - i) * levels[0] + i * levels[1]) / 5;
        }

        levels[6] = 0;
        levels[7] = 255;
    }

    uint64_t indices = 0;
    uint32_t error = 0;

    for (uint32_t i = 0; i < BLOCK_PIXELS; i++) {
        uint32_t best = UINT32_MAX;
        uint64_t index = 0;

        for (uint32_t j = 0; j < 8; j++) {
            const int32_t difference = alpha[i] - levels[j];
            const uint32_t distance = static_cast<uint32_t>(difference * difference);

            if (distance < best) {
                best = distance;
                index = j;
            }
        }

        error += best;
        indices |= index << (3 * i);
    }

    out[0] = static_cast<uint8_t>(first);
    out[1] = static_cast<uint8_t>(second);
    memcpy(out + 2, &indices, 6);
    return error;
}

static void EncodeAlpha5(const uint8_t* alpha, uint8_t* out) {
    uint32_t low = 255;
    uint32_t high = 0;
    uint32_t innerLow = 255; // without the 0 and 255 that the second mode has of its own
    uint32_t innerHigh = 0;

    for (uint32_t i = 0; i < BLOCK_PIXELS; i++) {
        low = alpha[i] < low ? alpha[i] : low;
        high = alpha[i] > high ? alpha[i] : high;

        if (alpha[i] != 0 && alpha[i] != 255) {
            innerLow = alpha[i] < innerLow ? alpha[i] : innerLow;
            innerHigh = alpha[i] > innerHigh ? alpha[i] : innerHigh;
        }
    }

    if (innerLow > innerHigh) {
        innerLow = low;
        innerHigh = high;
    }

    uint8_t other[8];
    const uint32_t error = TryAlpha5(alpha, high, low, out);

    if (error && TryAlpha5(alpha, innerLow, innerHigh, other) < error) {
        memcpy(out, other, sizeof(other));
    }
}

void DxtEncode(PIXEL_FORMAT format, const C4Pixel* source, uint32_t width, uint32_t height, bool alpha1, uint8_t* out) {
    for (uint32_t y = 0; y < height; y += 4) {
        for (uint32_t x = 0; x < width; x += 4) {
            ColorBlock block;
            uint8_t alpha[BLOCK_PIXELS];
            bool transparent = false;

            for (uint32_t i = 0; i < BLOCK_PIXELS; i++) {
                // The levels under 4x4 repeat their pixels.
                const C4Pixel& pixel = source[((y + i / 4) % height) * width + (x + i % 4) % width];
                block.color[i][0] = pixel.r;
                block.color[i][1] = pixel.g;
                block.color[i][2] = pixel.b;
                block.used[i] = format != PIXEL_DXT1 || !alpha1 || pixel.a >= 128;
                transparent = transparent || !block.used[i];
                alpha[i] = pixel.a;
            }

            if (format == PIXEL_DXT3) {
                EncodeAlpha3(alpha, out);
                out += 8;
            } else if (format == PIXEL_DXT5) {
                EncodeAlpha5(alpha, out);
                out += 8;
            }

            EncodeColor(block, transparent, out);
            out += 8;
        }
    }
}
