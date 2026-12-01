#ifndef ENGINE_SOURCE_TEMPEST_CENTITY_H
#define ENGINE_SOURCE_TEMPEST_CENTITY_H

// 12213 RTTI: root of NTempest::CMemBlock. The 0.5.3 vtable holds only the
// destructor.
class CEntity {
    public:
    virtual ~CEntity() {
    }
};

#endif
