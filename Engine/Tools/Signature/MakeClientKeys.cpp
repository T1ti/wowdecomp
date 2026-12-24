#include <cstdio>
#include "Commands.h"

int MakeClientKeys(int argc, char** argv) {
    std::filesystem::path directory = argv[1];

    // One for the data (signaturefile, wow-patch.mpq, the executables from the server), another for the interface, as
    // Blizzard had.
    static const char* const s_names[2][2] = { { "data", "SIGNING_KEY_DATA" }, { "interface", "SIGNING_KEY_INTERFACE" } };
    std::string source = "// Made by Signature MakeClientKeys: the public keys of this client. The .key files next to it are the private ones.\n";

    for (const char* const* name : s_names) {
        std::filesystem::path path = directory / (std::string(name[0]) + ".key");
        Key key;

        // A client that is out has the keys it was built with.
        if (std::filesystem::exists(path)) {
            if (!key.Load(path)) {
                return Fail("not a key:", path);
            }

            printf("Keeping %s\n", path.string().c_str());
        } else {
            if (!key.Make(2048) || !key.Save(path)) {
                return Fail("could not make", path);
            }

            printf("Made %s\n", path.string().c_str());
        }

        if (key.m_modulus.size() != 256 || key.m_pubExponent != ByteArray{ 1, 0, 1, 0 }) {
            return Fail("the client takes 2048 bit keys with the exponent 65537, which this is not:", path);
        }

        source += "\n#define ";
        source += name[1];
        source += " { \\";
        AppendBytes(source, key.m_modulus, "\n");
        source += "}\n";
    }

    // The lines of a macro
    size_t position = 0;

    while ((position = source.find(",\n", position)) != std::string::npos) {
        source.replace(position, 2, ", \\\n");
        position += 4;
    }

    std::filesystem::path header = directory / "SigningKeys.h";
    return WriteWholeFile(header, source.data(), source.size()) ? 0 : Fail("could not write", header);
}
