#ifndef WOWEDIT_SOURCE_APP_WOWEDITASSETS_H
#define WOWEDIT_SOURCE_APP_WOWEDITASSETS_H

#ifdef WOWDECOMP_TOOL_FEATURES

void WowEditAssetsInitialize();
void WowEditAssetsShutdown();
void WowEditAssetsUpdate();
void WowEditAssetsProjectPathChanged();
void WowEditAssetsRequestReload();
void WowEditAssetsSetLiveReload(bool enabled);
void WowEditAssetsSavedAsset(const char* path);

#endif

#endif
