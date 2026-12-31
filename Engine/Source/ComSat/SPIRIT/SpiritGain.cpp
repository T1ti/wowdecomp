#include <cstdint>
#include "Engine/Source/ComSat/SPIRIT/ipmr.h"

extern "C" {

// STATIC: 0x00B23358
const float s_ipmrTableB23358[7] = {
    1.0f, 0.98f, 0.98f, 0.8f, 0.3f, 0.2f, 0.2f,
};

// STATIC: 0x00B23374
const float s_ipmrTableB23374[7] = {
    1.0f, 0.98f, 0.98f, 0.98f, 0.98f, 0.9f, 0.6f,
};

// VERIFY: a979f7df manual
// OFFSET: 0x008975A0
float GetMedian(const float* values) {
    float sorted[5];
    int16_t order[5];
    SPIRIT_IP_MR_V3_NAME_189(sorted, values, 5);
    int32_t index = 0;

    for (int32_t i = 0; i < 5; i++) {
        float best = -1.0e10f;

        if (sorted[0] >= best) {
            best = sorted[0];
            index = 0;
        }

        if (best <= sorted[1]) {
            best = sorted[1];
            index = 1;
        }

        if (best <= sorted[2]) {
            best = sorted[2];
            index = 2;
        }

        if (best <= sorted[3]) {
            best = sorted[3];
            index = 3;
        }

        if (best <= sorted[4]) {
            index = 4;
        }

        order[i] = static_cast<int16_t>(index);
        sorted[index] = -1.0e10f;
    }

    return values[order[2]];
}

// VERIFY: a7dc208a auto
// OFFSET: 0x00897690
float SPIRIT_IP_MR_V3_NAME_113(const SPIRIT_IPMR_UNK114* state) {
    float gain = GetMedian(state->m_pitchGainHistory);

    if (state->m_lastPitchGain < gain) {
        gain = state->m_lastPitchGain;
    }

    return s_ipmrTableB23358[state->m_lossState] * gain;
}

// VERIFY: cd331a0f manual
// OFFSET: 0x008976E0
void SPIRIT_IP_MR_V3_NAME_63(SPIRIT_IPMR_UNK114* state, SPIRIT_IPMR_SUBFRAME* subframe, SPIRIT_IPMR_TRACK* track) {
    if (subframe) {
        if (state->m_lastLag < 143) {
            state->m_lastLag++;
        }

        subframe->m_lag = state->m_lastLag;
        subframe->m_fraction = 0;
        float gain = GetMedian(state->m_pitchGainHistory);

        if (state->m_lastPitchGain < gain) {
            gain = state->m_lastPitchGain;
        }

        subframe->m_gain = s_ipmrTableB23358[state->m_lossState] * gain;
    }

    if (track) {
        float gain = GetMedian(state->m_codeGainHistory);

        if (state->m_lastCodeGain < gain) {
            gain = state->m_lastCodeGain;
        }

        gain = s_ipmrTableB23374[state->m_lossState] * gain;

        if (gain < 25.0) {
            gain = 25.0f;
        }

        track->m_pulseCount = 5;
        int32_t negative = 1;

        for (int32_t i = 0; i < track->m_pulseCount; i++) {
            state->m_seed = 214013 * state->m_seed + 2531011;
            negative = !negative;
            track->m_positions[i] = static_cast<int16_t>(39 * ((state->m_seed >> 16) & 0x7FFF) / 32767);
            track->m_amplitudes[i] = negative ? -gain : gain;
        }
    }
}

// VERIFY: 0232776c auto
// OFFSET: 0x00897840
void SPIRIT_IP_MR_V3_UpdateGainHistory(int16_t lost, SPIRIT_IPMR_UNK114* state, const SPIRIT_IPMR_SUBFRAME* subframe) {
    if (!subframe) {
        return;
    }

    state->m_lastLag = subframe->m_lag;

    if (!lost) {
        state->m_lastPitchGain = subframe->m_gain;
    }

    state->m_pitchGainHistory[0] = state->m_pitchGainHistory[1];
    state->m_pitchGainHistory[1] = state->m_pitchGainHistory[2];
    state->m_pitchGainHistory[2] = state->m_pitchGainHistory[3];
    state->m_pitchGainHistory[3] = state->m_pitchGainHistory[4];
    state->m_pitchGainHistory[4] = subframe->m_gain;

    if (state->m_lastPitchGain > 1.0f) {
        state->m_lastPitchGain = 1.0f;
        state->m_pitchGainHistory[4] = 1.0f;
    }
}

}
