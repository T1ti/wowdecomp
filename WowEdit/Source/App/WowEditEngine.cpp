#include "WowEdit/Source/App/WowEditEngine.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include "Engine/Source/Base/Base.h"
#include "Engine/Source/BlizzardCore/OggDecompress.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Console/ConsoleCommand.h"
#include "WoW/Source/Console/ConsoleVar.h"
#include "Engine/Source/Event/Event.h"
#include "Engine/Source/FrameScript/FrameScript.h"
#include "Engine/Source/Gxu/GxuFont.h"
#include "Engine/Source/Gxu/GxuLight.h"
#include "Engine/Source/Gx/Gx.h"
#include "Engine/Source/Os/Gui.h"
#include "Engine/Source/Os/OsIME.h"
#include "Engine/Source/Os/System.h"
#include "Engine/Source/Os/Time.h"
#include "Engine/Source/Os/TimeManager.h"
#include "Engine/Source/Services/SysMessage.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Tempest/crandom.h"
#include "WoW/Common/ComponentCore/CharacterComponent.h"
#include "WoW/Source/Client.h"
#include "WoW/Source/DB/Rec/Startup_StringsRec.h"
#include "WoW/Source/Console/ConsoleDevice.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/SoundInterface/SoundInterface2.h"
#include "WoW/Source/WorldClient/FrameTime.h"
#include "WoW/Source/WorldClient/World.h"
#include "WoW/Source/WorldClient/WorldParam.h"
#include "WoW/Source/WorldClient/shadow.h"
#include "WoW/Source/WowSysMessageOutput.h"
#include "WowEdit/Source/App/WowEditSession.h"
#include "WowEdit/Source/App/WowEditAssets.h"
#include "WowEdit/Source/App/WowEditCommandFile.h"
#include "WowEdit/Source/App/WowEditSettings.h"
#include "WowEdit/Source/App/WowEditStartup.h"

// See WowEditEngine.h.

static WowEditHost s_host;
static HEVENTCONTEXT s_context;
static CWowEditSession* s_session;

static int32_t PreTranslateMessage(void* message) {
    return s_host.preTranslateMessage ? s_host.preTranslateMessage(message, s_host.param) : 0;
}

static int32_t ConfirmClose(void* param) {
    return s_host.confirmClose ? s_host.confirmClose(s_host.param) : 1;
}

static int32_t OnUpdate(const void* data, void* param) {
    const auto* update = static_cast<const EVENT_DATA_UPDATE*>(data);
    FrameTime::Update(update->m_elapsedSec, update->m_time);

    if (s_host.idle) {
        s_host.idle(s_host.param);
    }

    WowEditAssetsUpdate();
    WowEditCommandFileUpdate();

    return 1;
}

// The client's CSimpleTop::OnDisplaySizeChanged does this; the editor has no CSimpleTop. Without it the fonts stay made for
// the view's size at start-up, and the text is stretched once it changes.
static int32_t OnSize(const void* data, void* param) {
    GxuFontWindowSizeChanged();
    return 1;
}

static int32_t InitializeContext(const void* data, void* param) {
    WowEditStartupInitializeRenderServices();
    EventRegister(EVENT_ID_UPDATE, OnUpdate);
    EventRegister(EVENT_ID_SIZE, OnSize);
    SysMsgInitialize();
    WowSysMessageOutput::Initialize();
    ClientDBInitialize();
    // The sound interface, as the client starts it (InitializeClient), after the script environment its device set-up
    // reads its strings from: the map's sounds and the editor's previews.
    FrameScript_Initialize(0);
    SI2::Init(0);
    // The dressed models of humanoid NPCs (the Spawn Tool's: WowEditModels.h), as the client starts it (InitializeGame).
    CCharacterComponent::Initialize();
    CWorldParam::Initialize();
    CWorld::Initialize();
    ShadowInit();
    GxuLightInitialize();
    GxuLightSetGridSize(16.665f);

    EventSetConfirmCloseCallback(ConfirmClose, nullptr);
    s_session = new CWowEditSession();
    WowEditCommandFileSetSession(s_session);

    if (s_host.sessionCreated) {
        s_host.sessionCreated(*s_session, s_host.param);
    }

    return 1;
}

static int32_t DestroyContext(const void* data, void* param) {
    if (s_host.sessionDestroying) {
        s_host.sessionDestroying(*s_session, s_host.param);
    }

    EventSetConfirmCloseCallback(nullptr, nullptr);
    WowEditCommandFileSetSession(nullptr);
    delete s_session;
    s_session = nullptr;

    CCharacterComponent::Destroy();
    SI2::ShutDown(0);
    FrameScript_Destroy();
    WowSysMessageOutput::Shutdown();
    ClientDBShutdown();
    SysMsgShutdown();
    WowEditStartupDestroyRenderServices();
    return 1;
}

int32_t WowEditEngineRun(const WowEditHost& host) {
    s_host = host;

    StormInitialize();
    SErrCatchUnhandledExceptions();
    SErrSetLogTitleString("World of Warcraft Editor");

    int32_t option = 1;
    StormSetOption(10, &option, sizeof(option));
    option = 1;
    StormSetOption(11, &option, sizeof(option));

    OsSystemEnableCpuLog();
    WowEditStartupSetDataPath(WowEditGetSettings().m_basePath);
    WowEditEnsureDefaultConfig();
    ConsoleInitializeClientCommand();
    CVar::Initialize(WOWEDIT_CONFIG_FILE);
    CVar::ArchiveCodeRegisteredOnly();
    if (!WowEditStartupOpenData()) {
        WowEditStartupCloseData();
        CVar::Destroy();
        ConsoleCommandDestroy();
        StormDestroy();
        s_host = WowEditHost();
        return 1;
    }

    WowEditAssetsInitialize();

    BaseInitializeGlobal();
    EventInitialize(1, 0);
    CVar* timingMethod = CVar::Register("timingMethod", "Desired timing method", CVAR_FLAGS::CVAR_LATCH, "0", nullptr, CATEGORY_DEFAULT, false, nullptr, false);
    OsTimeStartup(static_cast<OsTimeManager::TimingMethod>(timingMethod->m_intValue));

    g_startup_StringsDB.Load(__FILE__, __LINE__);
    OsGuiSetMessageFilter(PreTranslateMessage);
    GxSetHostWindow(host.viewWindow);
    ConsoleDeviceInitialize("World of Warcraft Editor", 1, 1);
    OsIMEInitialize();
    g_rndSeed.SetSeed(OsGetAsyncTimeMs());
    s_context = EventCreateContextEx(1, InitializeContext, DestroyContext, 0, 0);
    const bool started = s_context != nullptr;

    if (started) {
        EventDoMessageLoop();
    }

    s_context = nullptr;
    SMemSetDebugFlags(0, 8);
    OsIMEDestroy();
    OsTimeShutdown();
    EventDestroy();
    ConsoleDeviceDestroy();
    GxSetHostWindow(nullptr);
    OsGuiSetMessageFilter(nullptr);
    CVar::Destroy();
    ConsoleCommandDestroy();
    BaseDestroyGlobal();
    WowEditAssetsShutdown();
    WowEditStartupCloseData();
    StormDestroy();

    if (SFile::IsTrial()) {
        ShutdownOggDecompression();
    }

    s_host = WowEditHost();
    return started ? 0 : 1;
}

void WowEditEngineClose() {
    if (s_context) {
        EventPostCloseEx(s_context);
    }
}

void WowEditEngineRequestClose() {
    if (ConfirmClose(nullptr)) {
        WowEditEngineClose();
    }
}

#endif
