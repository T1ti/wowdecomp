#ifndef WOWEDIT_SOURCE_APP_WOWEDITASSETS_H
#define WOWEDIT_SOURCE_APP_WOWEDITASSETS_H

#ifdef WOWDECOMP_TOOL_FEATURES

void WowEditAssetsInitialize();
void WowEditAssetsShutdown();
void WowEditAssetsUpdate();
void WowEditAssetsProjectPathChanged();
void WowEditAssetsRequestReload();
void WowEditAssetsSetLiveReload(bool enabled);
// A file the editor wrote (path relative to the project folder): the watcher does not reload it.
void WowEditAssetsOwnWrite(const char* path);
// Creates the folders a file is in.
void WowEditCreateFileFolder(const char* file);

#endif

#endif
