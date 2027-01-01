#ifndef WOW_SOURCE_CLIENTCOMMANDS_DEBUG_H
#define WOW_SOURCE_CLIENTCOMMANDS_DEBUG_H

#ifdef WOWDECOMP_DEBUG_FEATURES

// The developer and GM console commands of the 0.5.3 client that 3.3.5 no longer registers. They only send the
// request: the server decides whether the account may use it.

// Name of ours: the cheat, spell, game time and client-side commands.
void GameClientCommandsCheatInstall();
void GameClientCommandsCheatUninstall();

// 0.5.3 reference: InstallGMCommands (0x00407600), UninstallGMCommands (0x00407E00).
void InstallGMCommands();
void UninstallGMCommands();

#endif

#endif
