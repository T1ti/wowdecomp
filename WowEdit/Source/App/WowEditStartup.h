#ifndef WOWEDIT_SOURCE_APP_WOWEDITSTARTUP_H
#define WOWEDIT_SOURCE_APP_WOWEDITSTARTUP_H

#ifdef WOWDECOMP_TOOL_FEATURES

// WowEdit start-up (port): the editor's counterpart of the client's (WoW/Source/Client.cpp), as the Warcraft III World
// Editor has its own (CWorldEditApp::StartUp) beside the game's. It sets up what the engine and the world need, the
// data paths, the archives, the render services and the application globals of the shared libraries, and none of the
// game's start-up (login, glue screens, network, interface, sound interface). WowEditClient.cpp holds the rest of what
// the client's executable defines for the libraries.

// The command line, then the data and base paths (basePath when the command line gives no -datadir).
void WowEditStartupSetDataPath(const char* basePath);

// After the cvars are loaded: the locale ("locale" cvar, or the first installed one) and the archives, in the client's
// order and priorities. False with a required archive missing; the error is in the log.
bool WowEditStartupOpenData();
bool WowEditStartupRemountArchives();
void WowEditStartupCloseData();

// In the interactive event context, after the device is created: the client's engine services (textures, models,
// screen, console screen), then their destruction.
void WowEditStartupInitializeRenderServices();
void WowEditStartupDestroyRenderServices();

#endif

#endif
