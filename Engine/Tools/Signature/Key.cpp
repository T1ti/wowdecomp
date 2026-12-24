#include "Key.h"
#include <cstdio>
#include <cstring>
#include <windows.h>
#include <wincrypt.h>
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Storm/Source/RSA.h"
#include "Engine/Source/Storm/Source/Sha1.h"

static const uint32_t MAX_PART_SIZE = 0x4000;

static void AppendPart(ByteArray& file, const ByteArray& part) {
    uint32_t size = static_cast<uint32_t>(part.size());
    file.insert(file.end(), reinterpret_cast<uint8_t*>(&size), reinterpret_cast<uint8_t*>(&size) + 4);
    file.insert(file.end(), part.begin(), part.end());
}

bool Key::Make(uint32_t bits) {
    // The client's signatures are 256 bytes, in all its checks.
    if (bits < 512 || bits > 16384 || bits % 64) {
        return false;
    }

    HCRYPTPROV provider;
    HCRYPTKEY key;

    if (!CryptAcquireContextW(&provider, nullptr, nullptr, PROV_RSA_FULL, CRYPT_VERIFYCONTEXT | CRYPT_SILENT)) {
        return false;
    }

    bool success = false;

    if (CryptGenKey(provider, AT_KEYEXCHANGE, (bits << 16) | CRYPT_EXPORTABLE, &key)) {
        DWORD size = 0;
        CryptExportKey(key, 0, PRIVATEKEYBLOB, 0, nullptr, &size);
        ByteArray blob(size);

        if (size && CryptExportKey(key, 0, PRIVATEKEYBLOB, 0, blob.data(), &size)) {
            // BLOBHEADER and RSAPUBKEY, the modulus, five numbers half its size, and the private exponent
            uint32_t length = bits / 8;
            const uint8_t* modulus = blob.data() + sizeof(BLOBHEADER) + sizeof(RSAPUBKEY);
            const uint8_t* exponent = modulus + length + 5 * (length / 2);
            const uint8_t* publicExponent = blob.data() + sizeof(BLOBHEADER) + offsetof(RSAPUBKEY, pubexp);
            this->m_modulus.assign(modulus, modulus + length);
            this->m_privExponent.assign(exponent, exponent + length);
            this->m_pubExponent.assign(publicExponent, publicExponent + 4);
            success = true;
        }

        SecureZeroMemory(blob.data(), blob.size());
        CryptDestroyKey(key);
    }

    CryptReleaseContext(provider, 0);
    return success;
}

bool Key::Load(const std::filesystem::path& path) {
    ByteArray file;

    if (!ReadWholeFile(path, file)) {
        return false;
    }

    ByteArray parts[3];
    size_t offset = 0;
    uint32_t count = 0;

    while (count < 3 && offset + 4 <= file.size()) {
        uint32_t size;
        memcpy(&size, file.data() + offset, 4);
        offset += 4;

        if (!size || size > MAX_PART_SIZE || size > file.size() - offset) {
            return false;
        }

        parts[count++].assign(file.begin() + offset, file.begin() + offset + size);
        offset += size;
    }

    if (count < 2 || offset != file.size()) {
        return false;
    }

    this->m_modulus = parts[0];
    this->m_privExponent = count == 3 ? parts[1] : ByteArray();
    this->m_pubExponent = parts[count - 1];
    return true;
}

bool Key::Save(const std::filesystem::path& path) const {
    ByteArray file;
    AppendPart(file, this->m_modulus);
    AppendPart(file, this->m_privExponent);
    AppendPart(file, this->m_pubExponent);
    return WriteWholeFile(path, file.data(), file.size());
}

bool Key::SavePublic(const std::filesystem::path& path) const {
    ByteArray file;
    AppendPart(file, this->m_modulus);
    AppendPart(file, this->m_pubExponent);
    return WriteWholeFile(path, file.data(), file.size());
}

bool Key::Sign(const uint8_t* data, size_t size, const char* name, ByteArray& signature) const {
    if (this->m_privExponent.empty() || size > 0xFFFFFFFF) {
        return false;
    }

    signature.resize(this->GetSignatureSize());
    return SSignatureGenerate(data, static_cast<uint32_t>(size), name, this->m_modulus.data(), static_cast<uint32_t>(this->m_modulus.size()),
        this->m_pubExponent.data(), static_cast<uint32_t>(this->m_pubExponent.size()),
        this->m_privExponent.data(), static_cast<uint32_t>(this->m_privExponent.size()), signature.data()) != 0;
}

void Key::GetHash(const uint8_t* data, size_t size, const char* name, ByteArray& hash) const {
    Sha1 sha;
    sha.Initialize();
    sha.Append(data, static_cast<uint32_t>(size));

    if (name) {
        char upper[260];
        SStrCopy(upper, name, sizeof(upper));
        SStrUpper(upper);
        sha.Append(upper, static_cast<uint32_t>(strlen(upper)));
    }

    hash.assign(this->m_modulus.size(), 0xBB);
    hash.back() = 0x0B;
    sha.Finalize(hash.data());
}

bool Key::EncryptRSA(ByteArray& data) const {
    if (this->m_privExponent.empty() || data.size() != this->m_modulus.size()) {
        return false;
    }

    Crypt::RSA encoder;
    encoder.Prepare(this->m_modulus.data(), static_cast<uint32_t>(this->m_modulus.size()), this->m_privExponent.data(), static_cast<uint32_t>(this->m_privExponent.size()));
    encoder.Process(data.data(), static_cast<uint32_t>(data.size()));
    return true;
}

bool Key::Verify(const uint8_t* data, size_t size, const char* name) const {
    size_t signatureSize = this->GetSignatureSize();

    if (size < signatureSize || size > 0xFFFFFFFF) {
        return false;
    }

    // The client's own functions, the way it calls them
    SSignatureData* token;
    SSignatureVerifyStream_Begin(&token, static_cast<uint32_t>(this->m_modulus.size()), static_cast<uint32_t>(this->m_pubExponent.size()));
    SSignatureVerifyStream_ProvideData(token, data, static_cast<uint32_t>(size - signatureSize));

    if (name) {
        char upper[260];
        SStrCopy(upper, name, sizeof(upper));
        SStrUpper(upper);
        SSignatureVerifyStream_ProvideData(token, reinterpret_cast<uint8_t*>(upper), static_cast<uint32_t>(strlen(upper)));
    }

    SSignatureVerifyStream_ProvideData(token, data + size - signatureSize, static_cast<uint32_t>(signatureSize));
    return SSignatureVerifyStream_Finish(token, this->m_modulus.data(), this->m_pubExponent.data()) != 0;
}

size_t Key::GetUnsignedSize(const uint8_t* data, size_t size) const {
    size_t signatureSize = this->GetSignatureSize();
    return size >= signatureSize && !memcmp(data + size - signatureSize, "NGIS", 4) ? size - signatureSize : size;
}

bool Key::SignFile(const std::filesystem::path& path, const char* name, size_t start) const {
    ByteArray data;
    ByteArray signature;

    if (!ReadWholeFile(path, data)) {
        return false;
    }

    size_t size = this->GetUnsignedSize(data.data(), data.size());

    if (start > size || !this->Sign(data.data() + start, size - start, name, signature)) {
        return false;
    }

    FILE* file = _wfopen(path.c_str(), L"r+b");

    if (!file) {
        return false;
    }

    bool success = !_fseeki64(file, size, SEEK_SET) && fwrite(signature.data(), 1, signature.size(), file) == signature.size();
    return !fclose(file) && success;
}

bool ReadWholeFile(const std::filesystem::path& path, ByteArray& data) {
    FILE* file = _wfopen(path.c_str(), L"rb");

    if (!file) {
        return false;
    }

    _fseeki64(file, 0, SEEK_END);
    int64_t size = _ftelli64(file);
    _fseeki64(file, 0, SEEK_SET);
    bool success = size >= 0;

    if (success) {
        data.resize(static_cast<size_t>(size));
        success = fread(data.data(), 1, data.size(), file) == data.size();
    }

    fclose(file);
    return success;
}

bool WriteWholeFile(const std::filesystem::path& path, const void* data, size_t size) {
    std::error_code error;

    if (path.has_parent_path()) {
        std::filesystem::create_directories(path.parent_path(), error);
    }

    FILE* file = _wfopen(path.c_str(), L"wb");

    if (!file) {
        return false;
    }

    bool success = fwrite(data, 1, size, file) == size;
    return !fclose(file) && success;
}
