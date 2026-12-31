#include <cfloat>
#include <cmath>
#include <cstdint>
#include "Engine/Source/ComSat/SPIRIT/ipmr.h"

extern "C" {

// STATIC: 0x00B23744
const int32_t s_ipmrTableB23744[4] = {
    128, 128, 128, 64,
};

// STATIC: 0x00B23758
const int32_t s_ipmrTableB23758[3] = {
    128, 128, 64,
};

// VERIFY: 0a95eb16 manual
// OFFSET: 0x0089C6F0
int32_t SPIRIT_IP_MR_V3_NAME_121(float* lsp, const float* lpc, int32_t* indices, const float* previous, const SPIRIT_IPMR_TABLES* tables) {
    float lsf[10];
    float weights[10];
    float quantized[10];
    float previousLsf[10];
    SPIRIT_IP_MR_V3_NAME_216(lsp, lsf);

    if (previous) {
        SPIRIT_IP_MR_V3_NAME_216(previous, previousLsf);
    }

    SPIRIT_IP_MR_V3_NAME_330(weights, lsf, lpc);

    if (previous) {
        float first[10];
        float second[10];
        int32_t firstIndices[3];
        int32_t secondIndices[3];
        SPIRIT_IP_MR_V3_NAME_331(tables->m_predictiveCodebook1, lsf, tables->m_predictiveLsfMean, tables->m_lsfPredictor1, previousLsf, s_ipmrTableB23758, weights, first, firstIndices, 3);
        SPIRIT_IP_MR_V3_NAME_331(tables->m_predictiveCodebook0, lsf, tables->m_predictiveLsfMean, tables->m_lsfPredictor0, previousLsf, s_ipmrTableB23758, weights, second, secondIndices, 3);

        float secondError = 0.0f;
        float firstError = 0.0f;

        for (int32_t i = 0; i < 10; i++) {
            float diff = lsf[i] - second[i];
            secondError = diff * diff * weights[i] + secondError;
        }

        for (int32_t i = 0; i < 10; i++) {
            float diff = lsf[i] - first[i];
            firstError = diff * diff * weights[i] + firstError;
        }

        if (firstError <= secondError) {
            SPIRIT_IP_MR_V3_NAME_190(quantized, first);
            indices[0] = firstIndices[0];
            indices[1] = firstIndices[1];
            indices[2] = firstIndices[2];
            indices[3] = 1;
        } else {
            SPIRIT_IP_MR_V3_NAME_190(quantized, second);
            indices[0] = secondIndices[0];
            indices[1] = secondIndices[1];
            indices[2] = secondIndices[2];
            indices[3] = 0;
        }
    } else {
        SPIRIT_IP_MR_V3_NAME_331(tables->m_lsfCodebook, lsf, tables->m_lsfMean, nullptr, nullptr, s_ipmrTableB23744, weights, quantized, indices, 4);
    }

    int32_t result = SPIRIT_IP_MR_V3_SortLsf(quantized);

    for (int32_t i = 0; i < 10; i++) {
        lsp[i] = static_cast<float>(cos(quantized[i] * static_cast<double>(3.1415927f)));
    }

    return result;
}

// VERIFY: 19f6be2b manual
// OFFSET: 0x0089CB70
void SPIRIT_IP_MR_V3_NAME_78(SPIRIT_IPMR_ENC_UNK0D20* state, const SPIRIT_IPMR_TABLES* tables, float* lpc, float* weighted, SPIRIT_IPMR_FRAME* frame) {
    float analysis[4][10];
    float lsp[4][10];
    float weights[4][10];
    float current[10];
    const float* signal = state->m_speechBuffer;

    for (int32_t sf = 0; sf < 4; sf++) {
        SPIRIT_IP_MR_V3_ComputeLpc(analysis[sf], signal, tables);

        if (SPIRIT_IP_MR_V3_LpcToLsp(analysis[sf], lsp[sf], tables->m_chebyshevGrid)) {
            SPIRIT_IP_MR_V3_NAME_190(state->m_previousUnquantizedLsp, lsp[sf]);
        } else {
            SPIRIT_IP_MR_V3_NAME_190(lsp[sf], state->m_previousUnquantizedLsp);
        }

        signal += 40;
    }

    SPIRIT_IP_MR_V3_NAME_190(current, lsp[3]);

    if (frame->m_frameType != 0 && frame->m_frameType != 1) {
        SPIRIT_IP_MR_V3_NAME_189(lpc, analysis[0], 40);
        SPIRIT_IP_MR_V3_NAME_190(state->m_previousInterpolationLsp, current);
        return;
    }

    if (frame->unk_0290) {
        SPIRIT_IP_MR_V3_NAME_391(weighted, analysis[0], tables->unk_B760, tables->unk_B790);
    } else {
        SPIRIT_IP_MR_V3_NAME_391(weighted, analysis[0], tables->unk_AE80[frame->m_trackCount - 1], tables->unk_B090[frame->m_trackCount - 1]);
    }

    SPIRIT_IP_MR_V3_FilterSubframes(state->m_weightedSpeech, weighted, state->m_speech, state->m_weightedFilterMemory);

    for (int32_t sf = 0; sf < 4; sf++) {
        SPIRIT_IP_MR_V3_NAME_330(weights[sf], lsp[sf], analysis[sf]);
    }

    float change = SPIRIT_IP_MR_V3_SquaredDistance10(state->m_referenceLsp, lsp[3]);

    for (int32_t sf = 0; sf < 3; sf++) {
        float distance = SPIRIT_IP_MR_V3_SquaredDistance10(state->m_referenceLsp, lsp[sf]);

        if (distance > change) {
            change = distance;
        }
    }

    if (state->m_stationaryThreshold > change && state->m_stationaryCount < 30 && state->m_previousFrameType != 3 && state->m_previousFrameType != 4) {
        state->m_stationaryCount++;

        if (state->m_stationaryCount > 100) {
            state->m_stationaryCount = 100;
        }

        frame->m_lsfInterpolation = -1;
        SPIRIT_IP_MR_V3_NAME_121(current, analysis[3], frame->m_lsfIndices, state->m_previousQuantizedLsp, tables);
        SPIRIT_IP_MR_V3_NAME_205(state->m_previousInterpolationLsp, current, 3, lpc);
        SPIRIT_IP_MR_V3_NAME_190(state->m_previousInterpolationLsp, current);
        return;
    }

    SPIRIT_IP_MR_V3_NAME_190(state->m_referenceLsp, current);
    int32_t stable = state->m_stationaryCount;

    if (stable >= 15) {
        state->m_stationaryThreshold = state->m_stationaryThreshold - 0.006f;

        if (0.04f > state->m_stationaryThreshold) {
            state->m_stationaryThreshold = 0.04f;
        }
    }

    if (stable <= 3) {
        state->m_stationaryThreshold = 0.006f + state->m_stationaryThreshold;

        if (0.08f < state->m_stationaryThreshold) {
            state->m_stationaryThreshold = 0.08f;
        }
    }

    state->m_stationaryCount = 0;
    float lsf[10];
    float lsfWeights[10];
    float quantized[10];
    SPIRIT_IP_MR_V3_NAME_216(current, lsf);
    SPIRIT_IP_MR_V3_NAME_330(lsfWeights, lsf, analysis[3]);
    SPIRIT_IP_MR_V3_NAME_331(tables->m_lsfCodebook, lsf, tables->m_lsfMean, nullptr, nullptr, s_ipmrTableB23744, lsfWeights, quantized, frame->m_lsfIndices, 4);
    SPIRIT_IP_MR_V3_SortLsf(quantized);

    for (int32_t i = 0; i < 10; i++) {
        current[i] = static_cast<float>(cos(quantized[i] * static_cast<double>(3.1415927f)));
    }

    SPIRIT_IP_MR_V3_NAME_190(state->m_previousQuantizedLsp, current);
    float best = FLT_MAX;
    frame->m_lsfInterpolation = 0;
    float diff[10];

    for (int32_t i = 0; i < 10; i++) {
        diff[i] = current[i] - lsp[3][i];
    }

    for (int16_t row = 0; row < 3; row++) {
        float error = 0.0f;

        for (int32_t sf = 0; sf < 3; sf++) {
            float weight = s_ipmrTableA58F70[row][sf];

            for (int32_t i = 0; i < 10; i++) {
                float e = current[i] * weight + state->m_previousInterpolationLsp[i] * (1.0f - weight) - lsp[sf][i];
                error = e * e * weights[sf][i] + error;
            }
        }

        for (int32_t i = 0; i < 10; i++) {
            error = diff[i] * diff[i] * weights[3][i] + error;
        }

        if (error < best) {
            best = error;
            frame->m_lsfInterpolation = row;
        }
    }

    SPIRIT_IP_MR_V3_NAME_205(state->m_previousInterpolationLsp, current, frame->m_lsfInterpolation, lpc);
    SPIRIT_IP_MR_V3_NAME_190(state->m_previousInterpolationLsp, current);
}

}
