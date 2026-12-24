#ifndef ENGINE_TOOLS_SIGNATURE_COMMANDS_H
#define ENGINE_TOOLS_SIGNATURE_COMMANDS_H

#include "Key.h"

int EncryptRSA(int argc, char** argv);
int Export(int argc, char** argv);
int GetHash(int argc, char** argv);
int MakeClientKeys(int argc, char** argv);
int MakeKey(int argc, char** argv);
int MakePublic(int argc, char** argv);
int Random(int argc, char** argv);
int Sign(int argc, char** argv);
int SignAppend(int argc, char** argv);
int Verify(int argc, char** argv);

// Main.cpp: what they share
int Fail(const char* what, const std::filesystem::path& path);
bool LoadKey(const char* path, Key& key);
bool GetName(int argc, char** argv, std::string& name, bool& hasName);
void PrintHex(const ByteArray& data);
bool ParseHex(const char* text, ByteArray& data);
// Export.cpp: as C source, sixteen a line, with this at the end of each line
void AppendBytes(std::string& source, const ByteArray& bytes, const char* lineEnd);

#endif
