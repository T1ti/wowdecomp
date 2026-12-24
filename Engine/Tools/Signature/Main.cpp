// Signature: makes the keys and signatures of the files the client checks. Restored from Signature.exe, the tool that
// goes with the Warcraft III source; its signatures are the ones the 3.3.5 client verifies. Its files and commands are
// the original's (Commands.h's name is inferred), but for MakeClientKeys.
//
//   Signature MakeKey <length> <keyfile>             a new key; the client takes 2048 bits
//   Signature MakePublic <keyname> <publickeyname>   the part that can be given away, enough for Verify
//   Signature Export <keyname> <sourcecode>          the public part, as C source
//   Signature Sign <filename> <keyname> [--noname] [--name=<NAME>]      signs the file, over the signature it has
//   Signature Verify <filename> <keyname> [--noname] [--name=<NAME>]
//   Signature Random <length>                        that many random bits, in hex
//   Signature MakeClientKeys <dir>                   port addition: the keys of a custom client, for its
//                                                    WOWDECOMP_SIGNING_KEYS and for MakePatch
//
// To sign where the private key is not, in three steps, of which only the second needs it:
//   Signature GetHash <filename> <keyname> [--noname] [--name=<NAME>]
//   Signature EncryptRSA <data> <keyname>            data is what GetHash printed
//   Signature SignAppend <encryptedhash> <filename>  adds what EncryptRSA printed to the file
//
// The name goes into the signature, upper-cased; it is the file's own unless told. The client wants it for .toc.sig files.
// Archives (wow-patch.mpq) take --name=ARCHIVE, signaturefile and executables --noname.
//
// Exit code: 0 on success, 1 when it failed or the signature is wrong, 2 on bad usage.

#include <cstdio>
#include <cstring>
#include "Commands.h"

static const struct {
    const char* name;
    int (*function)(int argc, char** argv);
    int minArguments;
    int maxArguments;
    const char* arguments;
} s_commands[] = {
    { "EncryptRSA", EncryptRSA, 2, 2, "<data> <keyname>" },
    { "Export", Export, 2, 2, "<keyname> <sourcecode>" },
    { "GetHash", GetHash, 2, 3, "<filename> <keyname> [--noname] [--name=<NAME>]" },
    { "MakeClientKeys", MakeClientKeys, 1, 1, "<dir>" },
    { "MakeKey", MakeKey, 2, 2, "<length> <keyfile>" },
    { "MakePublic", MakePublic, 2, 2, "<keyname> <publickeyname>" },
    { "Random", Random, 1, 1, "<length>" },
    { "Sign", Sign, 2, 3, "<filename> <keyname> [--noname] [--name=<NAME>]" },
    { "SignAppend", SignAppend, 2, 2, "<encryptedhash> <filename>" },
    { "Verify", Verify, 2, 3, "<filename> <keyname> [--noname] [--name=<NAME>]" },
};

int Fail(const char* what, const std::filesystem::path& path) {
    fprintf(stderr, "Signature: %s %s\n", what, path.string().c_str());
    return 1;
}

bool LoadKey(const char* path, Key& key) {
    if (!key.Load(path)) {
        Fail("not a key:", path);
        return false;
    }

    return true;
}

bool GetName(int argc, char** argv, std::string& name, bool& hasName) {
    name = std::filesystem::path(argv[1]).filename().string();
    hasName = true;

    if (argc > 3) {
        if (!_stricmp(argv[3], "--noname")) {
            hasName = false;
        } else if (!_strnicmp(argv[3], "--name=", 7) && argv[3][7]) {
            name = argv[3] + 7;
        } else {
            fprintf(stderr, "Signature: not an option: %s\n", argv[3]);
            return false;
        }
    }

    return true;
}

void PrintHex(const ByteArray& data) {
    for (uint8_t byte : data) {
        printf("%02X", byte);
    }

    printf("\n");
}

bool ParseHex(const char* text, ByteArray& data) {
    size_t length = strlen(text);

    if (length % 2 || strspn(text, "0123456789abcdefABCDEF") != length) {
        fprintf(stderr, "Signature: not hex: %s\n", text);
        return false;
    }

    data.resize(length / 2);

    for (size_t i = 0; i < data.size(); i++) {
        sscanf(text + 2 * i, "%02hhX", &data[i]);
    }

    return true;
}

int main(int argc, char** argv) {
    for (const auto& command : s_commands) {
        // argv[0] is the command, to it
        if (argc > 1 && !_stricmp(argv[1], command.name) && argc - 2 >= command.minArguments && argc - 2 <= command.maxArguments) {
            return command.function(argc - 1, argv + 1);
        }
    }

    printf("Signature <action>\n");

    for (const auto& command : s_commands) {
        printf("  %s %s\n", command.name, command.arguments);
    }

    return 2;
}
