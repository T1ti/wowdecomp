#ifndef WOW_SOURCE_BATTLENET_BSN_TYPES_H
#define WOW_SOURCE_BATTLENET_BSN_TYPES_H

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <new>
#include "Engine/Source/Storm/H/storm.h"

// BSN container checks. The 12213 Mac build reports the failed expression (STORM_ASSERT); the 3.3.5a release keeps
// the check as an empty fatal message. Macro name inferred.
#if defined(WOWDECOMP_ASSERTIONS)
#define BSN_ASSERT(x) STORM_ASSERT(x)
#else
#define BSN_ASSERT(x) ((x) ? (void)0 : SErrDisplayAppFatalMessage("", "", 0))
#endif

namespace BSN {
// Protocol type info header byte: the low bits hold the MetaType. FIXED is passed to
// Bounds::Get as its fixed flag and makes Choice/Enum tags a contiguous range (name inferred).
static const uint8_t META_HEADER_TYPE_MASK = 0x3F;
static const uint8_t META_HEADER_FIXED = 0x80;

enum MetaType {
    META_ARRAY = 1,
    META_ASCII_STRING = 2,
    META_BIT_ARRAY = 3,
    META_BLOB = 4,
    META_BOOL = 5,
    META_CHOICE = 6,
    META_ENUM = 7,
    META_FOURCC = 8,
    META_INT = 9,
    META_NULL = 10,
    META_OPTIONAL = 11,
    META_REAL32 = 12,
    META_REAL64 = 13,
    META_STRUCT = 14,
    META_STRING = 15,
    META_USER = 16,
};

enum WalkResult {
    WALK_VALID = 0,
    WALK_INVALID = 1,
    WALK_UNKNOWN_TYPE = 2,
};

enum CodecResult {
    CODEC_VALID = 0,
    CODEC_INVALID = 1,
    CODEC_OVERFLOW = 2,
};

typedef uint32_t (*AdapterGetLength)(const void* data);
typedef const void* (*AdapterGetElements)(const void* data);
typedef void* (*AdapterSetLength)(void* data, uint32_t length);
typedef void (*AdapterSetCount)(void* data, uint32_t count);
typedef bool (*AdapterGetExists)(const void* data);
typedef void* (*AdapterSetExists)(void* data, bool exists);
typedef int32_t (*AdapterGetTag)(const void* data);
typedef void* (*AdapterGetChoice)(const void* data);
typedef void (*AdapterSetTag)(void* data, int32_t tag);
typedef uint32_t (*AdapterGetFourCC)(const void* data);
typedef void (*AdapterSetFourCC)(void* data, uint32_t value);

struct Utf8Sequence {
    /* 0000 */ uint32_t m_length;
    /* 0004 */ uint8_t m_ranges[4][2];
};

uint32_t AsciiStringCopy(char* dest, const char* source, uint32_t maxLength);
uint32_t UTF8StringCopy(char* dest, const char* source, uint32_t maxChars, uint32_t& length);

template <uint32_t TCHARS>
class AsciiString {
    public:
    /* 0000 */ uint32_t m_length;
    /* 0004 */ char m_data[TCHARS + 1];

    AsciiString();
    explicit AsciiString(const char* source);
    AsciiString<TCHARS>& operator=(const char* source);
};

template <uint32_t TCHARS>
class String {
    public:
    /* 0000 */ uint32_t m_size;
    /* 0004 */ uint32_t m_length;
    /* 0008 */ char m_data[4 * TCHARS + 1];

    String();
    explicit String(const char* source);
    String<TCHARS>& operator=(const char* source);
    String<TCHARS>& operator+=(const char* source);
};

template <class T, uint32_t TSIZE>
class Array {
    public:
    /* 0000 */ uint32_t m_count;
    /* 0004 */ T m_data[TSIZE];

    Array();
    T& operator[](uint32_t i);
    const T& operator[](uint32_t i) const;
    T* New();
    void Remove(uint32_t index);
    void SetCount(uint32_t newCount);
};

template <class T, uint32_t SIZE>
class FixedArray {
    public:
    /* 0000 */ T m_data[SIZE];

    const T& operator[](uint32_t index) const;
};

template <uint32_t N>
class Blob {
    public:
    /* 0000 */ uint32_t m_length;
    /* 0004 */ uint8_t m_data[N];
};

template <uint32_t N>
class FixedBlob {
    public:
    static const uint32_t SIZE = N; // 12213: "length == c->SIZE"

    /* 0000 */ uint8_t m_data[N];
};

template <uint32_t N>
class FixedBitArray {
    public:
    static const uint32_t SIZE = N; // 12213: "length == c->SIZE"

    /* 0000 */ uint8_t m_data[(N + 7) / 8];
};

template <class T>
class Optional {
    public:
    /* 0000 */ bool exists;
    /* 0004 */ T m_value;

    Optional();
    Optional(const Optional<T>& other);
    Optional<T>& operator=(const Optional<T>& other);
    const T& Get() const;
};

class Choice {
    public:
    /* 0000 */ int32_t tag;

    template <int32_t t, class T>
    T& Get();
    template <int32_t t, class T>
    const T& Get() const;
    template <int32_t t, class T>
    T* Set();
};
}

// INLINED
template <uint32_t TCHARS>
BSN::AsciiString<TCHARS>::AsciiString() {
    this->m_length = 0;
    this->m_data[0] = '\0';
}

// INLINED
template <uint32_t TCHARS>
BSN::AsciiString<TCHARS>::AsciiString(const char* source) {
    this->m_length = BSN::AsciiStringCopy(this->m_data, source, TCHARS);
}

// VERIFY: b5f69c14 auto
// OFFSET: [0x008C63C0<255>, 0x008C63F0<320>, 0x008C6480<31>]
template <uint32_t TCHARS>
BSN::AsciiString<TCHARS>& BSN::AsciiString<TCHARS>::operator=(const char* source) {
    this->m_length = BSN::AsciiStringCopy(this->m_data, source, TCHARS);
    return *this;
}

// INLINED
template <uint32_t TCHARS>
BSN::String<TCHARS>::String() {
    this->m_size = 0;
    this->m_length = 0;
    this->m_data[0] = '\0';
}

// INLINED
template <uint32_t TCHARS>
BSN::String<TCHARS>::String(const char* source) {
    this->m_size = BSN::UTF8StringCopy(this->m_data, source, TCHARS, this->m_length);
}

// VERIFY: 497fac72 auto
// OFFSET: 0x00530FB0<127>
template <uint32_t TCHARS>
BSN::String<TCHARS>& BSN::String<TCHARS>::operator=(const char* source) {
    this->m_size = BSN::UTF8StringCopy(this->m_data, source, TCHARS, this->m_length);
    return *this;
}

// INLINED
template <uint32_t TCHARS>
BSN::String<TCHARS>& BSN::String<TCHARS>::operator+=(const char* source) {
    uint32_t length;
    this->m_size += BSN::UTF8StringCopy(&this->m_data[this->m_size], source, TCHARS - this->m_length, length);
    this->m_length += length;
    return *this;
}

// VERIFY: c98431e8 manual
// OFFSET: [0x008C6B90<Battlenet::Authentication::ModuleParam, 4>, 0x00537B30<BattlenetUIFriend, 100>]
template <class T, uint32_t TSIZE>
BSN::Array<T, TSIZE>::Array() {
    this->m_count = 0;
}

// VERIFY: 902008f6 auto
// OFFSET: [0x008C6390<Battlenet::IP4::Address, 127>, 0x00531000<Battlenet::Friends::FriendInvite, 100>, 0x005310C0<BattlenetUIFriend, 100>]
template <class T, uint32_t TSIZE>
T& BSN::Array<T, TSIZE>::operator[](uint32_t i) {
    BSN_ASSERT(i < this->m_count);
    return this->m_data[i];
}

// VERIFY: ae8dfdec auto
// OFFSET: [0x008C6420<Battlenet::Authentication::ModuleParam, 4>, 0x008C6450<Battlenet::Realm::CharacterCount, 64>]
template <class T, uint32_t TSIZE>
const T& BSN::Array<T, TSIZE>::operator[](uint32_t i) const {
    BSN_ASSERT(i < this->m_count);
    return this->m_data[i];
}

// VERIFY: 566cee18 auto
// OFFSET: 0x00531030<Battlenet::Friends::FriendInvite, 100>
template <class T, uint32_t TSIZE>
T* BSN::Array<T, TSIZE>::New() {
    BSN_ASSERT(this->m_count < TSIZE);
    return &this->m_data[this->m_count++];
}

// INLINED
template <class T, uint32_t SIZE>
const T& BSN::FixedArray<T, SIZE>::operator[](uint32_t index) const {
    BSN_ASSERT(index < SIZE);
    return this->m_data[index];
}

// INLINED
template <class T>
BSN::Optional<T>::Optional() : exists(false), m_value() {
}

// INLINED
template <class T>
BSN::Optional<T>::Optional(const Optional<T>& other) : exists(other.exists), m_value() {
    if (this->exists) {
        this->m_value = other.m_value;
    }
}

// INLINED
template <class T>
BSN::Optional<T>& BSN::Optional<T>::operator=(const Optional<T>& other) {
    this->exists = other.exists;

    if (this->exists) {
        this->m_value = other.m_value;
    }

    return *this;
}

// VERIFY: 49436f17 auto
// OFFSET: 0x00530FE0<BSN::String<127>>
template <class T>
const T& BSN::Optional<T>::Get() const {
    BSN_ASSERT(this->exists);
    return this->m_value;
}

// INLINED
template <int32_t t, class T>
T& BSN::Choice::Get() {
    BSN_ASSERT(this->tag == t);
    return *reinterpret_cast<T*>(this + 1);
}

// VERIFY: dec6a3bb auto
// OFFSET: [0x00531060<Battlenet::Friends::FriendInvite, 100>, 0x005310F0<BattlenetUIFriend, 100>]
template <class T, uint32_t TSIZE>
void BSN::Array<T, TSIZE>::Remove(uint32_t index) {
    BSN_ASSERT(index < this->m_count);

    if (this->m_count - index > 1) {
        memmove(&this->m_data[index], &this->m_data[index + 1], (this->m_count - index - 1) * sizeof(T));
    }

    this->m_count--;
}

// INLINED
template <class T, uint32_t TSIZE>
void BSN::Array<T, TSIZE>::SetCount(uint32_t newCount) {
    BSN_ASSERT(newCount <= TSIZE);

    for (uint32_t i = this->m_count; i < newCount; i++) {
        this->m_data[i] = T();
    }

    this->m_count = newCount;
}

// VERIFY: df702c9e auto
// OFFSET: [0x008C66E0<2, Battlenet::Realm::JoinResponse>, 0x008C6700<3, uint32_t>, 0x008C6720<0, Battlenet::Authentication::ModuleRequest>, 0x008C6740<1, uint32_t>, 0x008C6760<9, Battlenet::Realm::Response>, 0x00531180<6, int32_t>, 0x005311A0<17, Battlenet::Toon::FullName>, 0x005311C0<18, Battlenet::Presence::AccountName>]
template <int32_t t, class T>
const T& BSN::Choice::Get() const {
    BSN_ASSERT(this->tag == t);
    return *reinterpret_cast<const T*>(this + 1);
}

// VERIFY: 31bcc217 manual
// OFFSET: [0x008C7000<0, Battlenet::Authentication::Request>, 0x008C6FD0<2, Battlenet::Authentication::ModuleMessage>, 0x008C6C90<1, BSN::AsciiString<320>>, 0x008C6CB0<0, BSN::AsciiString<31>>, 0x008C6CD0<12, Battlenet::Event::Creep::Portal>]
template <int32_t t, class T>
T* BSN::Choice::Set() {
    this->tag = t;
    return new (this + 1) T();
}

#endif
