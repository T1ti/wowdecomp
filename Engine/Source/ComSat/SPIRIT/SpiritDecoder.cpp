#include <cmath>
#include <cstdint>
#include "Engine/Source/ComSat/SPIRIT/ipmr.h"

extern "C" {

// VERIFY: 231b12b6 manual
// OFFSET: 0x008992E0
void SPIRIT_IP_MR_V3_NAME_324(SPIRIT_IPMR_DEC_UNK0020* state, const SPIRIT_IPMR_TABLES* tables, float* out, SPIRIT_IPMR_FRAME* frame, float* lpc, int16_t lost) {
    int16_t count = frame->m_trackCount;

    if (frame->m_frameType == 3 || frame->m_frameType == 4) {
        return;
    }

    SPIRIT_IP_MR_V3_NAME_144(&state->m_concealment, lost);
    int16_t bad = 0;

    if (lost) {
        count = 1;

        if (lost == 1) {
            frame->m_lsfInterpolation = -1;
            bad = 1;
        } else {
            bad = SPIRIT_IP_MR_V3_NAME_68(0, frame, 0) > lost - 2;
        }
    }

    float lsp[10];

    if (frame->m_lsfInterpolation >= 0) {
        SPIRIT_IP_MR_V3_NAME_37(lsp, frame->m_lsfIndices, bad, state->m_concealment.m_lsf, nullptr, tables);
        SPIRIT_IP_MR_V3_NAME_190(state->m_previousQuantizedLsp, lsp);
        SPIRIT_IP_MR_V3_NAME_205(state->m_previousLsp, lsp, frame->m_lsfInterpolation, lpc);
    } else {
        SPIRIT_IP_MR_V3_NAME_37(lsp, frame->m_lsfIndices, bad, state->m_concealment.m_lsf, state->m_previousQuantizedLsp, tables);
        SPIRIT_IP_MR_V3_NAME_205(state->m_previousLsp, lsp, 3, lpc);
    }

    SPIRIT_IP_MR_V3_NAME_190(state->m_previousLsp, lsp);

    if (!lost && !frame->m_voiced[0] && !frame->m_voiced[1] && !frame->m_voiced[2] && !frame->m_voiced[3]) {
        SPIRIT_IP_MR_V3_NAME_332(state->m_excitationBuffer, 194);
    }

    SPIRIT_IPMR_TRACK tracks[11];
    SPIRIT_IPMR_SUBFRAME subframe;
    int16_t previous;
    float fixed[40];
    const float* coeffs = lpc;

    for (int16_t sf = 0; sf < 4; sf++) {
        SPIRIT_IP_MR_V3_NAME_333(state->m_excitation);
        SPIRIT_IP_MR_V3_DecodeSubframeGains(frame, &subframe, &state->m_concealment, &previous, sf, lost);
        frame->m_subframes[sf].m_lag = subframe.m_lag;
        int16_t conceal = 0;

        if (!lost || (lost != 1 && SPIRIT_IP_MR_V3_NAME_68(3, frame, sf) <= lost - 2)) {
            for (int16_t t = 0; t < count; t++) {
                tracks[t].m_pulseCount = s_ipmrTableB235A0[t];
                tracks[t].m_positionCode = frame->m_tracks[sf][t].m_positionCode;
                tracks[t].m_gainIndex = frame->m_tracks[sf][t].m_gainIndex;
                tracks[t].m_signs = frame->m_tracks[sf][t].m_signs;
            }

            tracks[0].m_pulseCount = frame->m_strongPitch[sf] ? 4 : s_ipmrTableB235A0[0];
            SPIRIT_IP_MR_V3_NAME_149(tracks, count, tables);
        } else {
            SPIRIT_IP_MR_V3_NAME_63(&state->m_concealment, nullptr, tracks);
            conceal = 1;
            frame->unk_941C = s_ipmrTableB23374[state->m_concealment.m_lossState];
        }

        SPIRIT_IP_MR_V3_UpdateFixedCodebookEnergy(conceal, &state->m_concealment, tracks, count);

        if (lost == 2) {
            state->m_concealment.m_codebookConcealed = conceal;
        }

        if (frame->m_voiced[sf]) {
            SPIRIT_IP_MR_V3_NAME_34(state->m_excitation, subframe.m_lag, subframe.m_fraction, subframe.m_gain);
        } else {
            subframe.m_gain = 0.0f;
        }

        SPIRIT_IP_MR_V3_NAME_158(&state->unk_0398, subframe.m_gain, fabsf(tracks[0].m_amplitudes[0]));

        if (count > 3) {
            SPIRIT_IP_MR_V3_NAME_35(tracks, 0, count - 1, fixed);
        } else {
            SPIRIT_IP_MR_V3_NAME_109(state->unk_0398.unk_0018, tracks, 0, count - 1, fixed);
        }

        SPIRIT_IP_MR_V3_NAME_179(fixed, state->m_excitation, 40);
        SPIRIT_IP_MR_V3_NAME_42(fixed, fixed, 40);
        SPIRIT_IP_MR_V3_NAME_148(fixed, &out[40 * sf], coeffs, state->m_synthesisMemory, 1);

        for (int16_t i = 0; i < tracks[0].m_pulseCount; i++) {
            state->m_excitation[tracks[0].m_positions[i]] = tracks[0].m_amplitudes[i] + state->m_excitation[tracks[0].m_positions[i]];
        }

        if (!frame->unk_0290 && count > 1) {
            for (int32_t t = 1; t < count; t++) {
                for (int16_t i = 0; i < tracks[t].m_pulseCount; i++) {
                    state->m_excitation[tracks[t].m_positions[i]] = tracks[t].m_amplitudes[i] + state->m_excitation[tracks[t].m_positions[i]];
                }
            }
        }

        SPIRIT_IP_MR_V3_NAME_189(state->m_excitationBuffer, &state->m_excitationBuffer[40], 154);
        coeffs += 10;
    }
}

// VERIFY: 44aa0bbf manual
// OFFSET: 0x008968B0
void SPIRIT_IP_MR_V3_SynthesizeFrame(SPIRIT_IPMR_FRAME* frame, const SPIRIT_IPMR_TABLES* tables, SPIRIT_IPMR_DEC_UNK0020* state, float* out) {
    if (frame->unk_02AA && frame->unk_02AC) {
        float lpc[40];
        SPIRIT_IP_MR_V3_NAME_324(state, tables, out, frame, lpc, static_cast<int16_t>(frame->m_lost));

        if (frame->m_rateIndex <= 3 && frame->m_frameType != 3 && frame->m_frameType != 4) {
            SPIRIT_IP_MR_V3_NAME_116(state, tables, out, lpc, frame);
        }

        return;
    }

    if (frame->unk_02AA || !frame->unk_02AC) {
        SPIRIT_IP_MR_V3_ResetDecoderState(state, tables);
    }

    SPIRIT_IP_MR_V3_NAME_332(out, 160);
}

// VERIFY: 31dc53ad manual
// OFFSET: 0x00896AB0
int32_t SPIRIT_IP_MR_V3_NAME_192(SPIRIT_IPMR_DECODER* decoder, SPIRIT_IPMR_STREAM* stream, uint8_t* pcm, int32_t a4, uint32_t a5, int32_t a6, int16_t a7, int16_t a8, int16_t a9, int32_t a10, int16_t* a11) {
    float output[160];
    float unused[640];
    SPIRIT_IPMR_FRAME frame;

    if (!decoder->m_initialized) {
        return 1;
    }

    frame.unk_941C = -1.0f;
    frame.unk_0290 = a7;
    frame.m_mode = decoder->unk_0010;
    frame.unk_0288 = 0;
    frame.m_lost = a10;

    if (a10 == 1) {
        int16_t result = static_cast<int16_t>(SPIRIT_IP_MR_V3_NAME_323(decoder->unk_0010, decoder->unk_0004, decoder->unk_0018, decoder->unk_001A, &frame));

        if (result) {
            return result;
        }

        SPIRIT_IP_MR_V3_RestoreFrameState(decoder, &frame);
    } else {
        int16_t result = static_cast<int16_t>(SPIRIT_IP_MR_V3_Reconfigure(decoder, a4, a5));

        if (result) {
            return result;
        }

        result = static_cast<int16_t>(SPIRIT_IP_MR_V3_NAME_323(decoder->unk_0010, decoder->unk_0004, a8, a9, &frame));

        if (result) {
            return result;
        }

        SPIRIT_IP_MR_V3_ReadFrameHeader(&frame, stream);
        result = static_cast<int16_t>(SPIRIT_IP_MR_V3_NAME_309(a6, &frame));

        if (result) {
            return result;
        }

        SPIRIT_IP_MR_V3_UnpackFrameParameters(&frame, stream);
    }

    float scale = static_cast<float>(static_cast<double>(decoder->unk_000C) / frame.m_rate);
    frame.m_sampleCount = static_cast<int16_t>(static_cast<int32_t>(frame.m_sampleCount * static_cast<double>(scale)));
    frame.m_samplesPerFrame = static_cast<int16_t>(static_cast<int32_t>(scale * static_cast<double>(frame.m_samplesPerFrame)));
    SPIRIT_IP_MR_V3_SaveFrameState(&frame, decoder);
    SPIRIT_IP_MR_V3_NAME_332(output, 160);
    SPIRIT_IP_MR_V3_NAME_332(unused, 640);
    SPIRIT_IP_MR_V3_NAME_399(&decoder->unk_0730, &frame);
    SPIRIT_IP_MR_V3_SynthesizeFrame(&frame, decoder->m_tables, &decoder->unk_0020, output);
    SPIRIT_IP_MR_V3_NAME_200(output, reinterpret_cast<int16_t*>(pcm), frame.m_sampleCount);
    *a11 = static_cast<int16_t>(stream->m_bits) - *a11;
    return 0;
}

}
