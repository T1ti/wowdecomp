#ifndef WOW_TOOLS_MAKEPATCH_MAKESIGN_H
#define WOW_TOOLS_MAKEPATCH_MAKESIGN_H

// The signed lists the client checks the game's files against. Blizzard's tool for the interface was called MakeSign:
// the client's side of it (Engine/Source/FrameXML/LoadXML.cpp) kept names like ProcessTocForMakeSign.

#include "GameFiles.h"

// <toc>.sig: an MD5 of the table of contents and all it includes (and of extraFile, if not null), signed.
bool SignInterface(GameFiles& files, const char* tocFile, const char* extraFile, const Key& key);
// Signs an addon, and adds the public key the client checks it with.
bool SignAddOn(GameFiles& files, const std::string& name, const Key& key);
// signaturefile: the MD5 of every file it lists. Brings the one the client would read up to date with the files, and
// adds the patch's own. The client does not start without a signed one. It reads the MD5s, too, but 3.3.5a does not
// get to compare them: it opens its archives without ARCHIVE_FLAG_PACKED_MD5_CHECK, so SetMD5Check does nothing.
bool SignFileList(GameFiles& files, const std::string& locale, const Key& key);

#endif
