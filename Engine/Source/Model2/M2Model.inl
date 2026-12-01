// Inline CM2Model members, included at the end of M2Model.h. 12213 asserts
// from this file at line 257 (the emitter accessor) and 417 (the hit list add).

// INLINED (name inferred): 12213 M2Model.inl:257, prints the GetEmitter call site.
inline CParticleEmitter2* CM2Model::GetParticleEmitter(uint32_t particleIndex) {
    this->EnsureInitialized();
    STORM_ASSERT(particleIndex < m_shared->m_data->particles.count);
    return this->m_particleEmitters[particleIndex];
}

// INLINED (name inferred): 12213 M2Model.inl:417 "m_scene->IsHitTesting()", inlined
// into the world frame's object hit test and the map doodad and entity queries.
inline void CM2Model::AddToHitList(uint32_t mode, uint32_t group, void* owner) {
    STORM_ASSERT(m_scene->IsHitTesting());

    if (this->m_runtimeFlags & M2_FLAGS::M2_INITIALIZED) {
        if (!this->m_hitTestPrev) {
            this->m_hitTestPrev = &this->m_scene->m_hitList;
            this->m_hitTestNext = this->m_scene->m_hitList;
            this->m_scene->m_hitList = this;

            if (this->m_hitTestNext) {
                this->m_hitTestNext->m_hitTestPrev = &this->m_hitTestNext;
            }
        }

        this->m_hitTestMode = mode;
        this->m_hitTestGroup = group;
        this->m_hitTestOwner = owner;
    }
}
