#ifndef ENGINE_TOOLS_SIGNATURE_KEY_H
#define ENGINE_TOOLS_SIGNATURE_KEY_H

// The keys of Signature.exe, and what it does with them. A signature is 260 bytes after the data: 'NGIS' and an RSA-2048
// value (Engine/Source/Storm/Source/SSignature.cpp). A key file holds the modulus, the private and the public exponent,
// each as its size (32 bits) and its bytes, lowest first; a public key file leaves the private exponent out.

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

typedef std::vector<uint8_t> ByteArray;

class Key {
    public:
    ByteArray m_modulus;
    ByteArray m_privExponent;
    ByteArray m_pubExponent;

    bool Make(uint32_t bits);
    bool Load(const std::filesystem::path& path);
    bool Save(const std::filesystem::path& path) const;
    bool SavePublic(const std::filesystem::path& path) const;

    // The name is null for data signed without one.
    bool Sign(const uint8_t* data, size_t size, const char* name, ByteArray& signature) const;
    // The data has its signature at its end.
    bool Verify(const uint8_t* data, size_t size, const char* name) const;
    // What the private key is applied to: the data's SHA-1, padded to the size of the modulus.
    void GetHash(const uint8_t* data, size_t size, const char* name, ByteArray& hash) const;
    // Applies the private key to it. False if it is not of the modulus's size.
    bool EncryptRSA(ByteArray& data) const;
    // Replaces the signature the file has, if any. What is before start is not signed.
    bool SignFile(const std::filesystem::path& path, const char* name, size_t start = 0) const;
    size_t GetSignatureSize() const {
        return this->m_modulus.size() + 4;
    }
    // Without the signature it ends with, if any
    size_t GetUnsignedSize(const uint8_t* data, size_t size) const;
};

bool ReadWholeFile(const std::filesystem::path& path, ByteArray& data);
// Makes the directory, too.
bool WriteWholeFile(const std::filesystem::path& path, const void* data, size_t size);

#endif
