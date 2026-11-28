#include "BattlenetUI.h"
#include <cstdarg>
#include <cstdlib>
#include <cstring>
#include "Engine/Source/ConsoleBase/ConsoleVar.h"
#include "Engine/Source/FrameScript/FrameScript.h"
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Source/Battlenet/Tumor/TumorManager.h"
#include "WoW/Source/Ui/CGAutoCompleteName.h"
#include "WoW/Source/Ui/ChatFrame.h"
#include "WoW/Source/Ui/GameUI.h"
#include "WoW/Source/WowServices/BattlenetLogin.h"
#include "WoW/Source/WowServices/Login.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/ClientServices.h"
#include <cstdint>
#include "Engine/Source/FrameScript/FrameScript_Object.h"
#include "Engine/Source/lua-5.1/src/lauxlib.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include "Engine/Source/Os/Time.h"

// STATIC: 0x00ACC8B0
BattlenetUI::EventCallback BattlenetUI::s_eventCallbacks[26] = {
    { "BattlenetEvent_NewPresence", BattlenetUI::NewPresenceCB, 0 },
    { "BattlenetEvent_ToonOnline", BattlenetUI::SelfToonOnlineCB, 0 },
    { "BattlenetEvent_ToonOffine", BattlenetUI::SelfToonOfflineCB, 0 },
    { "BattlenetEvent_FriendListInitialized", BattlenetUI::FriendListInitializedCB, 0 },
    { "BattlenetEvent_FriendAdded", BattlenetUI::FriendAddedCB, 0 },
    { "BattlenetEvent_FriendRemoved", BattlenetUI::FriendRemovedCB, 0 },
    { "BattlenetEvent_InviteListInitialized", BattlenetUI::FriendInviteListInitializedCB, 0 },
    { "BattlenetEvent_InviteAdded", BattlenetUI::FriendInviteAddedCB, 0 },
    { "BattlenetEvent_InviteRemoved", BattlenetUI::FriendInviteRemovedCB, 0 },
    { "BattlenetEvent_ChatWhisperSent", BattlenetUI::ChatWhisperSentCB, 0 },
    { "BattlenetEvent_ChatWhisperReceived", BattlenetUI::ChatWhisperReceivedCB, 0 },
    { "BattlenetEvent_ChatWhisperUndeliverable", BattlenetUI::ChatWhisperUndeliverableCB, 0 },
    { "BattlenetEvent_ChannelJoined", BattlenetUI::ChatChannelJoinedCB, 0 },
    { "BattlenetEvent_ChannelLeft", BattlenetUI::ChatChannelLeftCB, 0 },
    { "BattlenetEvent_ChannelClosed", BattlenetUI::ChatChannelClosedCB, 0 },
    { "BattlenetEvent_ChatMessage", BattlenetUI::ChatChannelMessageReceivedCB, 0 },
    { "BattlenetEvent_ChatMessageUndeliverable", BattlenetUI::ChatChannelMessageUndeliverableCB, 0 },
    { "BattlenetEvent_ChatMessageBlocked", BattlenetUI::ChatChannelMessageBlockedCB, 0 },
    { "BattlenetEvent_ChannelMemberJoined", BattlenetUI::ChatChannelMemberJoinedCB, 0 },
    { "BattlenetEvent_ChannelMemberLeft", BattlenetUI::ChatChannelMemberLeftCB, 0 },
    { "BattlenetEvent_ChannelMemberUpdated", BattlenetUI::ChatChannelMemberUpdatedCB, 0 },
    { "BattlenetEvent_BlockListInitialized", BattlenetUI::BlockListInitializedCB, 0 },
    { "BattlenetEvent_BlockAdded", BattlenetUI::BlockAddedCB, 0 },
    { "BattlenetEvent_BlockRemoved", BattlenetUI::BlockRemovedCB, 0 },
    { "BattlenetEvent_SystemMessage", BattlenetUI::SystemMessageCB, 0 },
    { "BattlenetEvent_SettingChanged", BattlenetUI::SettingChangedCB, 0 },
};

// STATIC: 0x00ACC9E8
BattlenetUI::PresenceCallback BattlenetUI::s_presenceCallbacks[NUM_BN_PRESENCE_FIELDS] = {
    { 0x10002, BattlenetUI::OnlinePresenceChangedCB, 0 },
    { 0x10003, BattlenetUI::OnlineTimeChangedCB, 0 },
    { 0x10007, BattlenetUI::LastOnlineChangedCB, 0 },
    { 0x10010, BattlenetUI::FriendInfoChangedCB, 0 },
    { 0x10011, BattlenetUI::FriendInfoChangedCB, 0 },
    { 0x1000C, BattlenetUI::CustomMessageChangedCB, 0 },
    { 0x1000D, BattlenetUI::IgnoredFieldCB, 0 },
    { 0x1000E, BattlenetUI::ToonNameUpdateCB, 0 },
    { 0x10005, BattlenetUI::FriendInfoChangedCB, 0 },
    { 0x10004, BattlenetUI::FriendInfoChangedCB, 0 },
    { 0x10009, BattlenetUI::FriendInfoChangedCB, 0 },
    { 0x10008, BattlenetUI::FriendInfoChangedCB, 0 },
    { 0x30001, BattlenetUI::FriendInfoChangedCB, 0 },
    { 0x30002, BattlenetUI::FriendInfoChangedCB, 0 },
    { 0x30003, BattlenetUI::FriendInfoChangedCB, 0 },
    { 0x30004, BattlenetUI::FriendInfoChangedCB, 0 },
    { 0x30005, BattlenetUI::FriendInfoChangedCB, 0 },
    { 0x30006, BattlenetUI::FriendInfoChangedCB, 0 },
    { 0x1000A, BattlenetUI::FriendInfoChangedCB, 0 },
    { 0x1000B, BattlenetUI::IgnoredFieldCB, 0 },
    { 0x40001, BattlenetUI::FactionUpdateCB, 0 },
};

// STATIC: 0x00ACCCB0
BattlenetUI::FriendInviteSentCB BattlenetUI::s_friendInviteSentCB;

// STATIC: 0x00ACCCB8
int32_t BattlenetUI::s_broadcastCount = 2;

// STATIC: 0x00BD1B00
uint32_t BattlenetUI::s_selfRealm;

// STATIC: 0x00BD1B04
bool BattlenetUI::s_initialized;

// STATIC: 0x00BD1B05
bool BattlenetUI::m_friendListLoaded;

// STATIC: 0x00BD1B08
BSN::BSNEncodedObject<Battlenet::Friends::FriendInviteContainer, Protocol>* BattlenetUI::m_friendInvites;

// STATIC: 0x00BD1B0C
BSN::BSNEncodedObject<Battlenet::Friends::FriendsOfFriendList, Protocol>* BattlenetUI::s_friendsOfFriend;

// STATIC: 0x00BD1B10
GeneralFunction::Callback* BattlenetUI::s_createConversationCB;

// STATIC: 0x00BD1B14
GeneralFunction::Callback* BattlenetUI::s_inviteToConversationCB;

// STATIC: 0x00BD1B18
GeneralFunction::Callback* BattlenetUI::s_friendsOfFriendCB;

// STATIC: 0x00BD1B1C
uint32_t BattlenetUI::s_selectedFriend;

// STATIC: 0x00BD1B20
uint32_t BattlenetUI::s_selectedBlock;

// STATIC: 0x00BD1B24
uint32_t BattlenetUI::s_selectedToonBlock;

// STATIC: 0x00BD1B28
BSN::Array<BattlenetUIFriend, 100> BattlenetUI::m_friends;

// STATIC: 0x00BE5D0C
char BattlenetUI::s_programString[16];

// STATIC: 0x00BE5D1C
float BattlenetUI::s_broadcastTime;

// STATIC: 0x00BE5D20
char BattlenetUI::s_displayName[72];

// INLINED: the Real ID gate behind the BNFeaturesEnabled script: a Battle.net login on a
// non-trial account with Real ID enabled.
bool BattlenetUI::BNFeaturesEnabled() {
    Login* login = ClientServices::LoginConnection();
    return login && login->GetLoginServerType() == LOGIN_SERVER_TYPE_BATTLENET && !login->IsTrialAccount() && BattlenetAPI::IsRIDEnabled();
}

// VERIFY: d9b6deb2 manual
// OFFSET: 0x00530D00
char* FilterChatLinks(const char* source, char* dest, uint32_t size) {
    if (!source || !dest || !size) {
        SErrDisplayAppFatalMessage("", "", 0);
    }

    char* out = dest;
    const char* end = &source[SStrLen(source)];

    if (source < end) {
        do {
            if (out >= &dest[size - 1]) {
                break;
            }

            if (*source == '|') {
                switch (source[1]) {
                    case 'T':
                    case 'r':
                    case 't':
                        source += 2;
                        break;

                    case 'c':
                        source += 10;
                        break;

                    default:
                        break;
                }
            }

            if (source >= end) {
                break;
            }

            *out++ = *source++;
        } while (source < end);
    }

    *out = '\0';
    return dest;
}

// VERIFY: af1ed3d3 auto
// OFFSET: 0x00530DC0
static int32_t CountFormatStrings(const char* format) {
    if (!format) {
        return 0;
    }

    int32_t length = SStrLen(format);
    bool inFormat = false;
    int32_t count = 0;

    for (int32_t i = 0; i < length; i++) {
        switch (format[i]) {
            case ' ':
            case '#':
            case '$':
            case '+':
            case '-':
            case '.':
            case '0':
            case '1':
            case '2':
            case '3':
            case '4':
            case '5':
            case '6':
            case '7':
            case '8':
            case '9':
                break;

            case '%':
                inFormat = !inFormat;
                break;

            case 'S':
            case 's':
                if (inFormat) {
                    count++;
                    inFormat = false;
                }

                break;

            default:
                if (inFormat) {
                    return -1;
                }

                break;
        }
    }

    return count;
}

// VERIFY: 3d11db98 auto
// OFFSET: 0x00530E90
int32_t BattlenetUI::QSortFriendInviteListByTimeCB(const void* a, const void* b) {
    int32_t time1 = static_cast<const Battlenet::Friends::FriendInvite*>(a)->m_time;
    int32_t time2 = static_cast<const Battlenet::Friends::FriendInvite*>(b)->m_time;

    if (time1 > time2) {
        return -1;
    }

    return time1 < time2;
}

// VERIFY: 5e47b873 auto
// OFFSET: 0x005326D0
void BattlenetUI::SendScriptEvent(uint32_t event, const char* format, ...) {
    va_list args;
    va_start(args, format);

    if (CGGameUI::m_initialized) {
        vFrameScript_SignalEvent(event, format, args);
    }
}

// VERIFY: 0ddbd7df auto
// OFFSET: 0x00532700
int32_t BattlenetUI::FindFriendIndex(uint32_t presenceId) {
    for (uint32_t i = 0; i < BattlenetUI::m_friends.m_count; i++) {
        if (BattlenetUI::m_friends[i].m_presenceID == presenceId) {
            return i;
        }
    }

    return -1;
}

// VERIFY: f5ec582e auto
// OFFSET: 0x00532750
BattlenetUIFriend* BattlenetUI::FindFriend(uint32_t presenceId) {
    for (uint32_t i = 0; i < BattlenetUI::m_friends.m_count; i++) {
        BattlenetUIFriend& entry = BattlenetUI::m_friends[i];

        if (entry.m_presenceID == presenceId) {
            return &entry;
        }
    }

    return nullptr;
}

// VERIFY: 9eaa7f3c auto
// OFFSET: 0x00532800
int32_t BattlenetUI::QSortDisambiguateFriendListCB(const void* a, const void* b) {
    const BattlenetUIFriend* friend1 = static_cast<const BattlenetUIFriend*>(a);
    const BattlenetUIFriend* friend2 = static_cast<const BattlenetUIFriend*>(b);

    int32_t result = SStrCmpUTF8I(friend1->m_givenName.m_data, friend2->m_givenName.m_data, 40);

    if (!result) {
        result = SStrCmpUTF8I(friend1->m_sortSurname.m_data, friend2->m_sortSurname.m_data, 40);

        if (!result) {
            return friend1->m_program - friend2->m_program;
        }
    }

    return result;
}

// VERIFY: 98854ef8 auto
// OFFSET: 0x00532850
void BattlenetUI::SortFriendInviteList() {
    if (!BattlenetUI::m_friendInvites) {
        SErrDisplayAppFatalMessage("", "", 0);
    }

    BSN::Array<Battlenet::Friends::FriendInvite, 100>& invites = BattlenetUI::m_friendInvites->m_data.m_invites;

    if (invites.m_count > 1) {
        qsort(invites.m_data, invites.m_count, sizeof(Battlenet::Friends::FriendInvite), BattlenetUI::QSortFriendInviteListByTimeCB);
    }
}

// VERIFY: 96eab942 auto
// OFFSET: 0x00532890
void BattlenetUI_LeaveRealm() {
    BattlenetUI::m_friendListLoaded = false;
    BattlenetUI::m_friends.m_count = 0;
    BattlenetUI::s_selfRealm = 0;
}

// VERIFY: 1faee593 manual
// OFFSET: 0x005328B0
void BattlenetUI::SetDisconnectedFromBattlenet(bool disconnected) {
    BattlenetUI::SendScriptEvent(SCRIPT_EVENT_BN_DISCONNECTED, "%b", disconnected);

    for (AUTOCOMPLETE_NAMENODE* node = CGAutoCompleteName::m_list.Head(); node;) {
        AUTOCOMPLETE_NAMENODE* next = CGAutoCompleteName::m_list.Next(node);

        if (node->m_presenceId) {
            CGAutoCompleteName::m_list.DeleteNode(node);
        }

        node = next;
    }
}

// VERIFY: 9dde2faf auto
// OFFSET: 0x005328D0
void BattlenetUI::SetBattlenetConnectionRecovered() {
    BattlenetUI::SendScriptEvent(SCRIPT_EVENT_BN_CONNECTED, nullptr);
}

// VERIFY: ad919403 manual
// OFFSET: 0x00533D40
bool BattlenetUI::AddToFriendList(uint32_t presenceId) {
    if (BattlenetUI::FindFriendIndex(presenceId) >= 0) {
        return true;
    }

    BattlenetUIFriend* entry = BattlenetUI::m_friends.New();
    entry->m_presenceID = presenceId;

    Battlenet::Presence::FieldVal accountName = BattlenetAPI::GetPresenceValue(presenceId, BattlenetUI::s_presenceCallbacks[BN_PRESENCE_ACCOUNT_NAME].m_field);

    if (accountName.m_tag == Battlenet::Presence::FIELDVAL_ACCOUNT_NAME) {
        SStrPrintf(entry->m_name.m_data, sizeof(entry->m_name.m_data), FrameScript_GetText("BATTLENET_NAME_FORMAT", -1, GENDER_NOT_APPLICABLE), entry->m_givenName.m_data, entry->m_surname.m_data);
        entry->m_givenName = accountName.m_accountName.m_givenName.m_data;
        entry->m_surname = accountName.m_accountName.m_surname.m_data;
        entry->m_sortSurname = accountName.m_accountName.m_surname.m_data;
    } else {
        entry->m_name = "";
        entry->m_givenName = "";
        entry->m_surname = "";
        entry->m_sortSurname = "";
    }

    Battlenet::Presence::FieldVal program = BattlenetAPI::GetPresenceValue(entry->m_presenceID, BattlenetUI::s_presenceCallbacks[BN_PRESENCE_PROGRAM].m_field);
    entry->m_program = program.m_tag != Battlenet::Presence::FIELDVAL_FOURCC ? 0 : program.m_fourCC.m_value;

    return true;
}

// VERIFY: 1797aa8b auto
// OFFSET: 0x00533F10
int32_t BattlenetUI::UpdateAutoComplete(uint32_t& presenceId, uint32_t flags, int32_t add, const char* name) {
    if (BattlenetAPI::IsSelf(presenceId)) {
        return CGAutoCompleteName::RemoveFlags(presenceId, 0x7FFFFFFF);
    }

    const char* displayName = name;

    if (BattlenetAPI::HasRIDFriendship(presenceId) && !BattlenetAPI::IsRIDFriend(presenceId)) {
        presenceId = BattlenetAPI::GetAccountPresenceId(presenceId);
        BattlenetUIFriend* entry = BattlenetUI::FindFriend(presenceId);

        if (entry) {
            displayName = entry->m_name.m_data;
        }
    }

    int32_t result = CGAutoCompleteName::AddFlags(presenceId, flags, add, displayName);

    if (displayName && *displayName) {
        return CGAutoCompleteName::SetName(presenceId, displayName, true);
    }

    return result;
}

// VERIFY: 4e033cce auto
// OFFSET: 0x00533FA0
uint32_t BattlenetUI::GetSelfRealmID() {
    if (!BattlenetUI::s_selfRealm) {
        Battlenet::Presence::FieldVal toon = BattlenetAPI::GetPresenceValue(BattlenetAPI::GetPresenceIDForCurrentToon(), BattlenetUI::s_presenceCallbacks[BN_PRESENCE_TOON_NAME].m_field);

        if (toon.m_tag == Battlenet::Presence::FIELDVAL_TOON_NAME) {
            BattlenetUI::s_selfRealm = toon.m_toonName.m_realm;
            return BattlenetUI::s_selfRealm;
        }
    }

    return BattlenetUI::s_selfRealm;
}

// VERIFY: 4a0688b2 manual
// OFFSET: 0x00533FF0
int32_t BattlenetUI::QSortFriendListCB(const void* a, const void* b) {
    const BattlenetUIFriend* friend1 = static_cast<const BattlenetUIFriend*>(a);
    const BattlenetUIFriend* friend2 = static_cast<const BattlenetUIFriend*>(b);

    Battlenet::Presence::FieldVal online1 = BattlenetAPI::GetPresenceValue(friend1->m_presenceID, BattlenetUI::s_presenceCallbacks[BN_PRESENCE_ONLINE].m_field);
    Battlenet::Presence::FieldVal online2 = BattlenetAPI::GetPresenceValue(friend2->m_presenceID, BattlenetUI::s_presenceCallbacks[BN_PRESENCE_ONLINE].m_field);

    bool isOnline1 = false;
    bool isOnline2 = false;

    if (online1.m_tag == Battlenet::Presence::FIELDVAL_UNKNOWN_1) {
        isOnline1 = online1.m_bool != 0;
    }

    if (online2.m_tag == Battlenet::Presence::FIELDVAL_UNKNOWN_1) {
        isOnline2 = online2.m_bool != 0;
    }

    if (isOnline1) {
        if (!isOnline2) {
            return -1;
        }
    } else if (isOnline2) {
        return 1;
    }

    return SStrCmpUTF8I(friend1->m_name.m_data, friend2->m_name.m_data, 72);
}

// VERIFY: bea02848 manual
// OFFSET: 0x00534090
void BattlenetUI::DisambiguateFriendList() {
    if (BattlenetUI::m_friends.m_count > 1) {
        qsort(BattlenetUI::m_friends.m_data, BattlenetUI::m_friends.m_count, sizeof(BattlenetUIFriend), BattlenetUI::QSortDisambiguateFriendListCB);
    }

    uint32_t duplicates = 0;

    for (uint32_t i = 0; i < BattlenetUI::m_friends.m_count; i++) {
        if (i != BattlenetUI::m_friends.m_count - 1
            && !SStrCmpUTF8I(BattlenetUI::m_friends[i].m_givenName.m_data, BattlenetUI::m_friends[i + 1].m_givenName.m_data, 40)
            && !SStrCmpUTF8I(BattlenetUI::m_friends[i].m_sortSurname.m_data, BattlenetUI::m_friends[i + 1].m_sortSurname.m_data, 40)) {
            if (++duplicates == 1) {
                BattlenetUI::m_friends[i].m_surname = BattlenetUI::m_friends[i].m_sortSurname;
                BattlenetUI::m_friends[i].m_surname += " 1";
            }

            char suffix[16];
            SStrPrintf(suffix, sizeof(suffix), " %d", duplicates + 1);
            BattlenetUI::m_friends[i + 1].m_surname = BattlenetUI::m_friends[i + 1].m_sortSurname;
            BattlenetUI::m_friends[i + 1].m_surname += suffix;
        } else {
            if (!duplicates) {
                BattlenetUI::m_friends[i].m_surname = BattlenetUI::m_friends[i].m_sortSurname;
            }

            duplicates = 0;
        }

        BattlenetUIFriend& entry = BattlenetUI::m_friends[i];
        SStrPrintf(entry.m_name.m_data, sizeof(entry.m_name.m_data), FrameScript_GetText("BATTLENET_NAME_FORMAT", -1, GENDER_NOT_APPLICABLE), entry.m_givenName.m_data, entry.m_surname.m_data);
    }
}

// VERIFY: f8478297 auto
// OFFSET: 0x005342D0
bool BattlenetUI_IsAvailable() {
    Login* login = ClientServices::LoginConnection();
    return login && login->GetLoginServerType() == LOGIN_SERVER_TYPE_BATTLENET && !login->IsTrialAccount() && BattlenetAPI::IsRIDEnabled() && static_cast<BattlenetLogin*>(login)->IsConnected();
}

// VERIFY: 9732c054 manual
// OFFSET: 0x00534320
void BattlenetUI::Uninit() {
    BattlenetUI::s_initialized = false;

    for (uint32_t i = 0; i < 26; i++) {
        BattlenetAPI::UnregisterEvent(BattlenetUI::s_eventCallbacks[i].m_handle);
        BattlenetUI::s_eventCallbacks[i].m_handle = 0;
    }

    for (uint32_t i = 0; i < NUM_BN_PRESENCE_FIELDS; i++) {
        BattlenetAPI::UnregisterPresenceUpdateCallback(BattlenetUI::s_presenceCallbacks[i].m_handle);
        BattlenetUI::s_presenceCallbacks[i].m_handle = 0;
    }

    if (BattlenetUI::s_inviteToConversationCB) {
        BattlenetUI::s_inviteToConversationCB->DecRef();
        BattlenetUI::s_inviteToConversationCB = nullptr;
    }

    if (BattlenetUI::s_createConversationCB) {
        BattlenetUI::s_createConversationCB->DecRef();
        BattlenetUI::s_createConversationCB = nullptr;
    }

    if (BattlenetUI::s_friendsOfFriendCB) {
        BattlenetUI::s_friendsOfFriendCB->DecRef();
        BattlenetUI::s_friendsOfFriendCB = nullptr;
    }

    if (BattlenetUI::m_friendInvites) {
        BattlenetUI::m_friendInvites->m_data.m_invites.m_count = 0;
        delete BattlenetUI::m_friendInvites;
        BattlenetUI::m_friendInvites = nullptr;
    }

    if (BattlenetUI::s_friendsOfFriend) {
        BattlenetUI::s_friendsOfFriend->m_data.m_friends.m_count = 0;
        delete BattlenetUI::s_friendsOfFriend;
        BattlenetUI::s_friendsOfFriend = nullptr;
    }
}

// VERIFY: 64e9664d manual
// OFFSET: 0x005346F0
int32_t BattlenetUI::BNGetFriendInfoHelper(lua_State* L, uint32_t index) {
    if (index >= BattlenetUI::m_friends.m_count) {
        return 0;
    }

    uint32_t presenceId = BattlenetUI::m_friends.m_data[index].m_presenceID;
    lua_pushnumber(L, presenceId);

    Battlenet::Presence::FieldVal toon = BattlenetAPI::GetPresenceValue(presenceId, BattlenetUI::s_presenceCallbacks[BN_PRESENCE_TOON_NAME].m_field);
    Battlenet::Presence::FieldVal online = BattlenetAPI::GetPresenceValue(presenceId, BattlenetUI::s_presenceCallbacks[BN_PRESENCE_ONLINE].m_field);
    Battlenet::Presence::FieldVal lastOnline = BattlenetAPI::GetPresenceValue(presenceId, BattlenetUI::s_presenceCallbacks[BN_PRESENCE_LAST_ONLINE].m_field);
    Battlenet::Presence::FieldVal afk = BattlenetAPI::GetPresenceValue(presenceId, BattlenetUI::s_presenceCallbacks[BN_PRESENCE_AFK].m_field);
    Battlenet::Presence::FieldVal dnd = BattlenetAPI::GetPresenceValue(presenceId, BattlenetUI::s_presenceCallbacks[BN_PRESENCE_DND].m_field);
    Battlenet::Presence::FieldVal broadcast = BattlenetAPI::GetPresenceValue(presenceId, BattlenetUI::s_presenceCallbacks[BN_PRESENCE_BROADCAST].m_field);
    Battlenet::Presence::FieldVal note = BattlenetAPI::GetPresenceValue(presenceId, BattlenetUI::s_presenceCallbacks[BN_PRESENCE_NOTE].m_field);

    lua_pushstring(L, BattlenetUI::m_friends[index].m_givenName.m_data);
    lua_pushstring(L, BattlenetUI::m_friends[index].m_surname.m_data);

    if (toon.m_tag == Battlenet::Presence::FIELDVAL_TOON_NAME) {
        uint32_t toonId = BattlenetAPI::GetPresenceIDForToon(&toon.m_toonName);
        const char* toonName = BattlenetAPI::GetToonNameForPresenceId(presenceId, false);

        if (!toonName) {
            toonName = toon.Get<Battlenet::Presence::FIELDVAL_TOON_NAME, Battlenet::Toon::FullName>().m_name.m_data;
        }

        lua_pushstring(L, toonName);
        lua_pushnumber(L, toonId);

        BSN::FourCC program = toon.Get<Battlenet::Presence::FIELDVAL_TOON_NAME, Battlenet::Toon::FullName>().m_program;
        program.ToString(BattlenetUI::s_programString, sizeof(BattlenetUI::s_programString));
        lua_pushstring(L, BattlenetUI::s_programString);
    } else {
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
    }

    bool isOnline = false;

    if (online.m_tag == Battlenet::Presence::FIELDVAL_UNKNOWN_1) {
        isOnline = online.m_bool != 0;
    }

    lua_pushboolean(L, isOnline);

    uint32_t lastOnlineTime = 0;

    if (lastOnline.m_tag == Battlenet::Presence::FIELDVAL_INT) {
        lastOnlineTime = lastOnline.m_int;
    }

    lua_pushnumber(L, lastOnlineTime);

    uint8_t isAFK = 0;

    if (afk.m_tag == Battlenet::Presence::FIELDVAL_BOOL) {
        isAFK = afk.m_bool;
    }

    lua_pushboolean(L, isAFK);

    uint8_t isDND = 0;

    if (dnd.m_tag == Battlenet::Presence::FIELDVAL_BOOL) {
        isDND = dnd.m_bool;
    }

    lua_pushboolean(L, isDND);

    if (broadcast.m_tag == Battlenet::Presence::FIELDVAL_STRING) {
        lua_pushstring(L, broadcast.m_string.m_data);
    } else {
        lua_pushnil(L);
    }

    if (note.m_tag == Battlenet::Presence::FIELDVAL_STRING) {
        lua_pushstring(L, note.m_string.m_data);
    } else {
        lua_pushnil(L);
    }

    lua_pushboolean(L, BattlenetAPI::IsRIDFriend(presenceId));

    afk = BattlenetAPI::GetPresenceValue(presenceId, BattlenetUI::s_presenceCallbacks[BN_PRESENCE_BROADCAST_TIME].m_field);
    lua_pushnumber(L, afk.m_tag == Battlenet::Presence::FIELDVAL_INT ? afk.m_int : 0.0);

    return 14;
}

// VERIFY: 51d722d8 manual
// OFFSET: 0x00534B60
int32_t BattlenetUI::BNGetToonInfoHelper(lua_State* L, uint32_t presenceId) {
    lua_pushboolean(L, BattlenetAPI::GetFocusedToon(BattlenetAPI::GetAccountPresenceId(presenceId)) == presenceId);

    Battlenet::Presence::FieldVal toon = BattlenetAPI::GetPresenceValue(presenceId, BattlenetUI::s_presenceCallbacks[BN_PRESENCE_TOON_NAME].m_field);

    if (toon.m_tag == Battlenet::Presence::FIELDVAL_TOON_NAME) {
        const char* toonName = BattlenetAPI::GetToonNameForPresenceId(presenceId, false);

        if (!toonName) {
            toonName = toon.Get<Battlenet::Presence::FIELDVAL_TOON_NAME, Battlenet::Toon::FullName>().m_name.m_data;
        }

        lua_pushstring(L, toonName);

        BSN::FourCC program = toon.Get<Battlenet::Presence::FIELDVAL_TOON_NAME, Battlenet::Toon::FullName>().m_program;
        program.ToString(BattlenetUI::s_programString, sizeof(BattlenetUI::s_programString));
        lua_pushstring(L, BattlenetUI::s_programString);
    } else {
        lua_pushstring(L, "");
        lua_pushstring(L, "");
    }

    Battlenet::Presence::FieldVal realm = BattlenetAPI::GetPresenceValue(presenceId, BattlenetUI::s_presenceCallbacks[BN_PRESENCE_REALM_NAME].m_field);
    lua_pushstring(L, realm.m_tag == Battlenet::Presence::FIELDVAL_STRING ? realm.m_string.m_data : "");

    Battlenet::Presence::FieldVal value = BattlenetAPI::GetPresenceValue(presenceId, BattlenetUI::s_presenceCallbacks[BN_PRESENCE_FACTION].m_field);
    lua_pushnumber(L, value.m_tag == Battlenet::Presence::FIELDVAL_UNKNOWN_1 ? value.m_bool : -1.0);

    Battlenet::Presence::FieldVal race = BattlenetAPI::GetPresenceValue(presenceId, BattlenetUI::s_presenceCallbacks[BN_PRESENCE_RACE].m_field);
    lua_pushstring(L, race.m_tag == Battlenet::Presence::FIELDVAL_STRING ? race.m_string.m_data : "");

    Battlenet::Presence::FieldVal classValue = BattlenetAPI::GetPresenceValue(presenceId, BattlenetUI::s_presenceCallbacks[BN_PRESENCE_CLASS].m_field);
    lua_pushstring(L, classValue.m_tag == Battlenet::Presence::FIELDVAL_STRING ? classValue.m_string.m_data : "");

    Battlenet::Presence::FieldVal guild = BattlenetAPI::GetPresenceValue(presenceId, BattlenetUI::s_presenceCallbacks[BN_PRESENCE_GUILD].m_field);
    lua_pushstring(L, guild.m_tag == Battlenet::Presence::FIELDVAL_STRING ? guild.m_string.m_data : "");

    Battlenet::Presence::FieldVal area = BattlenetAPI::GetPresenceValue(presenceId, BattlenetUI::s_presenceCallbacks[BN_PRESENCE_AREA].m_field);
    lua_pushstring(L, area.m_tag == Battlenet::Presence::FIELDVAL_STRING ? area.m_string.m_data : "");

    value = BattlenetAPI::GetPresenceValue(presenceId, BattlenetUI::s_presenceCallbacks[BN_PRESENCE_LEVEL].m_field);

    if (value.m_tag == Battlenet::Presence::FIELDVAL_UNKNOWN_1) {
        char level[8];
        SStrPrintf(level, sizeof(level), "%u", value.m_bool);
        lua_pushstring(L, level);
    } else {
        lua_pushstring(L, "");
    }

    Battlenet::Presence::FieldVal gameText = BattlenetAPI::GetPresenceValue(presenceId, BattlenetUI::s_presenceCallbacks[BN_PRESENCE_GAME_TEXT].m_field);
    lua_pushstring(L, gameText.m_tag == Battlenet::Presence::FIELDVAL_STRING ? gameText.m_string.m_data : "");

    Battlenet::Presence::FieldVal broadcast = BattlenetAPI::GetPresenceValue(presenceId, BattlenetUI::s_presenceCallbacks[BN_PRESENCE_BROADCAST].m_field);
    lua_pushstring(L, broadcast.m_tag == Battlenet::Presence::FIELDVAL_STRING ? broadcast.m_string.m_data : "");

    value = BattlenetAPI::GetPresenceValue(presenceId, BattlenetUI::s_presenceCallbacks[BN_PRESENCE_BROADCAST_TIME].m_field);
    lua_pushnumber(L, value.m_tag == Battlenet::Presence::FIELDVAL_INT ? value.m_int : 0.0);

    value = BattlenetAPI::GetPresenceValue(presenceId, BattlenetUI::s_presenceCallbacks[BN_PRESENCE_ONLINE].m_field);

    bool isOnline = false;

    if (value.m_tag == Battlenet::Presence::FIELDVAL_UNKNOWN_1) {
        isOnline = value.m_bool != 0;
    }

    lua_pushboolean(L, isOnline);

    return 14;
}

// VERIFY: eb18a89b auto
// OFFSET: 0x00537B90
void BattlenetUI::SelfToonOnlineCB(void* param, int32_t argc, const GeneralFunction::Arg* args) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return;
    }

    uint32_t presenceId = static_cast<uint32_t>(args[0].ToUInt64());
    BattlenetUI::SendScriptEvent(SCRIPT_EVENT_BN_SELF_ONLINE, "%u", presenceId);
    DebugLog("BNUI Self Toon Online, ID %u", presenceId);
}

// VERIFY: 8aafec95 auto
// OFFSET: 0x00537C00
void BattlenetUI::SelfToonOfflineCB(void* param, int32_t argc, const GeneralFunction::Arg* args) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return;
    }

    BattlenetUI::SendScriptEvent(SCRIPT_EVENT_BN_SELF_OFFLINE, nullptr);
    DebugLog("BNUI: Self Toon Offline");
}

// VERIFY: 03c80fe7 auto
// OFFSET: 0x00537C60
const char* BattlenetUI::GetNameForPresenceIdHelper(uint32_t presenceId) {
    uint32_t accountId = presenceId;

    if (BattlenetAPI::HasRIDFriendship(presenceId)) {
        if (!BattlenetAPI::IsRIDFriend(presenceId)) {
            accountId = BattlenetAPI::GetAccountPresenceId(presenceId);
        }

        BattlenetUIFriend* entry = BattlenetUI::FindFriend(accountId);

        if (entry) {
            return entry->m_name.m_data;
        }

        return BattlenetAPI::GetNameForPresenceId(accountId, false);
    }

    if (BattlenetAPI::IsSelf(presenceId)) {
        return BattlenetAPI::GetNameForPresenceId(presenceId, false);
    }

    uint32_t realm = BattlenetUI::GetSelfRealmID();

    if (!realm) {
        return BattlenetAPI::GetNameForPresenceId(presenceId, false);
    }

    Battlenet::Presence::FieldVal toon = BattlenetAPI::GetPresenceValue(presenceId, BattlenetUI::s_presenceCallbacks[BN_PRESENCE_TOON_NAME].m_field);

    if (toon.m_tag != Battlenet::Presence::FIELDVAL_TOON_NAME || (realm == toon.m_toonName.m_realm && toon.m_toonName.m_program.m_value == Battlenet::Program::WOW.m_value)) {
        return BattlenetAPI::GetNameForPresenceId(presenceId, false);
    }

    SStrPrintf(BattlenetUI::s_displayName, sizeof(BattlenetUI::s_displayName), "%s*", BattlenetAPI::GetNameForPresenceId(presenceId, false));
    return BattlenetUI::s_displayName;
}

// VERIFY: e675c286 manual
// OFFSET: 0x00537D40
void BattlenetUI::FriendInviteSentCB::Call(int32_t argc, const GeneralFunction::Arg* args) const {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return;
    }

    UIErrors error = ERR_BN_FRIEND_REQUEST_SENT;
    uint16_t result = static_cast<uint16_t>(args[0].ToUInt64());

    if (result == BN_FRIEND_INVITE_ALREADY) {
        error = ERR_BN_FRIEND_ALREADY;
    } else if (result == BN_FRIEND_INVITE_SELF) {
        error = ERR_BN_FRIEND_SELF;
    } else if (result == BN_FRIEND_INVITE_BLOCKED) {
        error = ERR_BN_FRIEND_BLOCKED;
    }

    CGGameUI::DisplayError(error);

    DebugLog("BNUI: Friend Invite Send Result: %s", result ? "failure" : "success");
}

// VERIFY: 0926afe1 auto
// OFFSET: 0x005EEB70
void BattlenetUI::FriendInviteSentCB::Destroy() const {
}

// VERIFY: 4c0454a7 auto
// OFFSET: 0x005EEB70
void BattlenetUI::IgnoredFieldCB(void* param, int32_t argc, const GeneralFunction::Arg* args) {
}

// VERIFY: 8eee8765 auto
// OFFSET: 0x00537DF0
void BattlenetUI::FriendInviteListInitializedCB(void* param, int32_t argc, const GeneralFunction::Arg* args) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return;
    }

    if (!BattlenetUI::s_initialized || !BattlenetUI::m_friendInvites) {
        SErrDisplayAppFatalMessage("", "", 0);
    }

    BattlenetUI::m_friendInvites->m_data.m_invites.m_count = 0;
    BattlenetUI::m_friendInvites->WalkAndGet(args[0].ToObject());
    BattlenetUI::SortFriendInviteList();
    BattlenetUI::SendScriptEvent(SCRIPT_EVENT_BN_FRIEND_INVITE_LIST_INITIALIZED, "%d", BattlenetUI::m_friendInvites->m_data.m_invites.m_count);

    if (s_cvShowToastFriendRequest && s_cvShowToastFriendRequest->m_intValue) {
        CGChat::AddChatMessage("FRIEND_PENDING", CHAT_MSG_BN_INLINE_TOAST_ALERT, nullptr, 0, nullptr, nullptr, nullptr, WOWGUID(), 0, WOWGUID(), 0, false, nullptr);
    }

    DebugLog("BNUI: Friend Invite List Initialized");
}

// VERIFY: 1fc21d99 auto
// OFFSET: 0x00537F00
void BattlenetUI::FriendInviteAddedCB(void* param, int32_t argc, const GeneralFunction::Arg* args) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return;
    }

    if (!BattlenetUI::s_initialized || !BattlenetUI::m_friendInvites) {
        SErrDisplayAppFatalMessage("", "", 0);
    }

    uint32_t presenceId = static_cast<uint32_t>(args[0].ToUInt64());

    if (!presenceId) {
        SErrDisplayAppFatalMessage("", "", 0);
    }

    Battlenet::Friends::FriendInvite invite = BattlenetAPI::GetFriendInvite(presenceId);

    if (!invite.m_presenceId) {
        SErrDisplayAppFatalMessage("", "", 0);
    }

    *BattlenetUI::m_friendInvites->m_data.m_invites.New() = invite;
    BattlenetUI::SortFriendInviteList();

    Battlenet::Presence::FieldVal onlineTime = BattlenetAPI::GetPresenceValue(BattlenetAPI::GetPresenceIDForCurrentToon(), BattlenetUI::s_presenceCallbacks[BN_PRESENCE_ONLINE_TIME].m_field);

    if (onlineTime.m_tag != Battlenet::Presence::FIELDVAL_INT || invite.m_time < onlineTime.Get<Battlenet::Presence::FIELDVAL_INT, int32_t>()) {
        return;
    }

    BattlenetUI::SendScriptEvent(SCRIPT_EVENT_BN_FRIEND_INVITE_ADDED, "%u", presenceId);

    if (s_cvShowToastFriendRequest && s_cvShowToastFriendRequest->m_intValue) {
        CGChat::AddChatMessage("FRIEND_REQUEST", CHAT_MSG_BN_INLINE_TOAST_ALERT, nullptr, 0, nullptr, nullptr, nullptr, WOWGUID(), 0, WOWGUID(), 0, false, nullptr);
    }

    DebugLog("BNUI: Friend Invite Added. ID %u", presenceId);
}

// VERIFY: 7069b0c1 manual
// OFFSET: 0x00538060
void BattlenetUI::FriendInviteRemovedCB(void* param, int32_t argc, const GeneralFunction::Arg* args) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return;
    }

    uint32_t presenceId;

    if (!BattlenetUI::s_initialized || !BattlenetUI::m_friendInvites || (presenceId = static_cast<uint32_t>(args[0].ToUInt64())) == 0) {
        SErrDisplayAppFatalMessage("", "", 0);
    }

    BSN::Array<Battlenet::Friends::FriendInvite, 100>& invites = BattlenetUI::m_friendInvites->m_data.m_invites;
    int32_t index = 0;

    for (; static_cast<uint32_t>(index) < invites.m_count; index++) {
        if (invites[index].m_presenceId == presenceId) {
            if (index >= 0) {
                invites.Remove(index);
                BattlenetUI::SendScriptEvent(SCRIPT_EVENT_BN_FRIEND_INVITE_REMOVED, "%d%u", index, presenceId);
            }

            break;
        }
    }

    DebugLog("BNUI: Friend Invite Removed. index %d, ID %u", index, presenceId);
}

// VERIFY: 6a08abf9 auto
// OFFSET: 0x00538160
void BattlenetUI::FriendInfoChangedCB(void* param, int32_t argc, const GeneralFunction::Arg* args) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return;
    }

    if (!BattlenetUI::s_initialized) {
        SErrDisplayAppFatalMessage("", "", 0);
    }

    BSN::BSNEncodedObject<Battlenet::Presence::FieldUpdate, Protocol> update(args[0].ToObject());
    const char* name = BattlenetUI::GetNameForPresenceIdHelper(update.m_data.m_presenceId);

    if (update.m_data.m_field == BattlenetUI::s_presenceCallbacks[BN_PRESENCE_ACCOUNT_NAME].m_field) {
        if (!BattlenetAPI::HasRIDFriendship(update.m_data.m_presenceId) || BattlenetAPI::IsRIDFriend(update.m_data.m_presenceId)) {
            CGAutoCompleteName::SetName(update.m_data.m_presenceId, name, true);
        } else {
            CGAutoCompleteName::RemoveFlags(update.m_data.m_presenceId, 0x7FFFFFFF);
        }
    }

    int32_t index = BattlenetUI::FindFriendIndex(update.m_data.m_presenceId);

    if (index >= 0) {
        BattlenetUI::SendScriptEvent(SCRIPT_EVENT_BN_FRIEND_INFO_CHANGED, "%d", index + 1);
    }
}

// VERIFY: 3e8839d1 auto
// OFFSET: 0x00538290
void BattlenetUI::FactionUpdateCB(void* param, int32_t argc, const GeneralFunction::Arg* args) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return;
    }

    BSN::BSNEncodedObject<Battlenet::Presence::FieldUpdate, Protocol> update(args[0].ToObject());

    if (!BattlenetAPI::IsSelf(update.m_data.m_presenceId)) {
        BattlenetUI::UpdateAutoComplete(update.m_data.m_presenceId, AUTOCOMPLETE_FLAG_ONLINE, 0, nullptr);
    }
}

// VERIFY: 63f6b0df auto
// OFFSET: 0x00538320
void BattlenetUI::NewPresenceCB(void* param, int32_t argc, const GeneralFunction::Arg* args) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return;
    }

    if (!BattlenetUI::s_initialized) {
        SErrDisplayAppFatalMessage("", "", 0);
    }

    uint32_t presenceId = static_cast<uint32_t>(args[0].ToUInt64());

    if (!BattlenetUI::m_friendListLoaded) {
        DebugLog("BNUI: New Presence ID %u before Friend List initialized.", presenceId);
        return;
    }

    Battlenet::Presence::FieldVal toon = BattlenetAPI::GetPresenceValue(presenceId, BattlenetUI::s_presenceCallbacks[BN_PRESENCE_TOON_NAME].m_field);

    if (toon.m_tag == Battlenet::Presence::FIELDVAL_TOON_NAME) {
        if (BattlenetAPI::HasRIDFriendship(presenceId)) {
            BattlenetUI::SendScriptEvent(SCRIPT_EVENT_BN_FRIEND_TOON_ONLINE, "%u", presenceId);
            DebugLog("BNUI: >> TOON %s is now ONLINE. ID %u (new presence)", BattlenetUI::GetNameForPresenceIdHelper(presenceId), presenceId);
        } else {
            BattlenetUI::SendScriptEvent(SCRIPT_EVENT_BN_NEW_PRESENCE, "%u%s", presenceId, toon.m_toonName.m_name.m_data);
            DebugLog("BNUI: New Presence ID %u, name %s", presenceId, toon.m_toonName.m_name.m_data);
        }
    } else {
        const char* name = BattlenetUI::GetNameForPresenceIdHelper(presenceId);
        BattlenetUI::SendScriptEvent(SCRIPT_EVENT_BN_NEW_PRESENCE, "%u%s", presenceId, name);
        DebugLog("BNUI: New Non-Toon Presence ID %u, name %s", presenceId, name);
    }
}

// VERIFY: 9bb49d4e auto
// OFFSET: 0x00538460
void BattlenetUI::ToonNameUpdateCB(void* param, int32_t argc, const GeneralFunction::Arg* args) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return;
    }

    if (!BattlenetUI::s_initialized) {
        SErrDisplayAppFatalMessage("", "", 0);
    }

    BSN::BSNEncodedObject<Battlenet::Presence::FieldUpdate, Protocol> update(args[0].ToObject());
    bool friendship = BattlenetAPI::HasRIDFriendship(update.m_data.m_presenceId);

    if (update.m_data.m_value.m_tag == Battlenet::Presence::FIELDVAL_TOON_NAME) {
        BattlenetUI::SendScriptEvent(SCRIPT_EVENT_BN_TOON_NAME_UPDATED, "%u%s%b", update.m_data.m_presenceId, update.m_data.m_value.m_toonName.m_name.m_data, friendship);
        DebugLog("BNUI: Toon Name Updated, %s friend. ID %u, name %s", friendship ? "" : "non", update.m_data.m_presenceId, update.m_data.m_value.m_toonName.m_name.m_data);
    }

    if (!BattlenetAPI::IsSelf(update.m_data.m_presenceId)) {
        BattlenetUI::UpdateAutoComplete(update.m_data.m_presenceId, AUTOCOMPLETE_FLAG_ONLINE, 0, nullptr);
    }
}

// VERIFY: bf4a6401 auto
// OFFSET: 0x00538580
void BattlenetUI::OnlineTimeChangedCB(void* param, int32_t argc, const GeneralFunction::Arg* args) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return;
    }

    if (!BattlenetUI::s_initialized) {
        SErrDisplayAppFatalMessage("", "", 0);
    }

    BSN::BSNEncodedObject<Battlenet::Presence::FieldUpdate, Protocol> update(args[0].ToObject());

    if (BattlenetAPI::IsSelf(update.m_data.m_presenceId) || update.m_data.m_value.m_tag != Battlenet::Presence::FIELDVAL_INT) {
        return;
    }

    int32_t onlineTime = update.m_data.m_value.m_int;
    bool ridFriend = BattlenetAPI::IsRIDFriend(update.m_data.m_presenceId);
    bool cidFriend = BattlenetAPI::IsCIDFriend(update.m_data.m_presenceId);

    if (!ridFriend && !cidFriend) {
        return;
    }

    Battlenet::Presence::FieldVal selfTime = BattlenetAPI::GetPresenceValue(BattlenetAPI::GetPresenceIDForCurrentToon(), BattlenetUI::s_presenceCallbacks[BN_PRESENCE_ONLINE_TIME].m_field);

    if (selfTime.m_tag != Battlenet::Presence::FIELDVAL_INT) {
        return;
    }

    int32_t selfOnlineTime = selfTime.Get<Battlenet::Presence::FIELDVAL_INT, int32_t>();

    if (selfOnlineTime && onlineTime && onlineTime > selfOnlineTime) {
        if (ridFriend) {
            BattlenetUI::SendScriptEvent(SCRIPT_EVENT_BN_FRIEND_ACCOUNT_ONLINE, "%u", update.m_data.m_presenceId);

            if (s_cvShowToastOnline && s_cvShowToastOnline->m_intValue) {
                ChatConversation conversation;
                conversation.m_presenceID = update.m_data.m_presenceId;
                conversation.m_inactive = 1;
                CGChat::AddChatMessage("FRIEND_ONLINE", CHAT_MSG_BN_INLINE_TOAST_ALERT, BattlenetUI::GetNameForPresenceIdHelper(update.m_data.m_presenceId), 0, nullptr, nullptr, nullptr, WOWGUID(), 0, WOWGUID(), 0, false, &conversation);
            }

            DebugLog("BNUI: >> ACCOUNT %s Online Time changed. ID %u", BattlenetUI::GetNameForPresenceIdHelper(update.m_data.m_presenceId), update.m_data.m_presenceId);
        } else if (cidFriend) {
            BattlenetUI::SendScriptEvent(SCRIPT_EVENT_BN_FRIEND_TOON_ONLINE, "%u", update.m_data.m_presenceId);
            DebugLog("BNUI: >> TOON %s is now ONLINE. ID %u", BattlenetUI::GetNameForPresenceIdHelper(update.m_data.m_presenceId), update.m_data.m_presenceId);
        }
    }

    BattlenetUI::SendScriptEvent(SCRIPT_EVENT_BN_FRIEND_INFO_CHANGED, nullptr);
}

// VERIFY: a04df2e0 auto
// OFFSET: 0x00538790
void BattlenetUI::LastOnlineChangedCB(void* param, int32_t argc, const GeneralFunction::Arg* args) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return;
    }

    if (!BattlenetUI::s_initialized) {
        SErrDisplayAppFatalMessage("", "", 0);
    }

    BSN::BSNEncodedObject<Battlenet::Presence::FieldUpdate, Protocol> update(args[0].ToObject());

    if (update.m_data.m_value.m_tag == Battlenet::Presence::FIELDVAL_INT) {
        DebugLog("BNUI: Last Online for ID %u is now %d", update.m_data.m_presenceId, update.m_data.m_value.m_int);
    } else {
        DebugLog("BNUI: Last Online for ID %u changed", update.m_data.m_presenceId);
    }
}

// VERIFY: 6cd97fa7 manual
// OFFSET: 0x00538850
void BattlenetUI::CustomMessageChangedCB(void* param, int32_t argc, const GeneralFunction::Arg* args) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return;
    }

    if (!BattlenetUI::s_initialized) {
        SErrDisplayAppFatalMessage("", "", 0);
    }

    BSN::BSNEncodedObject<Battlenet::Presence::FieldUpdate, Protocol> update(args[0].ToObject());
    uint32_t toonId = BattlenetAPI::GetPresenceIDForCurrentToon();

    Battlenet::Presence::FieldVal value = BattlenetAPI::GetPresenceValue(toonId, BattlenetUI::s_presenceCallbacks[BN_PRESENCE_ONLINE_TIME].m_field);
    int32_t onlineTime = 0;

    if (value.m_tag == Battlenet::Presence::FIELDVAL_INT) {
        onlineTime = value.m_int;
    }

    const char* message = update.m_data.m_value.m_tag == Battlenet::Presence::FIELDVAL_STRING ? update.m_data.m_value.m_string.m_data : "";
    int32_t broadcastTime = 0;

    value = BattlenetAPI::GetPresenceValue(update.m_data.m_presenceId, BattlenetUI::s_presenceCallbacks[BN_PRESENCE_BROADCAST_TIME].m_field);

    if (value.m_tag == Battlenet::Presence::FIELDVAL_INT) {
        broadcastTime = value.m_int;
    }

    char text[512];

    if (toonId != update.m_data.m_presenceId) {
        if (BattlenetAPI::IsRIDFriend(update.m_data.m_presenceId)) {
            if (!onlineTime || broadcastTime < onlineTime) {
                return;
            }

            Battlenet::Presence::FieldVal friendTime = BattlenetAPI::GetPresenceValue(update.m_data.m_presenceId, BattlenetUI::s_presenceCallbacks[BN_PRESENCE_ONLINE_TIME].m_field);

            if (friendTime.m_tag == Battlenet::Presence::FIELDVAL_INT && broadcastTime < friendTime.Get<Battlenet::Presence::FIELDVAL_INT, int32_t>()) {
                return;
            }

            BattlenetUI::SendScriptEvent(SCRIPT_EVENT_BN_CUSTOM_MESSAGE_CHANGED, "%u", update.m_data.m_presenceId);

            if (s_cvShowToastBroadcast && s_cvShowToastBroadcast->m_intValue) {
                FilterChatLinks(message, text, 509);

                ChatConversation conversation;
                conversation.m_presenceID = update.m_data.m_presenceId;
                conversation.m_inactive = 1;
                CGChat::AddChatMessage(text, CHAT_MSG_BN_INLINE_TOAST_BROADCAST, BattlenetUI::GetNameForPresenceIdHelper(update.m_data.m_presenceId), 0, nullptr, nullptr, nullptr, WOWGUID(), 0, WOWGUID(), 0, false, &conversation);
            }
        }

        DebugLog("BNUI: Custom Message Changed");
        return;
    }

    if (onlineTime && broadcastTime >= onlineTime) {
        BattlenetUI::SendScriptEvent(SCRIPT_EVENT_BN_CUSTOM_MESSAGE_CHANGED, nullptr);
        FilterChatLinks(message, text, 509);
        CGChat::AddChatMessage(text, CHAT_MSG_BN_INLINE_TOAST_BROADCAST_INFORM, nullptr, 0, nullptr, nullptr, nullptr, WOWGUID(), 0, WOWGUID(), 0, false, nullptr);
    } else {
        BattlenetUI::SendScriptEvent(SCRIPT_EVENT_BN_CUSTOM_MESSAGE_LOADED, nullptr);
    }
}

// VERIFY: 4b72e85c manual
// OFFSET: 0x00538AB0
void BattlenetUI::ChatWhisperSentCB(void* param, int32_t argc, const GeneralFunction::Arg* args) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return;
    }

    uint32_t presenceId = static_cast<uint32_t>(args[0].ToUInt64());
    const char* message = args[1].ToString();

    if (!message) {
        message = "";
    }

    BattlenetUI::UpdateAutoComplete(presenceId, AUTOCOMPLETE_FLAG_INTERACTED_WITH | AUTOCOMPLETE_FLAG_ONLINE, 1, BattlenetUI::GetNameForPresenceIdHelper(presenceId));

    Battlenet::Presence::FieldVal toon = BattlenetAPI::GetPresenceValue(presenceId, BattlenetUI::s_presenceCallbacks[BN_PRESENCE_TOON_NAME].m_field);
    const char* flags = nullptr;
    Battlenet::Presence::FieldVal afk = BattlenetAPI::GetPresenceValue(presenceId, BattlenetUI::s_presenceCallbacks[BN_PRESENCE_AFK].m_field);
    Battlenet::Presence::FieldVal dnd = BattlenetAPI::GetPresenceValue(presenceId, BattlenetUI::s_presenceCallbacks[BN_PRESENCE_DND].m_field);

    if (afk.m_tag == Battlenet::Presence::FIELDVAL_BOOL && afk.m_bool) {
        flags = "AFK";
    } else if (dnd.m_tag == Battlenet::Presence::FIELDVAL_BOOL && dnd.m_bool) {
        flags = "DND";
    }

    char text[1024];
    FilterChatLinks(message, text, 1021);

    ChatConversation conversation;
    conversation.m_presenceID = presenceId;
    conversation.m_inactive = 1;
    CGChat::AddChatMessage(text, CHAT_MSG_BN_WHISPER_INFORM, BattlenetUI::GetNameForPresenceIdHelper(presenceId), 0, nullptr, nullptr, flags, WOWGUID(), 0, WOWGUID(), 0, false, &conversation);

    DebugLog("BNUI: Whisper Sent to %s, ID %u. %s", toon.m_tag == Battlenet::Presence::FIELDVAL_TOON_NAME ? toon.m_toonName.m_name.m_data : "unknown", presenceId, message);
}

// VERIFY: 869184a5 manual
// OFFSET: 0x00538C40
void BattlenetUI::ChatWhisperReceivedCB(void* param, int32_t argc, const GeneralFunction::Arg* args) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return;
    }

    uint32_t presenceId = static_cast<uint32_t>(args[0].ToUInt64());
    const char* message = args[1].ToString();

    if (!message) {
        message = "";
    }

    BattlenetUI::UpdateAutoComplete(presenceId, AUTOCOMPLETE_FLAG_INTERACTED_WITH | AUTOCOMPLETE_FLAG_ONLINE, 1, BattlenetUI::GetNameForPresenceIdHelper(presenceId));

    Battlenet::Presence::FieldVal toon = BattlenetAPI::GetPresenceValue(presenceId, BattlenetUI::s_presenceCallbacks[BN_PRESENCE_TOON_NAME].m_field);
    const char* flags = nullptr;
    Battlenet::Presence::FieldVal afk = BattlenetAPI::GetPresenceValue(presenceId, BattlenetUI::s_presenceCallbacks[BN_PRESENCE_AFK].m_field);
    Battlenet::Presence::FieldVal dnd = BattlenetAPI::GetPresenceValue(presenceId, BattlenetUI::s_presenceCallbacks[BN_PRESENCE_DND].m_field);

    if (afk.m_tag == Battlenet::Presence::FIELDVAL_BOOL && afk.m_bool) {
        flags = "AFK";
    } else if (dnd.m_tag == Battlenet::Presence::FIELDVAL_BOOL && dnd.m_bool) {
        flags = "DND";
    }

    char text[1024];
    FilterChatLinks(message, text, 1021);

    ChatConversation conversation;
    conversation.m_presenceID = presenceId;
    conversation.m_inactive = 1;
    CGChat::AddChatMessage(text, CHAT_MSG_BN_WHISPER, BattlenetUI::GetNameForPresenceIdHelper(presenceId), 0, nullptr, nullptr, flags, WOWGUID(), 0, WOWGUID(), 0, false, &conversation);

    DebugLog("BNUI: Whisper Received From %s, ID %u. %s", toon.m_tag == Battlenet::Presence::FIELDVAL_TOON_NAME ? toon.m_toonName.m_name.m_data : "unknown", presenceId, message);
}

// VERIFY: 3c7d99a1 manual
// OFFSET: 0x00538DD0
void BattlenetUI::ChatChannelJoinedCB(void* param, int32_t argc, const GeneralFunction::Arg* args) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return;
    }

    uint8_t channel = static_cast<uint8_t>(args[0].ToUInt64());
    CHAT_CHANNEL_TYPE type = static_cast<CHAT_CHANNEL_TYPE>(args[1].ToInt64());

    if (channel >= BattlenetUI::MAX_CHAT_CHANNELS) {
        SErrDisplayAppFatalMessage("", "", 0);
    }

    Battlenet::Chat::MemberList members = BattlenetAPI::GetChatMemberList(channel);
    uint32_t count = members.m_members.m_count;

    for (uint32_t i = 0; i < count; i++) {
        uint32_t presenceId = members.m_members.m_data[i];
        BattlenetUI::UpdateAutoComplete(presenceId, AUTOCOMPLETE_FLAG_INTERACTED_WITH | AUTOCOMPLETE_FLAG_ONLINE, 1, BattlenetUI::GetNameForPresenceIdHelper(presenceId));
    }

    if (type == CHAT_CHANNEL_TYPE_CONVERSATION) {
        ChatConversation conversation;
        conversation.m_presenceID = BattlenetAPI::GetPresenceIDForCurrentAccount();
        conversation.m_index = channel;
        conversation.m_inactive = 0;
        CGChat::AddChatMessage("YOU_JOINED_CONVERSATION", CHAT_MSG_BN_CONVERSATION_NOTICE, BattlenetUI::GetNameForPresenceIdHelper(BattlenetAPI::GetPresenceIDForCurrentAccount()), 0, nullptr, nullptr, nullptr, WOWGUID(), 0, WOWGUID(), 0, false, &conversation);
        BattlenetUI::SendScriptEvent(SCRIPT_EVENT_BN_CHAT_CHANNEL_JOINED, "%d", channel + 1);

        if (s_cvShowToastConversation && s_cvShowToastConversation->m_intValue) {
            uint32_t accountId = BattlenetAPI::GetPresenceIDForCurrentAccount();
            uint32_t toonId = BattlenetAPI::GetPresenceIDForCurrentToon();
            const char* delimiter = FrameScript_GetText("PLAYER_LIST_DELIMITER", -1, GENDER_NOT_APPLICABLE);
            char text[3000];
            bool first = true;

            for (uint32_t i = 0; i < count; i++) {
                uint32_t presenceId = members.m_members.m_data[i];

                if (presenceId != accountId && presenceId != toonId) {
                    if (first) {
                        SStrCopyUTF8(text, BattlenetUI::GetNameForPresenceIdHelper(presenceId), sizeof(text), sizeof(text));
                        first = false;
                    } else {
                        SStrPrintf(text, sizeof(text), "%s%s%s", text, delimiter, BattlenetUI::GetNameForPresenceIdHelper(presenceId));
                    }
                }
            }

            CGChat::AddChatMessage(text, CHAT_MSG_BN_INLINE_TOAST_CONVERSATION, BattlenetUI::GetNameForPresenceIdHelper(BattlenetAPI::GetPresenceIDForCurrentAccount()), 0, nullptr, nullptr, nullptr, WOWGUID(), 0, WOWGUID(), 0, false, &conversation);
        }
    }

    DebugLog("BNUI: Chat Channel Joined. channel %d", channel + 1);
}

// VERIFY: a5450f66 auto
// OFFSET: 0x00539020
void BattlenetUI::ChatChannelLeftCB(void* param, int32_t argc, const GeneralFunction::Arg* args) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return;
    }

    uint8_t channel = static_cast<uint8_t>(args[0].ToUInt64());

    if (channel >= BattlenetUI::MAX_CHAT_CHANNELS) {
        SErrDisplayAppFatalMessage("", "", 0);
    }

    ChatConversation conversation;
    conversation.m_presenceID = BattlenetAPI::GetPresenceIDForCurrentAccount();
    conversation.m_index = channel;
    conversation.m_inactive = 0;
    CGChat::AddChatMessage("YOU_LEFT_CONVERSATION", CHAT_MSG_BN_CONVERSATION_NOTICE, BattlenetUI::GetNameForPresenceIdHelper(BattlenetAPI::GetPresenceIDForCurrentAccount()), 0, nullptr, nullptr, nullptr, WOWGUID(), 0, WOWGUID(), 0, false, &conversation);
    BattlenetUI::SendScriptEvent(SCRIPT_EVENT_BN_CHAT_CHANNEL_LEFT, "%d", channel + 1);
    DebugLog("BNUI: Chat Channel Left. Channel %d", channel + 1);
}

// VERIFY: 169ab59f auto
// OFFSET: 0x00539100
void BattlenetUI::ChatChannelClosedCB(void* param, int32_t argc, const GeneralFunction::Arg* args) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return;
    }

    uint8_t channel = static_cast<uint8_t>(args[0].ToUInt64());
    uint32_t presenceId = static_cast<uint32_t>(args[1].ToUInt64());

    if (channel >= BattlenetUI::MAX_CHAT_CHANNELS) {
        SErrDisplayAppFatalMessage("", "", 0);
    }

    ChatConversation conversation;
    conversation.m_index = channel;
    conversation.m_presenceID = presenceId;
    conversation.m_inactive = 0;
    CGChat::AddChatMessage("CONVERSATION_CONVERTED_TO_WHISPER", CHAT_MSG_BN_CONVERSATION_NOTICE, BattlenetUI::GetNameForPresenceIdHelper(presenceId), 0, nullptr, nullptr, nullptr, WOWGUID(), 0, WOWGUID(), 0, false, &conversation);
    BattlenetUI::SendScriptEvent(SCRIPT_EVENT_BN_CHAT_CHANNEL_CLOSED, "%d%s", channel + 1, BattlenetUI::GetNameForPresenceIdHelper(presenceId));
    DebugLog("BNUI: Chat Channel Closed channel, index %d, remaining ID %u", channel + 1, presenceId);
}

// VERIFY: bbcce2b9 manual
// OFFSET: 0x005391F0
void BattlenetUI::ChatChannelMessageReceivedCB(void* param, int32_t argc, const GeneralFunction::Arg* args) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return;
    }

    uint8_t channel = static_cast<uint8_t>(args[0].ToUInt64());
    uint32_t presenceId = static_cast<uint32_t>(args[1].ToUInt64());
    const char* message = args[2].ToString();

    if (!message) {
        message = "";
    }

    if (channel >= BattlenetUI::MAX_CHAT_CHANNELS) {
        SErrDisplayAppFatalMessage("", "", 0);
    }

    char text[1024];
    FilterChatLinks(message, text, 1021);
    BattlenetUI::UpdateAutoComplete(presenceId, AUTOCOMPLETE_FLAG_INTERACTED_WITH | AUTOCOMPLETE_FLAG_ONLINE, 1, BattlenetUI::GetNameForPresenceIdHelper(presenceId));

    ChatConversation conversation;
    conversation.m_index = channel;
    conversation.m_presenceID = presenceId;
    conversation.m_inactive = 0;
    CGChat::AddChatMessage(text, CHAT_MSG_BN_CONVERSATION, BattlenetUI::GetNameForPresenceIdHelper(presenceId), 0, nullptr, nullptr, nullptr, WOWGUID(), 0, WOWGUID(), 0, false, &conversation);
    DebugLog("BNUI: Chat Channel Message Recieved. channel %d, ID %u, msg: %s", channel + 1, presenceId, message);
}

// VERIFY: 808d4862 auto
// OFFSET: 0x00539320
void BattlenetUI::ChatChannelMessageBlockedCB(void* param, int32_t argc, const GeneralFunction::Arg* args) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return;
    }

    uint8_t channel = static_cast<uint8_t>(args[0].ToUInt64());
    uint32_t presenceId = static_cast<uint32_t>(args[1].ToUInt64());

    if (channel >= BattlenetUI::MAX_CHAT_CHANNELS) {
        SErrDisplayAppFatalMessage("", "", 0);
    }

    BattlenetUI::SendScriptEvent(SCRIPT_EVENT_BN_CHAT_CHANNEL_MESSAGE_BLOCKED, "%d%u", channel + 1, presenceId);
    DebugLog("BNUI: Chat Channel Message Blocked. channel %d, id %u", channel + 1, presenceId);
}

// VERIFY: c2ba753f auto
// OFFSET: 0x005393C0
void BattlenetUI::ChatChannelMemberJoinedCB(void* param, int32_t argc, const GeneralFunction::Arg* args) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return;
    }

    uint8_t channel = static_cast<uint8_t>(args[0].ToUInt64());
    uint32_t presenceId = static_cast<uint32_t>(args[1].ToUInt64());

    if (channel >= BattlenetUI::MAX_CHAT_CHANNELS) {
        SErrDisplayAppFatalMessage("", "", 0);
    }

    BattlenetUI::UpdateAutoComplete(presenceId, AUTOCOMPLETE_FLAG_INTERACTED_WITH | AUTOCOMPLETE_FLAG_ONLINE, 1, BattlenetUI::GetNameForPresenceIdHelper(presenceId));

    ChatConversation conversation;
    conversation.m_index = channel;
    conversation.m_presenceID = presenceId;
    conversation.m_inactive = 0;
    CGChat::AddChatMessage("MEMBER_JOINED", CHAT_MSG_BN_CONVERSATION_NOTICE, BattlenetUI::GetNameForPresenceIdHelper(presenceId), 0, nullptr, nullptr, nullptr, WOWGUID(), 0, WOWGUID(), 0, false, &conversation);
    BattlenetUI::SendScriptEvent(SCRIPT_EVENT_BN_CHAT_CHANNEL_MEMBER_JOINED, "%d%u", channel + 1, presenceId);
    DebugLog("BNUI: Chat Channel Member Joined. channel %d, id %u", channel + 1, presenceId);
}

// VERIFY: 6d58d1f8 auto
// OFFSET: 0x005394D0
void BattlenetUI::ChatChannelMemberLeftCB(void* param, int32_t argc, const GeneralFunction::Arg* args) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return;
    }

    uint8_t channel = static_cast<uint8_t>(args[0].ToUInt64());
    uint32_t presenceId = static_cast<uint32_t>(args[1].ToUInt64());

    if (channel >= BattlenetUI::MAX_CHAT_CHANNELS) {
        SErrDisplayAppFatalMessage("", "", 0);
    }

    ChatConversation conversation;
    conversation.m_index = channel;
    conversation.m_presenceID = presenceId;
    conversation.m_inactive = 0;
    CGChat::AddChatMessage("MEMBER_LEFT", CHAT_MSG_BN_CONVERSATION_NOTICE, BattlenetUI::GetNameForPresenceIdHelper(presenceId), 0, nullptr, nullptr, nullptr, WOWGUID(), 0, WOWGUID(), 0, false, &conversation);
    BattlenetUI::SendScriptEvent(SCRIPT_EVENT_BN_CHAT_CHANNEL_MEMBER_LEFT, "%d%u", channel + 1, presenceId);
    DebugLog("BNUI: Chat Channel Member Left. channel %d, id %u", channel + 1, presenceId);
}

// VERIFY: 6952ac52 auto
// OFFSET: 0x005395C0
void BattlenetUI::ChatChannelMemberUpdatedCB(void* param, int32_t argc, const GeneralFunction::Arg* args) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return;
    }

    uint8_t channel = static_cast<uint8_t>(args[0].ToUInt64());
    uint32_t presenceId = static_cast<uint32_t>(args[1].ToUInt64());

    if (channel >= BattlenetUI::MAX_CHAT_CHANNELS) {
        SErrDisplayAppFatalMessage("", "", 0);
    }

    BattlenetUI::SendScriptEvent(SCRIPT_EVENT_BN_CHAT_CHANNEL_MEMBER_UPDATED, "%d%u", channel + 1, presenceId);
    DebugLog("BNUI: Chat Channel Member Updated. channel %d, id %u", channel + 1, presenceId);
}

// VERIFY: 15d74ce1 auto
// OFFSET: 0x00539660
void BattlenetUI::DisplayError(uint16_t error, uint32_t presenceId) {
    if (!error) {
        return;
    }

    const char* format = BattlenetAPI::GetErrorString(error);

    if (!format) {
        return;
    }

    char text[1024];
    int32_t count = CountFormatStrings(format);

    if (count == 0) {
        SStrCopyUTF8(text, format, sizeof(text), sizeof(text));
    } else if (count == 1) {
        const char* name = BattlenetUI::GetNameForPresenceIdHelper(presenceId);

        if (!name) {
            name = FrameScript_GetText("UNKNOWNOBJECT", -1, GENDER_NOT_APPLICABLE);
        }

        SStrPrintf(text, sizeof(text), format, name);
    } else {
        SStrPrintf(text, sizeof(text), FrameScript_GetText("INTERNAL_STRING_ERROR", -1, GENDER_NOT_APPLICABLE), error);
    }

    CGChat::AddChatMessage(text, CHAT_MSG_SYSTEM, nullptr, 0, nullptr, nullptr, nullptr, WOWGUID(), 0, WOWGUID(), 0, false, nullptr);

    if (error != BN_ERROR_UNKNOWN_318) {
        CGGameUI::AddErrorMessage(text, 0);
    }
}

// VERIFY: 74ed918e manual
// OFFSET: 0x00539770
void BattlenetUI::FriendsOfFriendCB(void* param, int32_t argc, const GeneralFunction::Arg* args) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return;
    }

    if (!BattlenetUI::s_friendsOfFriend) {
        SErrDisplayAppFatalMessage("", "", 0);
    }

    uint16_t error = static_cast<uint16_t>(args[0].ToUInt64());

    if (error) {
        BattlenetUI::DisplayError(error, 0);
        BattlenetUI::SendScriptEvent(SCRIPT_EVENT_BN_REQUEST_FOF_FAILED, nullptr);
        DebugLog("BNUI: FOF info request failed.");
    } else {
        BattlenetUI::s_friendsOfFriend->WalkAndGet(args[1].ToObject());
        BattlenetUI::SendScriptEvent(SCRIPT_EVENT_BN_REQUEST_FOF_SUCCEEDED, nullptr);
        DebugLog("BNUI: Received FOF info for ID %u. %d friends in list", BattlenetUI::s_friendsOfFriend->m_data.m_presenceId, BattlenetUI::s_friendsOfFriend->m_data.m_friends.m_count);
    }
}

// VERIFY: 5ad292f1 auto
// OFFSET: 0x00539850
void BattlenetUI::BlockListInitializedCB(void* param, int32_t argc, const GeneralFunction::Arg* args) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return;
    }

    BattlenetUI::SendScriptEvent(SCRIPT_EVENT_BN_BLOCK_LIST_UPDATED, nullptr);
    DebugLog("BNUI: Block List Initialized");
}

// VERIFY: 40fe5192 auto
// OFFSET: 0x005398B0
void BattlenetUI::BlockAddedCB(void* param, int32_t argc, const GeneralFunction::Arg* args) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return;
    }

    uint32_t presenceId = static_cast<uint32_t>(args[0].ToUInt64());
    BattlenetUI::SendScriptEvent(SCRIPT_EVENT_BN_BLOCK_LIST_UPDATED, nullptr);
    DebugLog("BNUI: Block Added for ID %u", presenceId);
}

// VERIFY: ecddaef1 auto
// OFFSET: 0x00539910
void BattlenetUI::BlockRemovedCB(void* param, int32_t argc, const GeneralFunction::Arg* args) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return;
    }

    uint32_t presenceId = static_cast<uint32_t>(args[0].ToUInt64());
    BattlenetUI::SendScriptEvent(SCRIPT_EVENT_BN_BLOCK_LIST_UPDATED, nullptr);
    DebugLog("BNUI: Block Removed for ID %u", presenceId);
}

// VERIFY: 13cb927d auto
// OFFSET: 0x00539970
void BattlenetUI::SystemMessageCB(void* param, int32_t argc, const GeneralFunction::Arg* args) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return;
    }

    const char* type = "unknown";
    uint32_t value = 0;

    switch (static_cast<uint32_t>(args[0].ToUInt64())) {
        case BN_SYSTEM_MESSAGE_SHUTDOWN_MINUTES:
            type = "shutdown minutes";
            value = static_cast<uint32_t>(args[1].ToUInt64());
            break;

        case BN_SYSTEM_MESSAGE_SHUTDOWN_SECONDS:
            type = "shutdown seconds";
            value = static_cast<uint32_t>(args[1].ToUInt64());
            break;

        case BN_SYSTEM_MESSAGE_SHUTDOWN_NOW:
            type = "shutdown now";
            break;
    }

    BattlenetUI::SendScriptEvent(SCRIPT_EVENT_BN_SYSTEM_MESSAGE, "%s%u", type, value);
    DebugLog("BNUI: SYSTEM MESSAGE RECEIVED: %s %u", type, value);
}

// VERIFY: 2598718e manual
// OFFSET: 0x00539A20
void BattlenetUI::SettingChangedCB(void* param, int32_t argc, const GeneralFunction::Arg* args) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return;
    }

    if (!SStrCmpI(args[1].ToString(), "Chat.ProfanityFilterEnabled", STORM_MAX_STR)) {
        BattlenetUI::SendScriptEvent(SCRIPT_EVENT_BN_MATURE_LANGUAGE_FILTER, "%b", args[2].ToBool() != 0);
    }
}

// VERIFY: 473b1361 manual
// OFFSET: 0x00539AD0
void BattlenetUI::PopulateAutoComplete() {
    uint32_t count = BattlenetUI::m_friends.m_count;

    for (uint32_t i = 0; i < count; i++) {
        uint32_t presenceId = BattlenetUI::m_friends[i].m_presenceID;

        if (!presenceId) {
            SErrDisplayAppFatalMessage("", "", 0);
        }

        const char* name = BattlenetUI::GetNameForPresenceIdHelper(presenceId);
        bool online = false;
        Battlenet::Presence::FieldVal value = BattlenetAPI::GetPresenceValue(presenceId, BattlenetUI::s_presenceCallbacks[BN_PRESENCE_ONLINE].m_field);

        if (value.m_tag == Battlenet::Presence::FIELDVAL_UNKNOWN_1) {
            online = value.m_bool != 0;
        }

        BattlenetUI::UpdateAutoComplete(presenceId, (online ? AUTOCOMPLETE_FLAG_ONLINE : AUTOCOMPLETE_FLAG_NONE) | AUTOCOMPLETE_FLAG_FRIEND, 0, name);
    }

    for (uint8_t channel = 0; channel < BattlenetUI::MAX_CHAT_CHANNELS; channel++) {
        Battlenet::Chat::MemberList members = BattlenetAPI::GetChatMemberList(channel);
        uint32_t memberCount = members.m_members.m_count;

        for (uint32_t i = 0; i < memberCount; i++) {
            uint32_t presenceId = members.m_members.m_data[i];
            BattlenetUI::UpdateAutoComplete(presenceId, AUTOCOMPLETE_FLAG_INTERACTED_WITH | AUTOCOMPLETE_FLAG_ONLINE, 1, BattlenetUI::GetNameForPresenceIdHelper(presenceId));
        }
    }
}

// VERIFY: 63ed8bee manual
// OFFSET: 0x0053A750
void BattlenetUI::FriendListInitializedCB(void* param, int32_t argc, const GeneralFunction::Arg* args) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return;
    }

    BSN::BSNEncodedObject<Battlenet::Friends::FriendList, Protocol> friendList;
    friendList.WalkAndGet(args[0].ToObject());

    BattlenetUI::m_friends.m_count = 0;

    for (uint32_t i = 0; i < friendList.m_data.m_friends.m_count; i++) {
        BattlenetUI::AddToFriendList(friendList.m_data.m_friends.m_data[i]);
    }

    BattlenetUI::DisambiguateFriendList();

    if (BattlenetUI::m_friends.m_count > 1) {
        qsort(BattlenetUI::m_friends.m_data, BattlenetUI::m_friends.m_count, sizeof(BattlenetUIFriend), BattlenetUI::QSortFriendListCB);
    }

    BattlenetUI::m_friendListLoaded = true;

    for (uint32_t i = 0; i < BattlenetUI::m_friends.m_count; i++) {
        BattlenetUI::SendScriptEvent(SCRIPT_EVENT_BN_FRIEND_TOON_ONLINE, "%u", BattlenetUI::m_friends.m_data[i].m_presenceID);
        DebugLog("BNUI: >> TOON %s is now ONLINE. ID %u (friend list initialized)", BattlenetUI::GetNameForPresenceIdHelper(BattlenetUI::m_friends[i].m_presenceID));
    }

    BattlenetUI::PopulateAutoComplete();
    BattlenetUI::SendScriptEvent(SCRIPT_EVENT_BN_FRIEND_LIST_SIZE_CHANGED, nullptr);
    DebugLog("BNUI: Friend List Initialized. Num friends = %d", BattlenetUI::m_friends.m_count);
}

// VERIFY: 07dfe513 auto
// OFFSET: 0x0053A940
void BattlenetUI::FriendAddedCB(void* param, int32_t argc, const GeneralFunction::Arg* args) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return;
    }

    uint32_t presenceId;

    if (!BattlenetUI::s_initialized || (presenceId = static_cast<uint32_t>(args[0].ToUInt64())) == 0) {
        SErrDisplayAppFatalMessage("", "", 0);
    }

    if (BattlenetAPI::IsRIDFriend(presenceId)) {
        BattlenetUI::AddToFriendList(presenceId);
        BattlenetUI::DisambiguateFriendList();

        if (BattlenetUI::m_friends.m_count > 1) {
            qsort(BattlenetUI::m_friends.m_data, BattlenetUI::m_friends.m_count, sizeof(BattlenetUIFriend), BattlenetUI::QSortFriendListCB);
        }

        BattlenetUI::PopulateAutoComplete();
        DebugLog("BNUI: Friend Added. ID = %u", presenceId);
    } else {
        DebugLog("BNUI: Friend Add, %u not friend", presenceId);
    }

    BattlenetUI::SendScriptEvent(SCRIPT_EVENT_BN_FRIEND_LIST_SIZE_CHANGED, nullptr);

    ChatConversation conversation;
    conversation.m_presenceID = presenceId;
    conversation.m_inactive = 1;
    CGChat::AddChatMessage("FRIEND_ADDED", CHAT_MSG_BN_INLINE_TOAST_ALERT, BattlenetUI::GetNameForPresenceIdHelper(presenceId), 0, nullptr, nullptr, nullptr, WOWGUID(), 0, WOWGUID(), 0, false, &conversation);
}

// VERIFY: dda529af auto
// OFFSET: 0x0053AA70
void BattlenetUI::FriendRemovedCB(void* param, int32_t argc, const GeneralFunction::Arg* args) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return;
    }

    uint32_t presenceId;

    if (!BattlenetUI::s_initialized || (presenceId = static_cast<uint32_t>(args[0].ToUInt64())) == 0) {
        SErrDisplayAppFatalMessage("", "", 0);
    }

    int32_t index = BattlenetUI::FindFriendIndex(presenceId);

    if (index < 0) {
        DebugLog("BNUI: Friend Removed: ID % not found", presenceId);
        return;
    }

    BattlenetUI::m_friends.Remove(index);
    DebugLog("BNUI: Friend Removed. Index %d, ID %u", index, presenceId);
    BattlenetUI::DisambiguateFriendList();

    if (BattlenetUI::m_friends.m_count > 1) {
        qsort(BattlenetUI::m_friends.m_data, BattlenetUI::m_friends.m_count, sizeof(BattlenetUIFriend), BattlenetUI::QSortFriendListCB);
    }

    BattlenetUI::PopulateAutoComplete();
    CGAutoCompleteName::RemoveFlags(presenceId, AUTOCOMPLETE_FLAG_FRIEND);
    BattlenetUI::SendScriptEvent(SCRIPT_EVENT_BN_FRIEND_LIST_SIZE_CHANGED, nullptr);

    ChatConversation conversation;
    conversation.m_presenceID = presenceId;
    conversation.m_inactive = 1;
    CGChat::AddChatMessage("FRIEND_REMOVED", CHAT_MSG_BN_INLINE_TOAST_ALERT, BattlenetUI::GetNameForPresenceIdHelper(presenceId), 0, nullptr, nullptr, nullptr, WOWGUID(), 0, WOWGUID(), 0, false, &conversation);
}

// VERIFY: 36078bc2 auto
// OFFSET: 0x0053ABC0
void BattlenetUI::OnlinePresenceChangedCB(void* param, int32_t argc, const GeneralFunction::Arg* args) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return;
    }

    if (!BattlenetUI::s_initialized) {
        SErrDisplayAppFatalMessage("", "", 0);
    }

    BSN::BSNEncodedObject<Battlenet::Presence::FieldUpdate, Protocol> update(args[0].ToObject());
    bool online = false;

    if (update.m_data.m_value.m_tag == Battlenet::Presence::FIELDVAL_UNKNOWN_1) {
        online = update.m_data.m_value.m_bool != 0;
    }

    bool ridFriend = BattlenetAPI::IsRIDFriend(update.m_data.m_presenceId);
    bool cidFriend = BattlenetAPI::IsCIDFriend(update.m_data.m_presenceId);

    BattlenetUI::DisambiguateFriendList();

    if (BattlenetUI::m_friends.m_count > 1) {
        qsort(BattlenetUI::m_friends.m_data, BattlenetUI::m_friends.m_count, sizeof(BattlenetUIFriend), BattlenetUI::QSortFriendListCB);
    }

    if (online) {
        BattlenetUI::UpdateAutoComplete(update.m_data.m_presenceId, AUTOCOMPLETE_FLAG_ONLINE, 0, nullptr);
        BattlenetUI::SendScriptEvent(SCRIPT_EVENT_BN_FRIEND_INFO_CHANGED, nullptr);
        return;
    }

    CGAutoCompleteName::RemoveFlags(update.m_data.m_presenceId, AUTOCOMPLETE_FLAG_ONLINE);

    if (ridFriend) {
        BattlenetUI::SendScriptEvent(SCRIPT_EVENT_BN_FRIEND_ACCOUNT_OFFLINE, "%u", update.m_data.m_presenceId);

        if (s_cvShowToastOffline && s_cvShowToastOffline->m_intValue) {
            ChatConversation conversation;
            conversation.m_presenceID = update.m_data.m_presenceId;
            conversation.m_inactive = 1;
            CGChat::AddChatMessage("FRIEND_OFFLINE", CHAT_MSG_BN_INLINE_TOAST_ALERT, BattlenetUI::GetNameForPresenceIdHelper(update.m_data.m_presenceId), 0, nullptr, nullptr, nullptr, WOWGUID(), 0, WOWGUID(), 0, false, &conversation);
        }

        DebugLog("BNUI: >> ACCOUNT %s is now OFFLINE. ID %u", BattlenetUI::GetNameForPresenceIdHelper(update.m_data.m_presenceId), update.m_data.m_presenceId);
    } else if (cidFriend) {
        BattlenetUI::SendScriptEvent(SCRIPT_EVENT_BN_FRIEND_TOON_OFFLINE, "%u", update.m_data.m_presenceId);
        DebugLog("BNUI: >> TOON %s is now OFFLINE. ID %u", BattlenetUI::GetNameForPresenceIdHelper(update.m_data.m_presenceId), update.m_data.m_presenceId);
    }

    BattlenetUI::SendScriptEvent(SCRIPT_EVENT_BN_FRIEND_INFO_CHANGED, nullptr);
}

// VERIFY: 5c45d117 auto
// OFFSET: 0x0053ADC0
void BattlenetUI::ChatWhisperUndeliverableCB(void* param, int32_t argc, const GeneralFunction::Arg* args) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return;
    }

    uint32_t presenceId = static_cast<uint32_t>(args[0].ToUInt64());
    BattlenetUI::DisplayError(static_cast<uint16_t>(args[1].ToUInt64()), presenceId);
    BattlenetUI::SendScriptEvent(SCRIPT_EVENT_BN_CHAT_WHISPER_UNDELIVERABLE, "%u", presenceId);
}

// VERIFY: 0ef6cc1e manual
// OFFSET: 0x0053AE30
void BattlenetUI::ChatChannelCreateCB(void* param, int32_t argc, const GeneralFunction::Arg* args) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return;
    }

    uint16_t error = static_cast<uint16_t>(args[0].ToUInt64());

    if (error) {
        uint32_t presenceId = 0;

        if (argc >= 2) {
            if (args[1].m_type == GeneralFunction::Arg::TYPE_OBJECT) {
                BSN::BSNEncodedObject<Battlenet::Toon::FullName, Protocol> toon;
                toon.WalkAndGet(args[1].ToObject());
                presenceId = BattlenetAPI::GetPresenceIDForToon(&toon.m_data);
            } else if (args[1].m_type == GeneralFunction::Arg::TYPE_INT || args[1].m_type == GeneralFunction::Arg::TYPE_UINT) {
                presenceId = static_cast<uint32_t>(args[1].ToUInt64());
            }
        }

        BattlenetUI::DisplayError(error, presenceId);
        BattlenetUI::SendScriptEvent(SCRIPT_EVENT_BN_CHAT_CHANNEL_CREATE_FAILED, "%u", presenceId);
        return;
    }

    uint8_t channel = static_cast<uint8_t>(args[1].ToUInt64());

    if (channel >= BattlenetUI::MAX_CHAT_CHANNELS) {
        SErrDisplayAppFatalMessage("", "", 0);
    }

    BattlenetUI::SendScriptEvent(SCRIPT_EVENT_BN_CHAT_CHANNEL_CREATE_SUCCEEDED, "%d", channel + 1);
    DebugLog("BNUI: Chat Channel Create Succeeded. channel = %d", channel + 1);
}

// VERIFY: 70e39278 manual
// OFFSET: 0x0053AF70
void BattlenetUI::ChatChannelInviteCB(void* param, int32_t argc, const GeneralFunction::Arg* args) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return;
    }

    uint16_t error = static_cast<uint16_t>(args[0].ToUInt64());
    BSN::BSNEncodedObject<Battlenet::Toon::FullName, Protocol> toon;
    toon.WalkAndGet(args[1].ToObject());
    uint32_t presenceId = BattlenetAPI::GetPresenceIDForToon(&toon.m_data);
    uint8_t channel = static_cast<uint8_t>(args[2].ToUInt64());

    if (channel >= BattlenetUI::MAX_CHAT_CHANNELS) {
        SErrDisplayAppFatalMessage("", "", 0);
    }

    if (error) {
        BattlenetUI::DisplayError(error, presenceId);
        BattlenetUI::SendScriptEvent(SCRIPT_EVENT_BN_CHAT_CHANNEL_INVITE_FAILED, "%d%u", channel + 1, presenceId);
        DebugLog("BNUI: Chat Channel Invite Failed. channel %d, id %d", channel + 1, presenceId);
    } else {
        BattlenetUI::SendScriptEvent(SCRIPT_EVENT_BN_CHAT_CHANNEL_INVITE_SUCCEEDED, "%d%u", channel + 1, presenceId);
        DebugLog("BNUI: Chat Channel Invite Succeeded. channel %d, id %u", channel + 1, presenceId);
    }
}

// VERIFY: fa26f5b8 auto
// OFFSET: 0x0053B0D0
void BattlenetUI::ChatChannelMessageUndeliverableCB(void* param, int32_t argc, const GeneralFunction::Arg* args) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return;
    }

    uint8_t channel = static_cast<uint8_t>(args[0].ToUInt64());

    if (channel >= BattlenetUI::MAX_CHAT_CHANNELS) {
        SErrDisplayAppFatalMessage("", "", 0);
    }

    BattlenetUI::DisplayError(static_cast<uint16_t>(args[1].ToUInt64()), 0);
    BattlenetUI::SendScriptEvent(SCRIPT_EVENT_BN_CHAT_CHANNEL_MESSAGE_UNDELIVERABLE, "%d", channel + 1);
    DebugLog("BNUI: Chat Channel Message Undeliverable. channel %d", channel + 1);
}

// VERIFY: 1081d8e3 manual
// OFFSET: 0x0053B170
void BattlenetUI::Init() {
    if (!g_tumorManager) {
        return;
    }

    if (BattlenetUI::m_friendInvites) {
        SErrDisplayAppFatalMessage("", "", 0);
    }

    BattlenetUI::m_friendInvites = new (__FILE__, __LINE__) BSN::BSNEncodedObject<Battlenet::Friends::FriendInviteContainer, Protocol>();
    BattlenetUI::s_friendsOfFriend = new (__FILE__, __LINE__) BSN::BSNEncodedObject<Battlenet::Friends::FriendsOfFriendList, Protocol>();

    for (uint32_t i = 0; i < 26; i++) {
        GeneralFunction::SimpleCallback* callback = new (__FILE__, __LINE__) GeneralFunction::SimpleCallback(BattlenetUI::s_eventCallbacks[i].m_func, nullptr);
        BattlenetUI::s_eventCallbacks[i].m_handle = BattlenetAPI::RegisterEvent(BattlenetUI::s_eventCallbacks[i].m_event, callback);

        if (!BattlenetUI::s_eventCallbacks[i].m_handle) {
            SErrDisplayAppFatalMessage("", "", 0);
        }
    }

    for (uint32_t i = 0; i < NUM_BN_PRESENCE_FIELDS; i++) {
        GeneralFunction::SimpleCallback* callback = new (__FILE__, __LINE__) GeneralFunction::SimpleCallback(BattlenetUI::s_presenceCallbacks[i].m_func, nullptr);
        BattlenetUI::s_presenceCallbacks[i].m_handle = BattlenetAPI::RegisterPresenceUpdateCallback(0, BattlenetUI::s_presenceCallbacks[i].m_field, callback);

        if (!BattlenetUI::s_presenceCallbacks[i].m_handle) {
            SErrDisplayAppFatalMessage("", "", 0);
        }
    }

    BattlenetUI::s_createConversationCB = new (__FILE__, __LINE__) GeneralFunction::SimpleCallback(BattlenetUI::ChatChannelCreateCB, nullptr);
    BattlenetUI::s_createConversationCB->IncRef();

    BattlenetUI::s_inviteToConversationCB = new (__FILE__, __LINE__) GeneralFunction::SimpleCallback(BattlenetUI::ChatChannelInviteCB, nullptr);
    BattlenetUI::s_inviteToConversationCB->IncRef();

    BattlenetUI::s_friendsOfFriendCB = new (__FILE__, __LINE__) GeneralFunction::SimpleCallback(BattlenetUI::FriendsOfFriendCB, nullptr);
    BattlenetUI::s_friendsOfFriendCB->IncRef();

    BattlenetUI::s_initialized = true;
    DebugLog("BNUI: Init");
}

// VERIFY: fa7e6db5 auto
// OFFSET: 0x0053B370
void BattlenetUI_EnterRealm() {
    Login* login = ClientServices::LoginConnection();

    if (!login || login->GetLoginServerType() != LOGIN_SERVER_TYPE_BATTLENET || login->IsTrialAccount() || !BattlenetAPI::IsRIDEnabled() || !static_cast<BattlenetLogin*>(login)->IsConnected()) {
        return;
    }

    BattlenetUI::PopulateAutoComplete();

    const char* nameFormat = FrameScript_GetText("BATTLENET_NAME_FORMAT", -1, GENDER_NOT_APPLICABLE);

    if (*nameFormat) {
        BattlenetAPI::SetAccountNameFormatString(nameFormat);
    }
}

// VERIFY: f2fecb1f auto
// OFFSET: 0x00530EC0
static int32_t Script_BNConnected(lua_State* L) {
    Login* login = ClientServices::LoginConnection();
    lua_pushboolean(L, login && login->GetLoginServerType() == LOGIN_SERVER_TYPE_BATTLENET && static_cast<BattlenetLogin*>(login)->IsConnected());
    return 1;
}

// VERIFY: 512bf591 auto
// OFFSET: 0x00530F20
static int32_t Script_IsBNLogin(lua_State* L) {
    Login* login = ClientServices::LoginConnection();
    lua_pushboolean(L, login && login->GetLoginServerType() == LOGIN_SERVER_TYPE_BATTLENET);
    return 1;
}

// VERIFY: 515f5bba manual
// OFFSET: 0x005343F0
static int32_t Script_BNGetInfo(lua_State* L) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return 0;
    }

    uint32_t accountId = BattlenetAPI::GetPresenceIDForCurrentAccount();
    lua_pushnumber(L, accountId);
    DebugLog("BNUI: GetInfo account ID is %u", accountId);

    uint32_t toonId = BattlenetAPI::GetPresenceIDForCurrentToon();
    lua_pushnumber(L, toonId);
    DebugLog("BNUI: GetInfo toon ID is %u", toonId);

    Battlenet::Presence::FieldVal broadcast = BattlenetAPI::GetPresenceValue(toonId, BattlenetUI::s_presenceCallbacks[BN_PRESENCE_BROADCAST].m_field);

    if (broadcast.m_tag == Battlenet::Presence::FIELDVAL_STRING) {
        lua_pushstring(L, broadcast.m_string.m_data);
        DebugLog("BNUI: GetInfo custom message is %s", broadcast.m_string.m_data);
    } else {
        lua_pushnil(L);
        DebugLog("BNUI: GetInfo custom message is <none>");
    }

    Battlenet::Presence::FieldVal value = BattlenetAPI::GetPresenceValue(toonId, BattlenetUI::s_presenceCallbacks[BN_PRESENCE_AFK].m_field);
    uint8_t isAFK = value.m_tag == Battlenet::Presence::FIELDVAL_BOOL ? value.m_bool : 0;
    lua_pushboolean(L, isAFK);
    DebugLog("BNUI: GetInfo AFK is %d", isAFK);

    value = BattlenetAPI::GetPresenceValue(toonId, BattlenetUI::s_presenceCallbacks[BN_PRESENCE_DND].m_field);
    uint8_t isDND = value.m_tag == Battlenet::Presence::FIELDVAL_BOOL ? value.m_bool : 0;
    lua_pushboolean(L, isDND);
    DebugLog("BNUI: GetInfo DND is %d", isDND);

    return 5;
}

// VERIFY: f2a0fb12 manual
// OFFSET: 0x00534590
static int32_t Script_BNGetNumFriends(lua_State* L) {
    if (!BattlenetUI::BNFeaturesEnabled() || !BattlenetUI::m_friendListLoaded) {
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        return 2;
    }

    if (!BattlenetUI_IsAvailable()) {
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        return 2;
    }

    lua_pushnumber(L, BattlenetUI::m_friends.m_count);

    uint32_t online = 0;

    for (uint32_t i = 0; i < BattlenetUI::m_friends.m_count; i++) {
        Battlenet::Presence::FieldVal value = BattlenetAPI::GetPresenceValue(BattlenetUI::m_friends.m_data[i].m_presenceID, BattlenetUI::s_presenceCallbacks[BN_PRESENCE_ONLINE].m_field);

        if (value.m_tag == Battlenet::Presence::FIELDVAL_UNKNOWN_1 && value.m_bool) {
            online++;
        }
    }

    lua_pushnumber(L, online);
    return 2;
}

// VERIFY: ba9e1544 manual
// OFFSET: 0x005349F0
static int32_t Script_BNGetNumFriendToons(lua_State* L) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        lua_pushnumber(L, 0.0);
        return 1;
    }

    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: BNGetNumFriendToons(index)");
    }

    double index;

    if (!BattlenetUI::m_friendListLoaded || (index = lua_tonumber(L, 1), index - 1 >= BattlenetUI::m_friends.m_count)) {
        lua_pushnumber(L, 0.0);
        return 1;
    }

    uint32_t presenceId = BattlenetUI::m_friends[static_cast<uint32_t>(index - 1)].m_presenceID;
    uint32_t numToons = BattlenetAPI::GetNumToons(presenceId);
    uint32_t online = 0;

    for (uint32_t i = 0; i < numToons; i++) {
        Battlenet::Presence::FieldVal value = BattlenetAPI::GetPresenceValue(BattlenetAPI::GetToon(presenceId, i), BattlenetUI::s_presenceCallbacks[BN_PRESENCE_ONLINE].m_field);

        if (value.m_tag == Battlenet::Presence::FIELDVAL_UNKNOWN_1 && value.m_bool) {
            online++;
        }
    }

    lua_pushnumber(L, online);
    DebugLog("BNUI: GetNumFriendToons is %d", online);
    return 1;
}

// VERIFY: 6c9894e6 auto
// OFFSET: 0x00534ED0
static int32_t Script_BNRemoveFriend(lua_State* L) {
    Login* login = ClientServices::LoginConnection();

    if (login && login->GetLoginServerType() == LOGIN_SERVER_TYPE_BATTLENET && !login->IsTrialAccount() && BattlenetAPI::IsRIDEnabled()) {
        if (!lua_isnumber(L, 1)) {
            luaL_error(L, "Usage: BNRemoveFriend(ID)");
        }

        if (BattlenetUI::m_friendListLoaded) {
            BattlenetAPI::RemoveFriend(static_cast<uint32_t>(lua_tonumber(L, 1)));
        }
    }

    return 0;
}

// VERIFY: 6e07b4a2 auto
// OFFSET: 0x00534F80
static int32_t Script_BNSetFriendNote(lua_State* L) {
    Login* login = ClientServices::LoginConnection();

    if (login && login->GetLoginServerType() == LOGIN_SERVER_TYPE_BATTLENET && !login->IsTrialAccount() && BattlenetAPI::IsRIDEnabled()) {
        if (!lua_isnumber(L, 1)) {
            luaL_error(L, "Usage: BNSetFriendNote(ID, noteText)");
        }

        if (BattlenetUI::m_friendListLoaded) {
            if (!lua_isstring(L, 2)) {
                luaL_error(L, "Usage: BNSetFriendNote(ID, noteText)");
            }

            double presenceId = lua_tonumber(L, 1);
            const char* note = lua_tolstring(L, 2, nullptr);

            if (SStrLenUTF8(note) > 255) {
                luaL_error(L, "Friend note text too long, maximum length %d chars", 255);
            }

            BattlenetAPI::SetFriendNote(static_cast<uint32_t>(presenceId), note);
        }
    }

    return 0;
}

// VERIFY: 5f5b8f58 manual
// OFFSET: 0x00535080
static int32_t Script_BNGetNumFriendInvites(lua_State* L) {
    if (!BattlenetUI::BNFeaturesEnabled() || !BattlenetUI::m_friendInvites) {
        lua_pushnumber(L, 0.0);
        return 1;
    }

    if (BattlenetUI_IsAvailable()) {
        uint32_t count = BattlenetUI::m_friendInvites->m_data.m_invites.m_count;
        lua_pushnumber(L, count);
        DebugLog("BNUI: Num friend invites: %d", count);
    } else {
        lua_pushnumber(L, 0.0);
        DebugLog("BNUI: Num friend invites: 0, NOT CONNNECTED");
    }

    return 1;
}

// VERIFY: 0258b95f manual
// OFFSET: 0x00535180
static int32_t Script_BNGetFriendInviteInfo(lua_State* L) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return 0;
    }

    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: BNGetFriendInviteInfo(index)");
    }

    double number = lua_tonumber(L, 1);
    uint32_t index = static_cast<uint32_t>(number - 1);
    BSN::Array<Battlenet::Friends::FriendInvite, 100>& invites = BattlenetUI::m_friendInvites->m_data.m_invites;

    if (index >= invites.m_count) {
        return 0;
    }

    uint32_t presenceId = invites[static_cast<uint32_t>(number - 1)].m_presenceId;

    if (!presenceId) {
        luaL_error(L, "No Friend at index");
    }

    Battlenet::Presence::FieldVal name = BattlenetAPI::GetPresenceValue(presenceId, BattlenetUI::s_presenceCallbacks[BN_PRESENCE_ACCOUNT_NAME].m_field);
    lua_pushnumber(L, presenceId);
    DebugLog("BNUI: Invite Info ID: %u", presenceId);

    if (name.m_tag == Battlenet::Presence::FIELDVAL_ACCOUNT_NAME) {
        const char* givenName = name.Get<Battlenet::Presence::FIELDVAL_ACCOUNT_NAME, Battlenet::Presence::AccountName>().m_givenName.m_data;
        const char* surname = name.Get<Battlenet::Presence::FIELDVAL_ACCOUNT_NAME, Battlenet::Presence::AccountName>().m_surname.m_data;
        lua_pushstring(L, givenName);
        lua_pushstring(L, surname);
        DebugLog("BNUI: Invite Info Account name: %s %s", givenName, surname);
    } else {
        lua_pushnil(L);
        lua_pushnil(L);
    }

    if (invites[index].m_message.m_exists) {
        const char* message = invites[index].m_message.Get().m_data;
        lua_pushstring(L, message);
        DebugLog("BNUI: Invite Info message: %s", message);
    } else {
        lua_pushnil(L);
    }

    int32_t time = invites[index].m_time;
    lua_pushnumber(L, time);
    DebugLog("BNUI: Invite Info time: %d", time);

    return 5;
}

// VERIFY: c1a1acff auto
// OFFSET: 0x00535380
static int32_t Script_BNSendFriendInvite(lua_State* L) {
    Login* login = ClientServices::LoginConnection();

    if (login && login->GetLoginServerType() == LOGIN_SERVER_TYPE_BATTLENET && !login->IsTrialAccount() && BattlenetAPI::IsRIDEnabled()) {
        if (!lua_isstring(L, 1)) {
            luaL_error(L, "Usage: BNSendFriendInvite(text, noteText)");
        }

        const char* text = lua_tolstring(L, 1, nullptr);
        char note[1024];

        if (lua_isstring(L, 2)) {
            const char* noteText = lua_tolstring(L, 2, nullptr);

            if (SStrLenUTF8(noteText) > 255) {
                luaL_error(L, "Invite note text too long, maximum length %d chars", 255);
            }

            if (noteText) {
                FilterChatLinks(noteText, note, 1021);
            } else {
                note[0] = '\0';
            }
        } else {
            note[0] = '\0';
        }

        BattlenetAPI::SendRIDFriendInviteByEmail(text, note, &BattlenetUI::s_friendInviteSentCB);
    }

    return 0;
}

// VERIFY: 93bf8940 auto
// OFFSET: 0x00535490
static int32_t Script_BNSendFriendInviteByID(lua_State* L) {
    Login* login = ClientServices::LoginConnection();

    if (login && login->GetLoginServerType() == LOGIN_SERVER_TYPE_BATTLENET && !login->IsTrialAccount() && BattlenetAPI::IsRIDEnabled()) {
        if (!lua_isstring(L, 1)) {
            luaL_error(L, "Usage: BNSendFriendInviteByID(ID, noteText)");
        }

        double presenceId = lua_tonumber(L, 1);
        char note[1024];

        if (lua_isstring(L, 2)) {
            const char* noteText = lua_tolstring(L, 2, nullptr);

            if (SStrLenUTF8(noteText) > 255) {
                luaL_error(L, "Invite note text too long, maximum length %d chars", 255);
            }

            if (noteText) {
                FilterChatLinks(noteText, note, 1021);
            } else {
                note[0] = '\0';
            }
        } else {
            note[0] = '\0';
        }

        BattlenetAPI::SendRIDFriendInviteByPresenceId(static_cast<uint32_t>(presenceId), note, &BattlenetUI::s_friendInviteSentCB);
    }

    return 0;
}

// VERIFY: 3fea367a auto
// OFFSET: 0x005355C0
static int32_t Script_BNAcceptFriendInvite(lua_State* L) {
    Login* login = ClientServices::LoginConnection();

    if (login && login->GetLoginServerType() == LOGIN_SERVER_TYPE_BATTLENET && !login->IsTrialAccount() && BattlenetAPI::IsRIDEnabled()) {
        if (!lua_isnumber(L, 1)) {
            luaL_error(L, "Usage: BNAcceptFriendInvite(ID)");
        }

        BattlenetAPI::AcceptFriendInvite(static_cast<uint32_t>(lua_tonumber(L, 1)));
    }

    return 0;
}

// VERIFY: 4a1d39b8 auto
// OFFSET: 0x00535660
static int32_t Script_BNDeclineFriendInvite(lua_State* L) {
    Login* login = ClientServices::LoginConnection();

    if (login && login->GetLoginServerType() == LOGIN_SERVER_TYPE_BATTLENET && !login->IsTrialAccount() && BattlenetAPI::IsRIDEnabled()) {
        if (!lua_isnumber(L, 1)) {
            luaL_error(L, "Usage: BNDeclineFriendInvite(ID)");
        }

        BattlenetAPI::DeclineFriendInvite(static_cast<uint32_t>(lua_tonumber(L, 1)));
    }

    return 0;
}

// VERIFY: c0f9de03 auto
// OFFSET: 0x00535700
static int32_t Script_BNReportFriendInvite(lua_State* L) {
    Login* login = ClientServices::LoginConnection();

    if (login && login->GetLoginServerType() == LOGIN_SERVER_TYPE_BATTLENET && !login->IsTrialAccount() && BattlenetAPI::IsRIDEnabled()) {
        if (!lua_isnumber(L, 1)) {
            luaL_error(L, "Usage: BNReportFriendInvite(ID)");
        }

        BattlenetAPI::ReportFriendInvite(static_cast<uint32_t>(lua_tonumber(L, 1)));
    }

    return 0;
}

// VERIFY: 47c2f002 auto
// OFFSET: 0x005357A0
static int32_t Script_BNSetAFK(lua_State* L) {
    Login* login = ClientServices::LoginConnection();

    if (login && login->GetLoginServerType() == LOGIN_SERVER_TYPE_BATTLENET && !login->IsTrialAccount() && BattlenetAPI::IsRIDEnabled()) {
        if (lua_type(L, 1) != LUA_TBOOLEAN) {
            luaL_error(L, "Usage: BNSetAFK(bool)");
        }

        bool afk = lua_toboolean(L, 1) != 0;
        Battlenet::Presence::FieldVal value;
        value.m_tag = 11;
        value.m_bool = afk;
        BattlenetAPI::SetPresenceValue(BattlenetUI::s_presenceCallbacks[BN_PRESENCE_AFK].m_field, &value);
    }

    return 0;
}

// VERIFY: bf638620 auto
// OFFSET: 0x00535860
static int32_t Script_BNSetDND(lua_State* L) {
    Login* login = ClientServices::LoginConnection();

    if (login && login->GetLoginServerType() == LOGIN_SERVER_TYPE_BATTLENET && !login->IsTrialAccount() && BattlenetAPI::IsRIDEnabled()) {
        if (lua_type(L, 1) != LUA_TBOOLEAN) {
            luaL_error(L, "Usage: BNSetDND(bool)");
        }

        bool dnd = lua_toboolean(L, 1) != 0;
        Battlenet::Presence::FieldVal value;
        value.m_tag = 11;
        value.m_bool = dnd;
        BattlenetAPI::SetPresenceValue(BattlenetUI::s_presenceCallbacks[BN_PRESENCE_DND].m_field, &value);
    }

    return 0;
}

// VERIFY: 4af5fdd0 manual
// OFFSET: 0x00535920
static int32_t Script_BNSetCustomMessage(lua_State* L) {
    Login* login = ClientServices::LoginConnection();

    if (login && login->GetLoginServerType() == LOGIN_SERVER_TYPE_BATTLENET && !login->IsTrialAccount() && BattlenetAPI::IsRIDEnabled()) {
        if (!lua_isstring(L, 1)) {
            luaL_error(L, "Usage: BNSetCustomMessage(text)");
        }

        if (++BattlenetUI::s_broadcastCount >= 2) {
            float now = OsGetAsyncTimeSec();

            if (now - BattlenetUI::s_broadcastTime < 3.0) {
                if (BattlenetUI::s_broadcastCount >= 2) {
                    CGGameUI::DisplayError(ERR_BN_BROADCAST_THROTTLE);
                    return 0;
                }
            } else {
                BattlenetUI::s_broadcastTime = now;
                BattlenetUI::s_broadcastCount = 0;
            }
        }

        const char* text = lua_tolstring(L, 1, nullptr);

        if (SStrLenUTF8(text) > 127) {
            luaL_error(L, "Message text too long, maximum length %d chars", 127);
        }

        char message[512];
        FilterChatLinks(text, message, 509);

        Battlenet::Presence::FieldVal value;
        *value.Set<Battlenet::Presence::FIELDVAL_STRING, BSN::String<127>>() = message;
        BattlenetAPI::SetPresenceValue(BattlenetUI::s_presenceCallbacks[BN_PRESENCE_BROADCAST].m_field, &value);
    }

    return 0;
}

// VERIFY: e1af46d8 manual
// OFFSET: 0x00535AA0
static int32_t Script_BNGetCustomMessageTable(lua_State* L) {
    Login* login = ClientServices::LoginConnection();
    uint32_t i = 0;

    if (!login || login->GetLoginServerType() != LOGIN_SERVER_TYPE_BATTLENET || login->IsTrialAccount() || !BattlenetAPI::IsRIDEnabled()) {
        return 0;
    }

    if (lua_type(L, 1) != LUA_TTABLE) {
        luaL_error(L, "Usage: BNGetCustomMessageTable(table)");
    }

    if (!BattlenetUI::m_friendListLoaded) {
        lua_pushnil(L);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        return 3;
    }

    uint32_t online = 0;
    uint32_t offline = 0;

    while (i < BattlenetUI::m_friends.m_count) {
        Battlenet::Presence::FieldVal broadcast = BattlenetAPI::GetPresenceValue(BattlenetUI::m_friends.m_data[i].m_presenceID, BattlenetUI::s_presenceCallbacks[BN_PRESENCE_BROADCAST].m_field);
        uint8_t hasMessage = 0;

        if (broadcast.m_tag == Battlenet::Presence::FIELDVAL_STRING && SStrLenUTF8(broadcast.m_string.m_data)) {
            hasMessage = 1;

            Battlenet::Presence::FieldVal value = BattlenetAPI::GetPresenceValue(BattlenetUI::m_friends[i].m_presenceID, BattlenetUI::s_presenceCallbacks[BN_PRESENCE_ONLINE].m_field);

            if (value.m_tag == Battlenet::Presence::FIELDVAL_UNKNOWN_1 && value.m_bool) {
                online++;
            } else {
                offline++;
            }
        }

        lua_checkstack(L, 2);
        lua_pushnumber(L, ++i);
        lua_pushboolean(L, hasMessage);
        lua_settable(L, -3);
    }

    lua_pushnumber(L, online);
    lua_pushnumber(L, offline);
    return 3;
}

// VERIFY: d3aaf112 auto
// OFFSET: 0x00535C60
static int32_t Script_BNSetFocus(lua_State* L) {
    Login* login = ClientServices::LoginConnection();

    if (login && login->GetLoginServerType() == LOGIN_SERVER_TYPE_BATTLENET && !login->IsTrialAccount() && BattlenetAPI::IsRIDEnabled()) {
        Battlenet::Presence::FieldVal value;
        value.m_tag = 0;
        BattlenetAPI::SetPresenceValue(BattlenetUI::s_presenceCallbacks[BN_PRESENCE_FOCUS].m_field, &value);
    }

    return 0;
}

// VERIFY: a26abed5 manual
// OFFSET: 0x00535CE0
static int32_t Script_BNCreateConversation(lua_State* L) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return 0;
    }

    Battlenet::Toon::FullName first;
    Battlenet::Toon::FullName second;

    if (!BattlenetUI_IsAvailable()) {
        return 0;
    }

    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: BNCreateConversation(id,id)");
    }

    Battlenet::Presence::FieldVal toon = BattlenetAPI::GetPresenceValue(static_cast<uint32_t>(lua_tonumber(L, 1)), BattlenetUI::s_presenceCallbacks[BN_PRESENCE_TOON_NAME].m_field);

    if (toon.m_tag != Battlenet::Presence::FIELDVAL_TOON_NAME) {
        return 0;
    }

    first = toon.m_toonName;

    if (!lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: BNCreateConversation(id,id)");
    }

    toon = BattlenetAPI::GetPresenceValue(static_cast<uint32_t>(lua_tonumber(L, 2)), BattlenetUI::s_presenceCallbacks[BN_PRESENCE_TOON_NAME].m_field);

    if (toon.m_tag != Battlenet::Presence::FIELDVAL_TOON_NAME) {
        return 0;
    }

    second = toon.Get<Battlenet::Presence::FIELDVAL_TOON_NAME, Battlenet::Toon::FullName>();
    BattlenetAPI::CreateChatConversation(&first, &second, BattlenetUI::s_createConversationCB);

    lua_pushboolean(L, 1);
    return 1;
}

// VERIFY: 72a452b9 manual
// OFFSET: 0x00535EB0
static int32_t Script_BNInviteToConversation(lua_State* L) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return 0;
    }

    Battlenet::Toon::FullName toon;

    if (!BattlenetUI_IsAvailable()) {
        return 0;
    }

    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: BNInviteToConversation(channel,id)");
    }

    uint8_t channel = static_cast<uint8_t>(lua_tonumber(L, 1) - 1.0);

    if (channel >= BattlenetUI::MAX_CHAT_CHANNELS) {
        luaL_error(L, "Invalid Channel");
    }

    if (!lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: BNInviteToConversation(channel,id)");
    }

    Battlenet::Presence::FieldVal value = BattlenetAPI::GetPresenceValue(static_cast<uint32_t>(lua_tonumber(L, 2)), BattlenetUI::s_presenceCallbacks[BN_PRESENCE_TOON_NAME].m_field);

    if (value.m_tag != Battlenet::Presence::FIELDVAL_TOON_NAME) {
        return 0;
    }

    toon = value.Get<Battlenet::Presence::FIELDVAL_TOON_NAME, Battlenet::Toon::FullName>();
    BattlenetAPI::SendChatConversationInvite(channel, &toon, BattlenetUI::s_inviteToConversationCB);

    return 0;
}

// VERIFY: f58e7e6b manual
// OFFSET: 0x00536030
static int32_t Script_BNLeaveConversation(lua_State* L) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return 0;
    }

    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: BNLeaveConversation(channel)");
    }

    if (!BattlenetUI_IsAvailable()) {
        return 0;
    }

    double channel = lua_tonumber(L, 1) - 1.0;

    if (channel >= BattlenetUI::MAX_CHAT_CHANNELS) {
        luaL_error(L, "Invalid Channel");
    }

    BattlenetAPI::LeaveChatConversation(static_cast<uint8_t>(channel));
    return 0;
}

// VERIFY: 626f8a47 auto
// OFFSET: 0x00536110
static int32_t Script_BNSendConversationMessage(lua_State* L) {
    Login* login = ClientServices::LoginConnection();

    if (login && login->GetLoginServerType() == LOGIN_SERVER_TYPE_BATTLENET && !login->IsTrialAccount() && BattlenetAPI::IsRIDEnabled()) {
        if (!lua_isnumber(L, 1) || !lua_isstring(L, 2)) {
            luaL_error(L, "Usage: BNSendConversationMessage(channel,text)");
        }

        if (BattlenetUI_IsAvailable()) {
            int32_t channelNumber = static_cast<int32_t>(lua_tonumber(L, 1) - 1.0);
            uint8_t channel = channelNumber;
            const char* text = lua_tolstring(L, 2, nullptr);
            char message[1026];
            FilterChatLinks(text, message, 1021);

            if (channel >= BattlenetUI::MAX_CHAT_CHANNELS) {
                luaL_error(L, "Invalid Channel");
            }

            BattlenetAPI::SendChatMessage(channelNumber, message);
        }
    }

    return 0;
}

// VERIFY: 84553829 manual
// OFFSET: 0x00536220
static int32_t Script_BNGetNumConversationMembers(lua_State* L) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        lua_pushnumber(L, 0.0);
        return 1;
    }

    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: BNGetNumConversationMembers(channel)");
    }

    double count;

    if (BattlenetUI_IsAvailable()) {
        int32_t channel = static_cast<int32_t>(lua_tonumber(L, 1) - 1.0);

        if (static_cast<uint8_t>(channel) >= 6) {
            luaL_error(L, "Invalid Channel");
        }

        count = BattlenetAPI::GetNumChatMembers(channel);
    } else {
        count = 0.0;
    }

    lua_pushnumber(L, count);
    return 1;
}

// VERIFY: 7432c6ae manual
// OFFSET: 0x00536330
static int32_t Script_BNGetConversationInfo(lua_State* L) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return 0;
    }

    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: BNGetConversationInfo(channel)");
    }

    double channel = lua_tonumber(L, 1) - 1.0;

    if (BattlenetAPI::GetChatChannelType(static_cast<uint8_t>(channel)) == BattlenetUI::CHAT_CHANNEL_TYPE_CONVERSATION) {
        lua_pushstring(L, "conversation");
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: 3cb99631 manual
// OFFSET: 0x00536400
static int32_t Script_BNGetNumBlocked(lua_State* L) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        lua_pushnumber(L, 0.0);
        return 1;
    }

    if (!BattlenetUI_IsAvailable()) {
        lua_pushnumber(L, 0.0);
        DebugLog("BNUI: Num Blocked is 0. NOT CONNECTED");
        return 1;
    }

    Battlenet::Presence::BlockList blockList = BattlenetAPI::GetBlockList();
    lua_pushnumber(L, blockList.m_accounts.m_count);
    DebugLog("BNUI: Num Blocked is %d", blockList.m_accounts.m_count);
    return 1;
}

// VERIFY: e9831e9e auto
// OFFSET: 0x005364E0
static int32_t Script_BNIsBlocked(lua_State* L) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return 0;
    }

    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: BNIsBlocked(ID)");
    }

    uint32_t presenceId = static_cast<uint32_t>(lua_tonumber(L, 1));
    bool blocked = BattlenetAPI::IsRIDBlock(presenceId);
    lua_pushboolean(L, blocked);
    DebugLog("BNUI: Is Blocked for ID %u %s", presenceId, blocked ? "true" : "false");

    return 1;
}

// VERIFY: ede7e82b auto
// OFFSET: 0x005365B0
static int32_t Script_BNSetBlocked(lua_State* L) {
    Login* login = ClientServices::LoginConnection();

    if (login && login->GetLoginServerType() == LOGIN_SERVER_TYPE_BATTLENET && !login->IsTrialAccount() && BattlenetAPI::IsRIDEnabled()) {
        if (!lua_isnumber(L, 1) || lua_type(L, 2) != LUA_TBOOLEAN) {
            luaL_error(L, "Usage: BNSetBlocked(ID, true/false)");
        }

        uint32_t presenceId = static_cast<uint32_t>(lua_tonumber(L, 1));

        if (lua_toboolean(L, 2)) {
            BattlenetAPI::AddRIDBlock(presenceId);
            DebugLog("BNUI: Adding block for ID %u", presenceId);
            return 0;
        }

        BattlenetAPI::RemoveRIDBlock(presenceId);
        DebugLog("BNUI: Removing block for ID %u", presenceId);
    }

    return 0;
}

// VERIFY: a99f894a manual
// OFFSET: 0x005366A0
static int32_t Script_BNSetSelectedBlock(lua_State* L) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return 0;
    }

    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: BNSetSelectedBlock(index)");
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    Battlenet::Presence::BlockList blockList = BattlenetAPI::GetBlockList();

    if (index >= blockList.m_accounts.m_count) {
        luaL_error(L, "Block index %d too large, only %d blocked.", index + 1, blockList.m_accounts.m_count);
    }

    uint32_t presenceId = blockList.m_accounts.m_data[index];

    if (!presenceId) {
        SErrDisplayAppFatalMessage("", "", 0);
    }

    BattlenetUI::s_selectedBlock = presenceId;
    return 0;
}

// VERIFY: 4ec1f3a8 manual
// OFFSET: 0x00536790
static int32_t Script_BNGetSelectedBlock(lua_State* L) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        lua_pushnumber(L, 0.0);
        return 1;
    }

    if (BattlenetUI::s_selectedBlock) {
        Battlenet::Presence::BlockList blockList = BattlenetAPI::GetBlockList();

        for (uint32_t i = 0; i < blockList.m_accounts.m_count; i++) {
            if (blockList.m_accounts.m_data[i] == BattlenetUI::s_selectedBlock) {
                lua_pushnumber(L, i + 1);
                return 1;
            }
        }
    }

    lua_pushnumber(L, 0.0);
    return 1;
}

// VERIFY: 3d19868a manual
// OFFSET: 0x00536890
static int32_t Script_BNGetNumBlockedToons(lua_State* L) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        lua_pushnumber(L, 0.0);
        return 1;
    }

    if (!BattlenetUI_IsAvailable()) {
        lua_pushnumber(L, 0.0);
        DebugLog("BNUI: Num Blocked toons is 0. NOT CONNECTED");
        return 1;
    }

    Battlenet::Presence::BlockList blockList = BattlenetAPI::GetBlockList();
    lua_pushnumber(L, blockList.m_toons.m_count);
    DebugLog("BNUI: Num Blocked toons is %d", blockList.m_toons.m_count);
    return 1;
}

// VERIFY: fa351982 manual
// OFFSET: 0x00536970
static int32_t Script_BNGetBlockedToonInfo(lua_State* L) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return 0;
    }

    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: BNGetBlockedToonInfo(index)");
    }

    Battlenet::Presence::BlockList blockList = BattlenetAPI::GetBlockList();
    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1) - 1.0);

    if (index >= blockList.m_toons.m_count) {
        luaL_error(L, "Invalid Index");
    }

    uint32_t presenceId = blockList.m_toons.m_data[index];
    lua_pushnumber(L, presenceId);

    const char* name = BattlenetAPI::GetExactNameForPresenceId(presenceId, false);
    lua_pushstring(L, name);
    DebugLog("BNUI: Blocked Toon info. index %d, ID %u, name: %s", index + 1, presenceId, name);

    return 2;
}

// VERIFY: b9dcb576 auto
// OFFSET: 0x00536A90
static int32_t Script_BNIsToonBlocked(lua_State* L) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return 0;
    }

    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: BNIsToonBlocked(ID)");
    }

    uint32_t presenceId = static_cast<uint32_t>(lua_tonumber(L, 1));
    bool blocked = BattlenetAPI::IsCIDBlock(presenceId);
    lua_pushboolean(L, blocked);
    DebugLog("BNUI: Is Toon Blocked for ID %u %s", presenceId, blocked ? "true" : "false");

    return 1;
}

// VERIFY: a38c9f58 auto
// OFFSET: 0x00536B60
static int32_t Script_BNSetToonBlocked(lua_State* L) {
    Login* login = ClientServices::LoginConnection();

    if (login && login->GetLoginServerType() == LOGIN_SERVER_TYPE_BATTLENET && !login->IsTrialAccount() && BattlenetAPI::IsRIDEnabled()) {
        if (!lua_isnumber(L, 1) || lua_type(L, 2) != LUA_TBOOLEAN) {
            luaL_error(L, "Usage: BNSetToonBlocked(ID, true/false)");
        }

        uint32_t presenceId = static_cast<uint32_t>(lua_tonumber(L, 1));

        if (lua_toboolean(L, 2)) {
            BattlenetAPI::AddCIDBlock(presenceId);
            DebugLog("BNUI: Adding block for toon ID %u", presenceId);
            return 0;
        }

        BattlenetAPI::RemoveCIDBlock(presenceId);
        DebugLog("BNUI: Removing block for toon ID %u", presenceId);
    }

    return 0;
}

// VERIFY: ae48a591 manual
// OFFSET: 0x00536C50
static int32_t Script_BNSetSelectedToonBlock(lua_State* L) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return 0;
    }

    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: BNSetSelectedToonBlock(index)");
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    Battlenet::Presence::BlockList blockList = BattlenetAPI::GetBlockList();

    if (index >= blockList.m_toons.m_count) {
        luaL_error(L, "Toon Block index %d too large, only %d blocked.", index + 1, blockList.m_toons.m_count);
    }

    uint32_t presenceId = blockList.m_toons.m_data[index];

    if (!presenceId) {
        SErrDisplayAppFatalMessage("", "", 0);
    }

    BattlenetUI::s_selectedToonBlock = presenceId;
    return 0;
}

// VERIFY: 7ac120a9 manual
// OFFSET: 0x00536D40
static int32_t Script_BNGetSelectedToonBlock(lua_State* L) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        lua_pushnumber(L, 0.0);
        return 1;
    }

    if (BattlenetUI::s_selectedToonBlock) {
        Battlenet::Presence::BlockList blockList = BattlenetAPI::GetBlockList();

        for (uint32_t i = 0; i < blockList.m_toons.m_count; i++) {
            if (blockList.m_toons.m_data[i] == BattlenetUI::s_selectedToonBlock) {
                lua_pushnumber(L, i + 1);
                return 1;
            }
        }
    }

    lua_pushnumber(L, 0.0);
    return 1;
}

// VERIFY: 3d16158e manual
// OFFSET: 0x00536E40
static int32_t Script_BNReportPlayer(lua_State* L) {
    Login* login = ClientServices::LoginConnection();

    if (login && login->GetLoginServerType() == LOGIN_SERVER_TYPE_BATTLENET && !login->IsTrialAccount() && BattlenetAPI::IsRIDEnabled()) {
        if (!lua_isnumber(L, 1) || !lua_isstring(L, 2)) {
            luaL_error(L, "Usage: BNReportPlayer(ID,typeText,note)");
        }

        const char* type = lua_tolstring(L, 2, nullptr);
        const char* note = nullptr;

        if (lua_isstring(L, 3)) {
            note = lua_tolstring(L, 3, nullptr);

            if (SStrLenUTF8(note, 509) > 127) {
                luaL_error(L, "Report note is too long.");
            }
        }

        int32_t reason;

        if (!SStrCmpI(type, "SPAM", STORM_MAX_STR)) {
            reason = BattlenetAPI::REPORT_REASON_SPAM;
        } else if (!SStrCmpI(type, "ABUSE", STORM_MAX_STR)) {
            reason = BattlenetAPI::REPORT_REASON_ABUSE;
        } else if (!SStrCmpI(type, "THREAT", STORM_MAX_STR)) {
            reason = BattlenetAPI::REPORT_REASON_THREAT;
        } else {
            if (SStrCmpI(type, "NAME", STORM_MAX_STR)) {
                luaL_error(L, "Unknown Reason");
            }

            reason = BattlenetAPI::REPORT_REASON_NAME;
        }

        if (!BattlenetAPI::ReportPlayer(static_cast<uint32_t>(lua_tonumber(L, 1)), reason, note)) {
            CGChat::AddChatMessage(FrameScript_GetText("BNET_REPORT_SENT", -1, GENDER_NOT_APPLICABLE), CHAT_MSG_SYSTEM, nullptr, 0, nullptr, nullptr, nullptr, WOWGUID(), 0, WOWGUID(), 0, false, nullptr);
        }
    }

    return 0;
}

// VERIFY: 32894792 auto
// OFFSET: 0x00537010
static int32_t Script_BNFeaturesEnabledAndConnected(lua_State* L) {
    Login* login = ClientServices::LoginConnection();
    lua_pushboolean(L, login && login->GetLoginServerType() == LOGIN_SERVER_TYPE_BATTLENET && !login->IsTrialAccount() && BattlenetAPI::IsRIDEnabled() && static_cast<BattlenetLogin*>(login)->IsConnected());
    return 1;
}

// VERIFY: ed1e6ea4 auto
// OFFSET: 0x00537070
static int32_t Script_BNFeaturesEnabled(lua_State* L) {
    lua_pushboolean(L, BattlenetUI::BNFeaturesEnabled());
    return 1;
}

// VERIFY: 3eed4bc9 manual
// OFFSET: 0x005370D0
static int32_t Script_BNGetNumFOF(lua_State* L) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return 0;
    }

    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: BNGetNumFOF(ID,mutual,non)");
    }

    double presenceId = lua_tonumber(L, 1);
    Battlenet::Friends::FriendsOfFriendList& list = BattlenetUI::s_friendsOfFriend->m_data;

    if (presenceId != list.m_presenceId) {
        DebugLog("BNUI: BNGetNumFOF requested for ID %u. Current FOF ID is %u. Num FOF is %d", presenceId, list.m_presenceId, list.m_friends.m_count);
        luaL_error(L, "Incorrect ID");
    }

    uint32_t mutual = 0;
    uint32_t nonMutual = 0;

    for (uint32_t i = 0; i < list.m_friends.m_count; i++) {
        if (!BattlenetAPI::IsSelf(list.m_friends.m_data[i])) {
            if (BattlenetAPI::IsRIDFriend(list.m_friends[i])) {
                mutual++;
            } else {
                nonMutual++;
            }
        }
    }

    lua_pushnumber(L, mutual);
    lua_pushnumber(L, nonMutual);
    DebugLog("BNUI: BNGetNumFOF is %d mutual, %d non-mutual", mutual, nonMutual);

    return 2;
}

// VERIFY: c5215d9a manual
// OFFSET: 0x00537240
static int32_t Script_BNGetFOFInfo(lua_State* L) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return 0;
    }

    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 4)) {
        luaL_error(L, "Usage: BNGetFOFInfo(ID, mutual, non, index)");
    }

    uint32_t presenceId = static_cast<uint32_t>(lua_tonumber(L, 1));
    Battlenet::Friends::FriendsOfFriendList& list = BattlenetUI::s_friendsOfFriend->m_data;

    if (presenceId != list.m_presenceId) {
        luaL_error(L, "Incorrect ID");
    }

    int32_t mutual = lua_toboolean(L, 2);
    int32_t nonMutual = lua_toboolean(L, 3);
    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 4)) - 1;

    if (!mutual && !nonMutual) {
        luaL_error(L, "Must select mutual and/or non.");
    }

    uint32_t current = 0;
    uint8_t isMutual = 0;
    uint32_t i;

    for (i = 0; i < list.m_friends.m_count; i++) {
        if (BattlenetAPI::IsSelf(list.m_friends.m_data[i])) {
            continue;
        }

        if (BattlenetAPI::IsRIDFriend(list.m_friends[i])) {
            if (mutual) {
                if (current == index) {
                    isMutual = 1;
                    break;
                }

                current++;
            }
        } else if (nonMutual) {
            if (current == index) {
                break;
            }

            current++;
        }
    }

    if (i >= list.m_friends.m_count) {
        luaL_error(L, "No friend at that index.");
    }

    uint32_t friendId = list.m_friends[i];
    lua_pushnumber(L, friendId);

    const char* givenName = "none";
    const char* surname = "none";
    Battlenet::Presence::FieldVal name = BattlenetAPI::GetPresenceValue(friendId, BattlenetUI::s_presenceCallbacks[BN_PRESENCE_ACCOUNT_NAME].m_field);

    if (name.m_tag == Battlenet::Presence::FIELDVAL_ACCOUNT_NAME) {
        givenName = name.m_accountName.m_givenName.m_data;
        surname = name.m_accountName.m_surname.m_data;
        lua_pushstring(L, givenName);
        lua_pushstring(L, surname);
    } else {
        lua_pushnil(L);
        lua_pushnil(L);
    }

    lua_pushboolean(L, isMutual);
    DebugLog("BNUI: BNGetFOFInfo for ID %u index %d is ID %u, Acct name %s %s % mutual friend.", presenceId, index + 1, friendId, givenName, surname, isMutual ? "Is" : "Is not");

    return 4;
}

// VERIFY: 27fc51cd manual
// OFFSET: 0x00537510
static int32_t Script_BNSetSelectedFriend(lua_State* L) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return 0;
    }

    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: BNSetSelectedFriend(index)");
    }

    if (!BattlenetUI::m_friendListLoaded) {
        return 0;
    }

    double index = lua_tonumber(L, 1);

    if (index - 1 >= BattlenetUI::m_friends.m_count) {
        luaL_error(L, "Friend index %d too large, only %d friends.", index, BattlenetUI::m_friends.m_count);
    }

    uint32_t presenceId = BattlenetUI::m_friends[static_cast<uint32_t>(index - 1)].m_presenceID;

    if (!presenceId) {
        SErrDisplayAppFatalMessage("", "", 0);
    }

    BattlenetUI::s_selectedFriend = presenceId;
    return 0;
}

// VERIFY: e95ac14a auto
// OFFSET: 0x00537600
static int32_t Script_BNGetSelectedFriend(lua_State* L) {
    Login* login = ClientServices::LoginConnection();

    if (login && login->GetLoginServerType() == LOGIN_SERVER_TYPE_BATTLENET && !login->IsTrialAccount() && BattlenetAPI::IsRIDEnabled() && BattlenetUI::m_friendListLoaded && BattlenetUI::s_selectedFriend) {
        int32_t index = BattlenetUI::FindFriendIndex(BattlenetUI::s_selectedFriend);

        if (index < 0) {
            lua_pushnumber(L, 0.0);
        } else {
            lua_pushnumber(L, index + 1);
        }

        return 1;
    }

    lua_pushnumber(L, 0.0);
    return 1;
}

// VERIFY: 4582bd29 manual
// OFFSET: 0x005376C0
static int32_t Script_BNSetMatureLanguageFilter(lua_State* L) {
    Login* login = ClientServices::LoginConnection();

    if (login && login->GetLoginServerType() == LOGIN_SERVER_TYPE_BATTLENET && !login->IsTrialAccount() && BattlenetAPI::IsRIDEnabled()) {
        if (lua_type(L, 1) != LUA_TBOOLEAN) {
            luaL_error(L, "Usage: BNSetMatureLanguageFilter(true/false)");
        }

        if (!BattlenetUI_IsAvailable()) {
            luaL_error(L, "not connected to Battle.net");
        }

        int32_t enabled = lua_toboolean(L, 1);
        GeneralFunction::Arg value;
        value = static_cast<int64_t>(enabled);
        BattlenetAPI::SetSetting("Chat.ProfanityFilterEnabled", value, true);
        DebugLog("BNUI: Set mature language filter %s", enabled ? "on" : "off");
    }

    return 0;
}

// VERIFY: 197ffe0c manual
// OFFSET: 0x005377C0
static int32_t Script_BNGetMatureLanguageFilter(lua_State* L) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return 0;
    }

    if (!BattlenetUI_IsAvailable()) {
        luaL_error(L, "not connected to Battle.net");
    }

    GeneralFunction::Arg setting = BattlenetAPI::GetSetting("Chat.ProfanityFilterEnabled");
    bool enabled = setting.ToBool();
    DebugLog("BNUI: mature language filter is %s", enabled ? "on" : "off");
    lua_pushboolean(L, enabled);

    return 1;
}

// VERIFY: a2d38f77 auto
// OFFSET: 0x005378A0
static int32_t Script_BNIsSelf(lua_State* L) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return 0;
    }

    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: BNIsSelf(presenceID)");
    }

    lua_pushboolean(L, BattlenetAPI::IsSelf(static_cast<uint32_t>(lua_tonumber(L, 1))));
    return 1;
}

// VERIFY: 216d7baa auto
// OFFSET: 0x00537950
static int32_t Script_BNIsFriend(lua_State* L) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return 0;
    }

    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: BNIsFriend(presenceID)");
    }

    lua_pushboolean(L, BattlenetAPI::HasRIDFriendship(static_cast<uint32_t>(lua_tonumber(L, 1))));
    return 1;
}

// VERIFY: 2e29ab78 auto
// OFFSET: 0x00537A00
static int32_t Script_BNGetMaxPlayersInConversation(lua_State* L) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return 0;
    }

    lua_pushnumber(L, 12.0);
    return 1;
}

// VERIFY: ea8efcda manual
// OFFSET: 0x00539BF0
static int32_t Script_BNGetFriendInfo(lua_State* L) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return 0;
    }

    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: BNGetFriendInfo(index)");
    }

    if (!BattlenetUI::m_friendListLoaded) {
        return 0;
    }

    double index = lua_tonumber(L, 1);

    if (index - 1 >= BattlenetUI::m_friends.m_count) {
        luaL_error(L, "Friend index %d too large, only %d friends.", index, BattlenetUI::m_friends.m_count);
    }

    return BattlenetUI::BNGetFriendInfoHelper(L, static_cast<uint32_t>(index - 1));
}

// VERIFY: 9d2f21a7 auto
// OFFSET: 0x00539CC0
static int32_t Script_BNGetFriendInfoByID(lua_State* L) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return 0;
    }

    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: BNGetFriendInfoByID(ID)");
    }

    int32_t index;

    if (BattlenetUI::m_friendListLoaded && (index = BattlenetUI::FindFriendIndex(static_cast<uint32_t>(lua_tonumber(L, 1)))) >= 0) {
        return BattlenetUI::BNGetFriendInfoHelper(L, index);
    }

    return 0;
}

// VERIFY: e2c4f578 manual
// OFFSET: 0x00539D70
static int32_t Script_BNGetFriendToonInfo(lua_State* L) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return 0;
    }

    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: BNGetToonInfo(friendIndex,toonIndex)");
    }

    if (!BattlenetUI::m_friendListLoaded) {
        return 0;
    }

    uint32_t friendIndex = static_cast<uint32_t>(lua_tonumber(L, 1) - 1);
    double toonNumber = lua_tonumber(L, 2);
    uint32_t toonIndex = static_cast<uint32_t>(toonNumber - 1);

    if (friendIndex >= BattlenetUI::m_friends.m_count) {
        luaL_error(L, "Friend index %d too large, only %d friends.", friendIndex + 1, BattlenetUI::m_friends.m_count);
    }

    uint32_t presenceId = BattlenetUI::m_friends[friendIndex].m_presenceID;
    uint32_t numToons = BattlenetAPI::GetNumToons(presenceId);

    if (toonIndex >= numToons) {
        luaL_error(L, "Toon index %d too large, only %d toons.", toonNumber, numToons);
    }

    uint32_t i;
    uint32_t online = 0;

    for (i = 0; i < numToons; i++) {
        Battlenet::Presence::FieldVal value = BattlenetAPI::GetPresenceValue(BattlenetAPI::GetToon(presenceId, i), BattlenetUI::s_presenceCallbacks[BN_PRESENCE_ONLINE].m_field);

        if (value.m_tag == Battlenet::Presence::FIELDVAL_UNKNOWN_1 && value.Get<Battlenet::Presence::FIELDVAL_UNKNOWN_1, bool>()) {
            if (online == toonIndex) {
                break;
            }

            online++;
        }
    }

    if (i >= numToons) {
        luaL_error(L, "Couldn't find a toon at friend index %d, online toon index %d", friendIndex + 1, i + 1);
    }

    uint32_t toon = BattlenetAPI::GetToon(presenceId, i);

    if (!toon) {
        luaL_error(L, "Couldn't find a toon at friend index %d, toon index %d, online toon index %d", friendIndex + 1, i + 1, toonNumber - 1);
    }

    return BattlenetUI::BNGetToonInfoHelper(L, toon);
}

// VERIFY: 0ae9bf15 auto
// OFFSET: 0x00539F90
static int32_t Script_BNGetToonInfo(lua_State* L) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return 0;
    }

    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: BNGetToonInfo(ID)");
    }

    return BattlenetUI::BNGetToonInfoHelper(L, static_cast<uint32_t>(lua_tonumber(L, 1)));
}

// VERIFY: 06b242a0 auto
// OFFSET: 0x0053A030
static int32_t Script_BNSendWhisper(lua_State* L) {
    Login* login = ClientServices::LoginConnection();

    if (login && login->GetLoginServerType() == LOGIN_SERVER_TYPE_BATTLENET && !login->IsTrialAccount() && BattlenetAPI::IsRIDEnabled()) {
        if (!lua_isnumber(L, 1) || !lua_isstring(L, 2)) {
            luaL_error(L, "Usage: BNSendWhisper(id,text)");
        }

        if (BattlenetUI_IsAvailable()) {
            double presenceId = lua_tonumber(L, 1);
            const char* text = lua_tolstring(L, 2, nullptr);
            char message[1024];
            FilterChatLinks(text, message, 1021);

            Battlenet::Presence::FieldVal toon = BattlenetAPI::GetPresenceValue(static_cast<uint32_t>(presenceId), BattlenetUI::s_presenceCallbacks[BN_PRESENCE_TOON_NAME].m_field);

            if (toon.m_tag == Battlenet::Presence::FIELDVAL_TOON_NAME) {
                BattlenetAPI::SendChatWhisper(static_cast<uint32_t>(presenceId), message);
                return 0;
            }

            BattlenetUI::DisplayError(BN_ERROR_UNKNOWN_318, static_cast<uint32_t>(presenceId));
        }
    }

    return 0;
}

// VERIFY: 2daf6f26 manual
// OFFSET: 0x0053A150
static int32_t Script_BNGetConversationMemberInfo(lua_State* L) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return 0;
    }

    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: BNGetConversationMemberInfo(channel,index)");
    }

    if (!BattlenetUI_IsAvailable()) {
        return 0;
    }

    uint8_t channel = static_cast<uint8_t>(lua_tonumber(L, 1) - 1.0);
    double indexNumber = lua_tonumber(L, 2);
    uint32_t index = static_cast<uint32_t>(indexNumber - 1);

    if (channel >= BattlenetUI::MAX_CHAT_CHANNELS) {
        luaL_error(L, "Invalid Channel");
    }

    Battlenet::Chat::MemberList members = BattlenetAPI::GetChatMemberList(channel);

    if (index >= members.m_members.m_count) {
        luaL_error(L, "Invalid Index");
    }

    lua_pushnumber(L, BattlenetAPI::GetAccountPresenceId(members.m_members[static_cast<uint32_t>(indexNumber - 1)]));
    lua_pushnumber(L, members.m_members[index]);

    const char* name = BattlenetUI::GetNameForPresenceIdHelper(members.m_members[index]);
    lua_pushstring(L, name);
    DebugLog("BNUI: ConversationMemberInfo name: %s", name);

    return 3;
}

// VERIFY: 4f7df3a4 manual
// OFFSET: 0x0053A300
static int32_t Script_BNListConversation(lua_State* L) {
    Login* login = ClientServices::LoginConnection();

    if (login && login->GetLoginServerType() == LOGIN_SERVER_TYPE_BATTLENET && !login->IsTrialAccount() && BattlenetAPI::IsRIDEnabled()) {
        if (!lua_isnumber(L, 1)) {
            luaL_error(L, "Usage: BNListConversation(channel)");
        }

        double channelNumber = lua_tonumber(L, 1) - 1.0;
        uint8_t channel = static_cast<uint8_t>(channelNumber);

        if (BattlenetAPI::GetChatChannelType(channel) == BattlenetUI::CHAT_CHANNEL_TYPE_CONVERSATION) {
            Battlenet::Chat::MemberList members = BattlenetAPI::GetChatMemberList(static_cast<uint8_t>(channelNumber));

            ChatConversation conversation;
            conversation.m_presenceID = BattlenetAPI::GetPresenceIDForCurrentAccount();
            conversation.m_index = channel;
            conversation.m_inactive = 0;

            const char* delimiter = FrameScript_GetText("PLAYER_LIST_DELIMITER", -1, GENDER_NOT_APPLICABLE);
            uint32_t delimiterLength = SStrLen(delimiter);
            char text[256];
            bool started = false;

            for (uint32_t i = 0; i < members.m_members.m_count; i++) {
                if (started) {
                    const char* name = BattlenetUI::GetNameForPresenceIdHelper(members.m_members.m_data[i]);

                    if (SStrLen(name) + delimiterLength + SStrLen(text) < 256) {
                        SStrPrintf(text, sizeof(text), "%s%s%s", text, delimiter, name);
                    } else {
                        CGChat::AddChatMessage(text, CHAT_MSG_BN_CONVERSATION_LIST, nullptr, 0, nullptr, nullptr, nullptr, WOWGUID(), 0, WOWGUID(), 0, false, &conversation);
                        text[0] = '\0';
                        SStrCopyUTF8(text, name, sizeof(text), sizeof(text));
                    }
                } else {
                    SStrCopyUTF8(text, BattlenetUI::GetNameForPresenceIdHelper(members.m_members.m_data[i]), sizeof(text), sizeof(text));
                    started = true;
                }
            }

            if (started) {
                CGChat::AddChatMessage(text, CHAT_MSG_BN_CONVERSATION_LIST, nullptr, 0, nullptr, nullptr, nullptr, WOWGUID(), 0, WOWGUID(), 0, false, &conversation);
            }
        }
    }

    return 0;
}

// VERIFY: 02e4cc86 manual
// OFFSET: 0x0053A540
static int32_t Script_BNGetBlockedInfo(lua_State* L) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return 0;
    }

    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: BNGetBlockedInfo(index)");
    }

    Battlenet::Presence::BlockList blockList = BattlenetAPI::GetBlockList();
    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1) - 1.0);

    if (index >= blockList.m_accounts.m_count) {
        luaL_error(L, "Invalid Index");
    }

    uint32_t presenceId = blockList.m_accounts.m_data[index];
    lua_pushnumber(L, presenceId);

    const char* name = BattlenetUI::GetNameForPresenceIdHelper(presenceId);
    lua_pushstring(L, name);
    DebugLog("BNUI: Blocked info. index %d, ID %u, name: %s", index + 1, presenceId, name);

    return 2;
}

// VERIFY: c59a8d80 auto
// OFFSET: 0x0053A660
static int32_t Script_BNRequestFOFInfo(lua_State* L) {
    if (!BattlenetUI::BNFeaturesEnabled()) {
        return 0;
    }

    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: BNRequestFOF(ID)");
    }

    double presenceId = lua_tonumber(L, 1);
    uint16_t error = BattlenetAPI::GetFriendsOfFriend(static_cast<uint32_t>(presenceId), BattlenetUI::s_friendsOfFriendCB);
    lua_pushboolean(L, error == 0);
    BattlenetUI::DisplayError(error, static_cast<uint32_t>(presenceId));
    DebugLog("BNUI: Sending Request for FOF for ID %d %s", static_cast<uint32_t>(presenceId), error ? "failed" : "succeeded");

    return 1;
}

// STATIC: 0x00ACCAE8
static FrameScript_Method s_ScriptFunctions[] = {
    { "BNGetInfo", &Script_BNGetInfo },
    { "BNGetNumFriends", &Script_BNGetNumFriends },
    { "BNGetFriendInfo", &Script_BNGetFriendInfo },
    { "BNGetFriendInfoByID", &Script_BNGetFriendInfoByID },
    { "BNGetNumFriendToons", &Script_BNGetNumFriendToons },
    { "BNGetFriendToonInfo", &Script_BNGetFriendToonInfo },
    { "BNGetToonInfo", &Script_BNGetToonInfo },
    { "BNRemoveFriend", &Script_BNRemoveFriend },
    { "BNSetFriendNote", &Script_BNSetFriendNote },
    { "BNSetSelectedFriend", &Script_BNSetSelectedFriend },
    { "BNGetSelectedFriend", &Script_BNGetSelectedFriend },
    { "BNGetNumFriendInvites", &Script_BNGetNumFriendInvites },
    { "BNGetFriendInviteInfo", &Script_BNGetFriendInviteInfo },
    { "BNSendFriendInvite", &Script_BNSendFriendInvite },
    { "BNSendFriendInviteByID", &Script_BNSendFriendInviteByID },
    { "BNAcceptFriendInvite", &Script_BNAcceptFriendInvite },
    { "BNDeclineFriendInvite", &Script_BNDeclineFriendInvite },
    { "BNReportFriendInvite", &Script_BNReportFriendInvite },
    { "BNSetAFK", &Script_BNSetAFK },
    { "BNSetDND", &Script_BNSetDND },
    { "BNSetCustomMessage", &Script_BNSetCustomMessage },
    { "BNGetCustomMessageTable", &Script_BNGetCustomMessageTable },
    { "BNSetFocus", &Script_BNSetFocus },
    { "BNSendWhisper", &Script_BNSendWhisper },
    { "BNCreateConversation", &Script_BNCreateConversation },
    { "BNInviteToConversation", &Script_BNInviteToConversation },
    { "BNLeaveConversation", &Script_BNLeaveConversation },
    { "BNSendConversationMessage", &Script_BNSendConversationMessage },
    { "BNGetNumConversationMembers", &Script_BNGetNumConversationMembers },
    { "BNGetConversationMemberInfo", &Script_BNGetConversationMemberInfo },
    { "BNGetConversationInfo", &Script_BNGetConversationInfo },
    { "BNListConversation", &Script_BNListConversation },
    { "BNGetNumBlocked", &Script_BNGetNumBlocked },
    { "BNGetBlockedInfo", &Script_BNGetBlockedInfo },
    { "BNIsBlocked", &Script_BNIsBlocked },
    { "BNSetBlocked", &Script_BNSetBlocked },
    { "BNSetSelectedBlock", &Script_BNSetSelectedBlock },
    { "BNGetSelectedBlock", &Script_BNGetSelectedBlock },
    { "BNGetNumBlockedToons", &Script_BNGetNumBlockedToons },
    { "BNGetBlockedToonInfo", &Script_BNGetBlockedToonInfo },
    { "BNIsToonBlocked", &Script_BNIsToonBlocked },
    { "BNSetToonBlocked", &Script_BNSetToonBlocked },
    { "BNSetSelectedToonBlock", &Script_BNSetSelectedToonBlock },
    { "BNGetSelectedToonBlock", &Script_BNGetSelectedToonBlock },
    { "BNReportPlayer", &Script_BNReportPlayer },
    { "BNConnected", &Script_BNConnected },
    { "BNFeaturesEnabledAndConnected", &Script_BNFeaturesEnabledAndConnected },
    { "IsBNLogin", &Script_IsBNLogin },
    { "BNFeaturesEnabled", &Script_BNFeaturesEnabled },
    { "BNRequestFOFInfo", &Script_BNRequestFOFInfo },
    { "BNGetNumFOF", &Script_BNGetNumFOF },
    { "BNGetFOFInfo", &Script_BNGetFOFInfo },
    { "BNSetMatureLanguageFilter", &Script_BNSetMatureLanguageFilter },
    { "BNGetMatureLanguageFilter", &Script_BNGetMatureLanguageFilter },
    { "BNIsSelf", &Script_BNIsSelf },
    { "BNIsFriend", &Script_BNIsFriend },
    { "BNGetMaxPlayersInConversation", &Script_BNGetMaxPlayersInConversation },
};

// VERIFY: e50e8083 auto
// OFFSET: 0x00530F60
void BattlenetUI_RegisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_RegisterFunction(s_ScriptFunctions[i].name, s_ScriptFunctions[i].method);
    }
}

// INLINED
void BattlenetUI_UnregisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_UnregisterFunction(s_ScriptFunctions[i].name);
    }
}
