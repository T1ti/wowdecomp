// Generic M2Init relocation templates, included by M2Shared.cpp after its
// sequence statics. 12213 asserts keys.offset < size from this file
// (Model2/M2DataInit.inl) inside the track relocation.

// VERIFY: b5295fba manual
// OFFSET: [0x00835AE0, 0x00835B30, 0x00835B80, 0x00835BD0, 0x00835C20, 0x00835DF0, 0x00835E40]
template <class T>
int32_t M2Init(uint8_t* base, uint32_t size, const M2Data& data, M2Array<T>& array) {
    if (s_sequenceIndex == 0xFFFFFFFF) {
        if (array.offset > size) {
            STORM_ASSERT(0);
            return 0;
        }

        if (array.offset + sizeof(T) * array.count > size) {
            STORM_ASSERT(0);
            return 0;
        }

        array.Relocate(base);
    }

    return 1;
}

// VERIFY: 22da6990 manual
// OFFSET: [0x00836AD0, 0x00836C00, 0x00836F80, 0x00837010, 0x008370A0, 0x00837130, 0x008371C0]
template <class T>
int32_t M2Init(uint8_t* base, uint32_t size, const M2Data& data, M2Array<M2Array<T> >& array) {
    if (s_sequenceIndex == 0xFFFFFFFF) {
        if (array.offset > size) {
            STORM_ASSERT(0);
            return 0;
        }

        if (array.offset + sizeof(M2Array<T>) * array.count > size) {
            STORM_ASSERT(0);
            return 0;
        }

        array.Relocate(base);
    }

    for (uint32_t i = 0; i < array.count; i++) {
        if (!M2Init(base, size, data, array[i])) {
            return 0;
        }
    }

    return 1;
}

// INLINED
inline int32_t M2Init(uint8_t* base, uint32_t size, const M2Data& data, M2TrackBase& track) {
    if (s_sequenceIndex == 0xFFFFFFFF) {
        if (track.m_loopIndex == 0xFFFF) {
            track.m_sequenceTimes.Relocate(base);

            for (uint32_t i = 0; i < track.m_sequenceTimes.count; i++) {
                if (data.sequences[i].flags & M2Sequence::FLAGS::LOADED) {
                    STORM_ASSERT(track.m_sequenceTimes[i].offset < size); // 12213: "keys.offset < size"
                    track.m_sequenceTimes[i].Relocate(base);
                }
            }
        } else if (!M2Init(base, size, data, track.m_sequenceTimes)) {
            return 0;
        }
    } else if (s_sequenceIndex < track.m_sequenceTimes.count) {
        STORM_ASSERT(track.m_sequenceTimes[s_sequenceIndex].offset < s_sequenceSize); // 12213: "keys.offset < size"
        track.m_sequenceTimes[s_sequenceIndex].Relocate(s_sequenceData);
    }

    return 1;
}

// INLINED
template <class T>
int32_t M2Init(uint8_t* base, uint32_t size, const M2Data& data, M2Track<T>& track) {
    if (s_sequenceIndex == 0xFFFFFFFF) {
        if (track.m_loopIndex == 0xFFFF) {
            track.m_sequenceTimes.Relocate(base);

            for (uint32_t i = 0; i < track.m_sequenceTimes.count; i++) {
                if (data.sequences[i].flags & M2Sequence::FLAGS::LOADED) {
                    STORM_ASSERT(track.m_sequenceTimes[i].offset < size); // 12213: "keys.offset < size"
                    track.m_sequenceTimes[i].Relocate(base);
                }
            }
        } else if (!M2Init(base, size, data, track.m_sequenceTimes)) {
            return 0;
        }

        if (track.m_loopIndex == 0xFFFF) {
            track.m_sequenceKeys.Relocate(base);

            for (uint32_t i = 0; i < track.m_sequenceTimes.count; i++) {
                if (data.sequences[i].flags & M2Sequence::FLAGS::LOADED) {
                    STORM_ASSERT(track.m_sequenceKeys[i].offset < size); // 12213: "keys.offset < size"
                    track.m_sequenceKeys[i].Relocate(base);
                }
            }
        } else if (!M2Init(base, size, data, track.m_sequenceKeys)) {
            return 0;
        }
    } else {
        if (s_sequenceIndex < track.m_sequenceTimes.count) {
            STORM_ASSERT(track.m_sequenceTimes[s_sequenceIndex].offset < s_sequenceSize); // 12213: "keys.offset < size"
            track.m_sequenceTimes[s_sequenceIndex].Relocate(s_sequenceData);
        }

        if (s_sequenceIndex < track.m_sequenceKeys.count) {
            STORM_ASSERT(track.m_sequenceKeys[s_sequenceIndex].offset < s_sequenceSize); // 12213: "keys.offset < size"
            track.m_sequenceKeys[s_sequenceIndex].Relocate(s_sequenceData);
        }
    }

    return 1;
}
