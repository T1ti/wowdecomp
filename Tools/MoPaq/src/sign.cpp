#include "sign.h"
#include "Engine/Tools/Signature/Key.h"

// The original's makes a "(signature)" file, which the 3.3.5 client does not look at. This is what it checks, in
// SFileAuthenticateArchiveEx: a signature right after the archive, with "ARCHIVE" for a name.
bool SignFile(const char* archiveName, uint32_t start, const char* keyFile) {
    Key key;
    return key.Load(keyFile) && key.SignFile(archiveName, "ARCHIVE", start);
}
