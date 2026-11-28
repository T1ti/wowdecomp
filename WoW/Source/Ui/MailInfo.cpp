#include "MailInfo.h"
#include <cmath>
#include <cstdlib>
#include <cstring>
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/DB/Rec/StationeryRec.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/ClientServices.h"
#include "Engine/Source/FrameScript/FrameScript.h"
#include "WoW/Source/Ui/Types.h"
#include "Engine/Source/Base/CDataStore.h"
#include "WoW/Source/DB/DBClient/DBCacheInstances.h"
#include "WoW/Source/Object/ItemStats.h"
#include "WoW/Source/Object/ObjectClient/Item_C.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "Engine/Source/Tempest/CMath.h"
#include "WoW/Source/Ui/GameUI.h"
#include "WoW/Source/Ui/ChatFrame.h"
#include "WoW/Source/Ui/ScriptEvents.h"
#include "WoW/Source/Object/ObjectClient/Bag_C.h"
#include "WoW/Source/DB/Rec/MailTemplateRec.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/FriendList.h"
#include "WoW/Source/DB/Rec/AuctionHouseRec.h"
#include "WoW/Source/Object/CreatureStats.h"
#include "WoW/Source/Object/GameObjectStats.h"
#include "WoW/Source/Game/GameClient/NameCache.h"
#include "WoW/Source/SoundInterface/SoundInterface2.h"
#include "WoW/Source/UIUtil/Tooltip.h"
#include <cstdint>
#include "Engine/Source/FrameScript/FrameScript_Object.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include "Engine/Source/lua-5.1/src/lauxlib.h"
#include "WoW/Source/DB/Rec/PackageRec.h"
#include "Engine/Source/Os/Time.h"
#include "WoW/Source/Net/Types.h"
#include <cstdio>
#include "WoW/Common/WowTime.h"
#include "WoW/Source/Object/Item.h"
#include "WoW/Source/Ui/Calendar.h"
#include "Engine/Source/FrameXML/LoadXML.h"
#include "CGMailFrame.h"
#include "WoW/Source/Ui/MailInfo.h"

// STATIC: 0x00BEB038
SendMailItem CGMailInfo::m_sendItems[CGMailInfo::NUM_SEND_ITEM_SLOTS];

// STATIC: 0x00BEB1B8
uint8_t CGMailInfo::m_lockSendItems;

// STATIC: 0x00BEB1C4
uint32_t CGMailInfo::m_sendPending;

// STATIC: 0x00BEAFE8
MailSenderInfo s_recentSenders[CGMailInfo::NUM_RECENT_SENDERS];

// STATIC: 0x00BEB1BC
uint32_t CGMailInfo::m_sendMoney;

// STATIC: 0x00BEB1C0
uint32_t CGMailInfo::m_sendCOD;

// STATIC: 0x00ACE60C
float CGMailInfo::m_nextMailTime = -1.0f;

// STATIC: 0x00BEB1D8
uint32_t CGMailInfo::m_numInboxItems;

// STATIC: 0x00BEB1DC
uint32_t CGMailInfo::m_totalInboxItems;

// STATIC: 0x00BEB1CC
int32_t CGMailInfo::m_selectedStationery;

// STATIC: 0x00BEB1D0
int32_t CGMailInfo::m_selectedPackage;

// STATIC: 0x00BEB030
WOWGUID CGMailInfo::m_object;

// STATIC: 0x00BEB1E0
uint32_t CGMailInfo::m_nextUpdateTime;

// STATIC: 0x00BEB1E4
int32_t CGMailInfo::m_commandPending;

// STATIC: 0x00BEB1B9
uint8_t CGMailInfo::m_sendMailShowing;

// STATIC: 0x00BEB1C8
uint32_t CGMailInfo::m_numStationeries;

// STATIC: 0x00BEB1D4
uint32_t CGMailInfo::m_pendingStationeryCallbacks;

// STATIC: 0x00BEB1E8
int32_t CGMailInfo::m_doPendingQuery;

// STATIC: 0x00BEB1EC
MailboxMessageInfo* CGMailInfo::m_autoLooting;

// STATIC: 0x00BEB1F0
TSFixedArray<StationeryInfo*> CGMailInfo::m_stationeries;

// STATIC: 0x00BEB1FC
TSGrowableArray<MailboxMessageInfo*> CGMailInfo::m_inbox;

// VERIFY: fa7338a8 manual
// OFFSET: 0x0056D420
MailAttachmentInfo* GetFirstAttachment(MailboxMessageInfo* message) {
    if (!message) {
        return nullptr;
    }

    for (uint32_t i = 0; i < MailboxMessageInfo::MAX_ATTACHMENTS; i++) {
        if (message->m_attachments[i].m_itemID) {
            return &message->m_attachments[i];
        }
    }

    return nullptr;
}

// VERIFY: 6432b78c manual
// OFFSET: 0x0056D900
MailboxMessageInfo* CGMailInfo::GetInboxItem(uint32_t index) {
    if (index < CGMailInfo::m_numInboxItems) {
        return CGMailInfo::m_inbox.m_data[index];
    }

    return nullptr;
}

// VERIFY: c7954363 auto
// OFFSET: 0x0056D920
MailAttachmentInfo* GetAttachment(MailboxMessageInfo* message, uint32_t index) {
    if (!message) {
        return nullptr;
    }

    if (index == static_cast<uint32_t>(-1)) {
        return GetFirstAttachment(message);
    }

    if (index < MailboxMessageInfo::MAX_ATTACHMENTS) {
        return &message->m_attachments[index];
    }

    return nullptr;
}

// VERIFY: 9ca7c17c auto
// OFFSET: 0x0056D240
int32_t GetNumAttachments(const MailboxMessageInfo* message) {
    int32_t count = 0;

    for (uint32_t i = 0; i < MailboxMessageInfo::MAX_ATTACHMENTS; i++) {
        if (message->m_attachments[i].m_itemID) {
            count++;
        }
    }

    return count;
}

// VERIFY: 2da6a651 auto
// OFFSET: 0x0056D460
static void SenderNameQueryCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (success) {
        Script_SendUniqueSignal(SCRIPT_EVENT_MAIL_INBOX_UPDATE);
        FrameScript_SignalEvent(SCRIPT_EVENT_UPDATE_PENDING_MAIL, nullptr);
    }
}

// VERIFY: c452b11e auto
// OFFSET: 0x0056D490
void SendItemQueryCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (success) {
        Script_SendUniqueSignal(SCRIPT_EVENT_MAIL_SEND_INFO_UPDATE);
    }
}

// VERIFY: f98716b7 auto
// OFFSET: 0x0056D4B0
void InboxItemQueryCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (success) {
        Script_SendUniqueSignal(SCRIPT_EVENT_MAIL_INBOX_UPDATE);
    }
}

// VERIFY: f71662b9 auto
// OFFSET: 0x0056D8A0
void CGMailInfo::ClearSendItem(uint32_t index) {
    if (index < CGMailInfo::MAX_SEND_ITEMS) {
        CGMailInfo::m_sendItems[index].m_guid = WOWGUID();
        CGMailInfo::m_sendItems[index].m_container = WOWGUID();
        CGMailInfo::m_sendItems[index].m_slot = 0;
    }
}

// VERIFY: 5374e882 manual
// OFFSET: 0x0056D8E0
static StationeryInfo* GetStationery(uint32_t index) {
    if (index < CGMailInfo::m_numStationeries) {
        return CGMailInfo::m_stationeries.m_data[index];
    }

    return nullptr;
}

// VERIFY: 2d3051f3 manual
// OFFSET: 0x005717B0
int32_t Packet_SMSG_SEND_MAIL_RESULT(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    uint32_t itemGuid = 0;
    uint32_t inventoryError = BAG_INTERNAL_BAG_ERROR;
    uint32_t itemCount = 0;
    uint32_t messageID;
    CGMailInfo::COMMAND_ACTION action;
    CGMailInfo::COMMAND_RESULT result;
    msg->Get(messageID);
    msg->Get(reinterpret_cast<uint32_t&>(action));
    msg->Get(reinterpret_cast<uint32_t&>(result));

    if (result == CGMailInfo::COMMAND_RESULT::INVENTORY_ERROR) {
        msg->Get(inventoryError);
    } else if (action == CGMailInfo::COMMAND_ACTION::ACTION_TAKE_ITEM && (!result || result == CGMailInfo::COMMAND_RESULT::ATTACHMENT_EXPIRED)) {
        msg->Get(itemGuid);
        msg->Get(itemCount);
    }

    if (action == CGMailInfo::COMMAND_ACTION::ACTION_TAKE_ITEM && result) {
        CGMailInfo::m_autoLooting = nullptr;
    }

    switch (result) {
        case CGMailInfo::COMMAND_RESULT::SUCCESS: {
            switch (action) {
                case CGMailInfo::COMMAND_ACTION::ACTION_SEND: {
                    CGGameUI::DisplayError(ERR_MAIL_SENT);
                    CGMailInfo::ClearSendMail(true);
                    break;
                }

                case CGMailInfo::COMMAND_ACTION::ACTION_TAKE_MONEY: {
                    CGMailInfo::RemoveMoney(messageID);
                    break;
                }

                case CGMailInfo::COMMAND_ACTION::ACTION_TAKE_ITEM: {
                    CGMailInfo::RemoveItem(messageID, itemGuid);
                    break;
                }

                case CGMailInfo::COMMAND_ACTION::ACTION_REMOVE_UNKNOWN_3:
                case CGMailInfo::COMMAND_ACTION::ACTION_REMOVE_UNKNOWN_4: {
                    CGMailInfo::RemoveMail(messageID);
                    break;
                }

                case CGMailInfo::COMMAND_ACTION::ACTION_COPY: {
                    CGMailInfo::SetMailCopied(messageID);
                    break;
                }
            }

            break;
        }

        case CGMailInfo::COMMAND_RESULT::INVENTORY_ERROR: {
            CGGameUI::DisplayError(static_cast<UIErrors>(GetDisplayErrorByInventoryError(inventoryError)));
            break;
        }

        case CGMailInfo::COMMAND_RESULT::TO_SELF: {
            CGGameUI::DisplayError(ERR_MAIL_TO_SELF);
            break;
        }

        case CGMailInfo::COMMAND_RESULT::NOT_ENOUGH_MONEY: {
            CGGameUI::DisplayError(ERR_NOT_ENOUGH_MONEY);
            break;
        }

        case CGMailInfo::COMMAND_RESULT::TARGET_NOT_FOUND: {
            CGGameUI::DisplayError(ERR_MAIL_TARGET_NOT_FOUND);
            break;
        }

        case CGMailInfo::COMMAND_RESULT::WRONG_FACTION: {
            CGGameUI::DisplayError(ERR_PLAYER_WRONG_FACTION);
            break;
        }

        case CGMailInfo::COMMAND_RESULT::RESTRICTED_ACCOUNT: {
            CGGameUI::DisplayError(ERR_RESTRICTED_ACCOUNT);
            break;
        }

        case CGMailInfo::COMMAND_RESULT::REACHED_CAP: {
            CGGameUI::DisplayError(ERR_MAIL_REACHED_CAP);
            break;
        }

        case CGMailInfo::COMMAND_RESULT::WRAPPED_COD: {
            CGGameUI::DisplayError(ERR_MAIL_WRAPPED_COD);
            break;
        }

        case CGMailInfo::COMMAND_RESULT::SQUELCHED: {
            CGGameUI::DisplayError(ERR_USER_SQUELCHED);
            break;
        }

        case CGMailInfo::COMMAND_RESULT::TOO_MANY_ATTACHMENTS: {
            CGGameUI::DisplayError(ERR_MAIL_TOO_MANY_ATTACHMENTS);
            break;
        }

        case CGMailInfo::COMMAND_RESULT::INVALID_ATTACHMENT: {
            CGGameUI::DisplayError(ERR_MAIL_INVALID_ATTACHMENT);
            break;
        }

        case CGMailInfo::COMMAND_RESULT::NO_DISPLAY_ERROR: {
            break;
        }

        case CGMailInfo::COMMAND_RESULT::ATTACHMENT_EXPIRED: {
            CGGameUI::DisplayError(ERR_MAIL_ATTACHMENT_EXPIRED);
            CGMailInfo::RemoveItem(messageID, itemGuid);
            break;
        }

        default: {
            CGGameUI::DisplayError(ERR_MAIL_DATABASE_ERROR);
            break;
        }
    }

    if (action == CGMailInfo::COMMAND_ACTION::ACTION_SEND) {
        CGMailInfo::m_commandPending = 0;
        CGMailInfo::m_sendPending = 0;
    }

    if (!result && action == CGMailInfo::COMMAND_ACTION::ACTION_TAKE_ITEM && CGMailInfo::m_autoLooting) {
        MailboxMessageInfo* message = CGMailInfo::m_autoLooting;
        CGMailInfo::m_autoLooting = nullptr;
        CGMailInfo::ProcessAutoLootAttachments(message);
    } else {
        CGMailInfo::m_commandPending = 0;
    }

    FrameScript_SignalEvent(result ? SCRIPT_EVENT_MAIL_FAILED : SCRIPT_EVENT_MAIL_SUCCESS, nullptr);
    return 1;
}

// VERIFY: ef1a9c14 auto
// OFFSET: 0x00571A10
int32_t Packet_SMSG_RECEIVED_MAIL(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    float delay;
    msg->Get(delay);
    CGMailInfo::ReceivedMail(delay);
    return 1;
}

// VERIFY: 1e01e093 manual
// OFFSET: 0x00571C50
int32_t Packet_SMSG_MAIL_LIST_RESULT(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    uint32_t total = 0;
    msg->Get(total);
    uint8_t numMessages = 0;
    msg->Get(numMessages);
    uint32_t count = numMessages;

    if (count > CGMailInfo::m_inbox.m_count) {
        uint32_t i = CGMailInfo::m_inbox.m_count;
        CGMailInfo::m_inbox.SetCount(count);

        for (; i < count; i++) {
            CGMailInfo::m_inbox.m_data[i] = static_cast<MailboxMessageInfo*>(SMemAlloc(sizeof(MailboxMessageInfo), __FILE__, __LINE__, 0));
        }
    }

    for (uint32_t i = 0; i < count; i++) {
        MailboxMessageInfo* messageInfo = CGMailInfo::m_inbox.m_data[i];
        STORM_ASSERT(messageInfo != NULL);
        memset(messageInfo, 0, sizeof(*messageInfo));
        uint16_t size;
        msg->Get(size);
        msg->Get(reinterpret_cast<uint32_t&>(messageInfo->m_messageID));
        uint8_t type = 0;
        msg->Get(type);
        messageInfo->m_messageType = type;

        if (!type) {
            msg->Get(messageInfo->m_sender.m_guid);
            messageInfo->m_senderEntry = 0;
        } else if (type <= 5) {
            msg->Get(reinterpret_cast<uint32_t&>(messageInfo->m_senderEntry));
            messageInfo->m_sender = WOWGUID();
        }

        msg->Get(reinterpret_cast<uint32_t&>(messageInfo->m_cod));
        msg->Get(reinterpret_cast<uint32_t&>(messageInfo->m_package));
        msg->Get(reinterpret_cast<uint32_t&>(messageInfo->m_stationery));
        msg->Get(reinterpret_cast<uint32_t&>(messageInfo->m_money));
        msg->Get(messageInfo->m_flags);
        msg->Get(messageInfo->m_expireTime);
        msg->Get(reinterpret_cast<uint32_t&>(messageInfo->m_mailTemplateID));
        msg->GetString(messageInfo->m_subject, sizeof(messageInfo->m_subject));
        msg->GetString(messageInfo->m_body, sizeof(messageInfo->m_body));
        uint8_t numItems;
        msg->Get(numItems);
        memset(messageInfo->m_attachments, 0, sizeof(messageInfo->m_attachments));

        TSBitField<TSGrowableArray<uint32_t> > used;
        used.m_numBits = MailboxMessageInfo::MAX_ATTACHMENTS;
        used.m_array.ReallocData(1);

        if (used.m_numBits) {
            used.m_array.m_data[0] = 0;
        }

        for (int32_t j = 0; j < numItems; j++) {
            uint8_t index;
            msg->Get(index);

            if (index >= MailboxMessageInfo::MAX_ATTACHMENTS) {
                index = 0;
            }

            if (used.IsSet(index)) {
                for (index = 0; used.IsSet(index); ) {
                    if (++index >= MailboxMessageInfo::MAX_ATTACHMENTS) {
                        break;
                    }
                }
            }

            MailAttachmentInfo unused;
            MailAttachmentInfo* attachment;

            if (index >= MailboxMessageInfo::MAX_ATTACHMENTS) {
                attachment = &unused;
            } else {
                attachment = &messageInfo->m_attachments[index];
                used.Set(index);
            }

            msg->Get(attachment->m_itemGuid);
            msg->Get(reinterpret_cast<uint32_t&>(attachment->m_itemID));

            for (uint32_t k = 0; k < MailAttachmentInfo::NUM_ENCHANTMENTS; k++) {
                msg->Get(reinterpret_cast<uint32_t&>(attachment->m_enchantIDs[k]));
                msg->Get(attachment->m_enchantDurations[k]);
                msg->Get(reinterpret_cast<uint32_t&>(attachment->m_enchantCharges[k]));
            }

            msg->Get(reinterpret_cast<uint32_t&>(attachment->m_randomPropertiesID));
            msg->Get(attachment->m_suffixFactor);
            msg->Get(attachment->m_count);
            msg->Get(reinterpret_cast<uint32_t&>(attachment->m_spellCharges));
            msg->Get(attachment->m_maxDurability);
            msg->Get(attachment->m_durability);
            uint8_t unlocked;
            msg->Get(unlocked);
            attachment->m_unlocked = unlocked;
        }

        messageInfo->m_invoiceItemID = 0;
        messageInfo->m_invoiceRandomPropertiesID = 0;
        messageInfo->m_invoiceType = CGMailInfo::INVOICE_TYPE::UNSET;

        if (type == MAIL_MESSAGE_TYPE_NORMAL && FriendList::s_friendList->IsIgnored(messageInfo->m_sender, true) && !(messageInfo->m_flags & MailboxMessageInfo::FLAGS::RETURN_BLOCKED_MASK)) {
            CDataStore reply;

            if (GetNumAttachments(messageInfo) || messageInfo->m_money) {
                reply.Put(static_cast<uint32_t>(CMSG_MAIL_RETURN_TO_SENDER));
                reply.Put(CGMailInfo::m_object.m_guid);
                reply.Put(static_cast<uint32_t>(messageInfo->m_messageID));
                reply.Put(messageInfo->m_sender.m_guid);
            } else {
                reply.Put(static_cast<uint32_t>(CMSG_MAIL_DELETE));
                reply.Put(CGMailInfo::m_object.m_guid);
                reply.Put(static_cast<uint32_t>(messageInfo->m_messageID));
                reply.Put(static_cast<uint32_t>(1));
            }

            reply.Finalize();
            ClientServices::Send2(&reply);
            i--;
            count--;
            total--;
        } else {
            if (messageInfo->m_stationery <= 0) {
                messageInfo->m_stationery = GetStationery(0)->m_id;
            }

            if (type == MAIL_MESSAGE_TYPE_AUCTION) {
                SStrCopy(messageInfo->m_invoiceSubject, messageInfo->m_subject, sizeof(messageInfo->m_invoiceSubject));
                CGMailInfo::ParseInboxSubject(messageInfo);
            } else if (type == MAIL_MESSAGE_TYPE_CALENDAR) {
                messageInfo->m_sender.m_guid = SStrToInt64(messageInfo->m_subject);
                SStrCopy(messageInfo->m_invoiceSubject, SStrChr(messageInfo->m_subject, ':') + 1, sizeof(messageInfo->m_invoiceSubject));
                ProfanityFilter(messageInfo->m_invoiceSubject, false, false);
                CGMailInfo::ParseInboxSubject(messageInfo);
            }

            if (messageInfo->m_mailTemplateID) {
                MailTemplateRec* rec = g_mailTemplateDB.GetRecord(messageInfo->m_mailTemplateID);

                if (rec) {
                    SStrCopy(messageInfo->m_subject, rec->m_subject, sizeof(messageInfo->m_subject));
                }
            }

            ProfanityFilter(messageInfo->m_subject, false, false);
        }
    }

    CGMailInfo::m_numInboxItems = count;
    CGMailInfo::m_totalInboxItems = total;
    CGMailInfo::m_commandPending = 0;

    if (!count && !fnotequal(CGMailInfo::m_nextMailTime, 0.0f)) {
        CGMailInfo::QueryNextMailTime();
    }

    FrameScript_SignalEvent(SCRIPT_EVENT_MAIL_INBOX_UPDATE, nullptr);
    return 1;
}

// VERIFY: c5353046 manual
// OFFSET: 0x00572210
void CGMailInfo::InitializeGame() {
    uint32_t numStationeries = g_stationeryDB.GetNumRecords();
    CGMailInfo::m_stationeries.SetCount(numStationeries);

    for (int32_t i = 0; i < static_cast<int32_t>(numStationeries); i++) {
        StationeryRec* rec = i < 0 || i >= g_stationeryDB.GetNumRecords() ? nullptr : &g_stationeryDB.m_records[i];

        CGMailInfo::m_stationeries.m_data[i] = static_cast<StationeryInfo*>(SMemAlloc(sizeof(StationeryInfo), __FILE__, __LINE__, 0));
        CGMailInfo::m_stationeries.m_data[i]->m_id = rec->m_id;
        CGMailInfo::m_stationeries.m_data[i]->m_itemID = rec->m_itemID;
        CGMailInfo::m_stationeries.m_data[i]->m_isDefault = rec->m_flags & StationeryRec::STATIONERY_FLAGS::DEFAULT;
        CGMailInfo::m_stationeries.m_data[i]->m_itemGUID = WOWGUID{ 0 };
    }

    CGMailInfo::m_inbox.SetCount(CGMailInfo::INITIAL_INBOX_RECORDS);

    for (uint32_t i = 0; i < CGMailInfo::INITIAL_INBOX_RECORDS; i++) {
        CGMailInfo::m_inbox.m_data[i] = static_cast<MailboxMessageInfo*>(SMemAlloc(sizeof(MailboxMessageInfo), __FILE__, __LINE__, 0));
    }

    memset(s_recentSenders, 0, sizeof(s_recentSenders));

    ClientServices::SetMessageHandler(SMSG_MAIL_COMMAND_RESULT, Packet_SMSG_SEND_MAIL_RESULT, nullptr);
    ClientServices::SetMessageHandler(SMSG_MAIL_LIST_RESULT, Packet_SMSG_MAIL_LIST_RESULT, nullptr);
    ClientServices::SetMessageHandler(MSG_QUERY_NEXT_MAIL_TIME, Packet_MSG_QUERY_NEXT_MAIL_TIME, nullptr);
    ClientServices::SetMessageHandler(SMSG_RECEIVED_MAIL, Packet_SMSG_RECEIVED_MAIL, nullptr);
    ClientServices::SetMessageHandler(SMSG_SHOW_MAILBOX, Packet_SMSG_SHOW_MAILBOX, nullptr);
}

// VERIFY: db3b04f4 manual
// OFFSET: 0x0056DE00
void CGMailInfo::UpdateRecentSenders() {
    bool changed = false;

    for (uint32_t i = 0; i < CGMailInfo::NUM_RECENT_SENDERS; i++) {
        MailSenderInfo& sender = s_recentSenders[i];

        if (!sender.m_guid && !sender.m_entry) {
            continue;
        }

        uint32_t j;

        for (j = 0; j < CGMailInfo::m_numInboxItems; j++) {
            MailboxMessageInfo* message = CGMailInfo::m_inbox.m_data[j];

            if (message->m_flags & MailboxMessageInfo::FLAGS::READ) {
                continue;
            }

            if (sender.m_guid && sender.m_guid == message->m_sender) {
                break;
            }

            if (sender.m_entry && sender.m_entry == message->m_senderEntry) {
                break;
            }
        }

        if (j >= CGMailInfo::m_numInboxItems) {
            sender.m_timeLeft = 0.0f;
            sender.m_guid = WOWGUID();
            sender.m_entry = 0;
            sender.m_messageType = MAIL_MESSAGE_TYPE_NORMAL;
            sender.m_stationery = 0;
            changed = true;
        }
    }

    if (changed) {
        FrameScript_SignalEvent(SCRIPT_EVENT_UPDATE_PENDING_MAIL, nullptr);
    }
}

// VERIFY: 2350f8eb auto
// OFFSET: 0x0056DED0
void CGMailInfo::UpdatePendingMail(float elapsed) {
    for (int32_t i = 0; i < CGMailInfo::NUM_RECENT_SENDERS; i++) {
        MailSenderInfo& sender = s_recentSenders[i];

        if ((sender.m_guid || sender.m_entry) && sender.m_timeLeft > 0.0f) {
            float remaining = sender.m_timeLeft - elapsed;
            sender.m_timeLeft = remaining > 0.0f ? remaining : 0.0f;

            if (fabs(sender.m_timeLeft) < 0.00000023841858f) {
                FrameScript_SignalEvent(SCRIPT_EVENT_UPDATE_PENDING_MAIL, nullptr);
            }
        }
    }

    if (CGMailInfo::m_nextMailTime > 0.0f) {
        float remaining = CGMailInfo::m_nextMailTime - elapsed;
        CGMailInfo::m_nextMailTime = remaining > 0.0f ? remaining : 0.0f;

        if (fabs(CGMailInfo::m_nextMailTime) < 0.00000023841858f) {
            FrameScript_SignalEvent(SCRIPT_EVENT_UPDATE_PENDING_MAIL, nullptr);
        }
    }
}

// VERIFY: 97451513 auto
// OFFSET: 0x0056DBC0
int32_t Packet_SMSG_SHOW_MAILBOX(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    WOWGUID mailbox;
    msg->Get(mailbox.m_guid);
    WOWGUID target = mailbox;
    CGGameUI::SetInteractTarget(target);
    CGMailInfo::m_object = target;
    CGMailInfo::ClearSendMail(true);
    FrameScript_SignalEvent(SCRIPT_EVENT_MAIL_SHOW, nullptr);
    return 1;
}

// VERIFY: e5afbe78 auto
// OFFSET: 0x0056DC20
void CGMailInfo::SetMailCopied(uint32_t messageID) {
    for (uint32_t i = 0; i < CGMailInfo::m_numInboxItems; i++) {
        MailboxMessageInfo* message = CGMailInfo::m_inbox.m_data[i];

        if (message->m_messageID == static_cast<int32_t>(messageID)) {
            message->m_flags |= MailboxMessageInfo::FLAGS::COPIED;
            FrameScript_SignalEvent(SCRIPT_EVENT_MAIL_INBOX_UPDATE, nullptr);
            return;
        }
    }
}

// VERIFY: 2639c853 manual
// OFFSET: 0x0056DC70
void CGMailInfo::RemoveMail(uint32_t messageID) {
    uint32_t i = 0;

    if (!CGMailInfo::m_numInboxItems) {
        return;
    }

    while (CGMailInfo::m_inbox.m_data[i]->m_messageID != static_cast<int32_t>(messageID)) {
        if (++i >= CGMailInfo::m_numInboxItems) {
            return;
        }
    }

    CGMailInfo::m_totalInboxItems--;

    for (CGMailInfo::m_numInboxItems--; i < CGMailInfo::m_numInboxItems; i++) {
        memcpy(CGMailInfo::m_inbox.m_data[i], CGMailInfo::m_inbox.m_data[i + 1], sizeof(MailboxMessageInfo));
    }

    FrameScript_SignalEvent(SCRIPT_EVENT_MAIL_INBOX_UPDATE, nullptr);
}

// VERIFY: 4eaaa3df manual
// OFFSET: 0x0056DD00
static int32_t QSortStationery(const void* a, const void* b) {
    const StationeryInfo* infoA = *static_cast<StationeryInfo* const*>(a);
    const StationeryInfo* infoB = *static_cast<StationeryInfo* const*>(b);

    if (infoA->m_isDefault != infoB->m_isDefault) {
        return infoA->m_isDefault ? -1 : 1;
    }

    if (infoA->m_itemGUID && !infoB->m_itemGUID) {
        return -1;
    }

    if (infoB->m_itemGUID && !infoA->m_itemGUID) {
        return 1;
    }

    ItemStats_C* statsA = g_itemDBCache.GetRecord(infoA->m_itemID, WOWGUID{ 0 }, nullptr, nullptr, false);
    ItemStats_C* statsB = g_itemDBCache.GetRecord(infoB->m_itemID, WOWGUID{ 0 }, nullptr, nullptr, false);

    if (!statsA) {
        if (!statsB) {
            return 0;
        }

        return statsA == nullptr ? 1 : -1;
    }

    if (!statsB) {
        return statsA == nullptr ? 1 : -1;
    }

    if (statsA->m_buyPrice != statsB->m_buyPrice) {
        return statsA->m_buyPrice >= statsB->m_buyPrice ? 1 : -1;
    }

    return SStrSortUTF8I(statsA->GetName(0), statsB->GetName(0), STORM_MAX_STR);
}

// VERIFY: 770972ed manual
// OFFSET: 0x0056F4E0
static void InboxAuctionItemQueryCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    uint32_t* mailID = static_cast<uint32_t*>(param);
    STORM_ASSERT(mailID);

    if (success) {
        CGMailInfo::ParseInboxSubject(*mailID);
        Script_SendUniqueSignal(SCRIPT_EVENT_MAIL_INBOX_UPDATE);
    }

    delete mailID;
}

// VERIFY: 5312eb4e manual
// OFFSET: 0x0056F520
void CGMailInfo::ParseInboxSubject(MailboxMessageInfo* message) {
    if (message->m_messageType == MAIL_MESSAGE_TYPE_AUCTION) {
        int32_t itemID = SStrToInt(message->m_invoiceSubject);
        const char* field = SStrChr(message->m_invoiceSubject, ':');
        uint32_t type = 0;
        int32_t randomPropertiesID = 0;
        uint32_t value = 0;

        if (field && *field) {
            randomPropertiesID = SStrToInt(field + 1);
            const char* typeField = SStrChr(field + 1, ':');

            if (typeField && *typeField) {
                type = SStrToInt(typeField + 1);
            } else {
                type = 0;
            }

            if (typeField && *typeField) {
                const char* valueField = SStrChr(typeField + 1, ':');

                if (valueField && *valueField) {
                    value = SStrToInt(valueField + 1);
                } else {
                    value = 0;
                }
            }
        }

        WOWGUID none = WOWGUID();

        if (!g_itemDBCache.GetRecord(itemID, none, nullptr, nullptr, false)) {
            uint32_t* messageID = static_cast<uint32_t*>(SMemAlloc(sizeof(uint32_t), __FILE__, __LINE__, 0));
            *messageID = message->m_messageID;
            WOWGUID requester = WOWGUID();
            g_itemDBCache.GetRecord(itemID, requester, &InboxAuctionItemQueryCallback, messageID, false);
            message->m_subject[0] = '\0';
            return;
        }

        char itemName[CGMailInfo::ITEM_NAME_BUFFER_SIZE];
        CGItem_C::BuildItemName(itemName, sizeof(itemName), itemID, randomPropertiesID);
        const char* format;

        switch (type) {
            case CGMailInfo::INVOICE_TYPE::OUTBID: {
                format = FrameScript_GetText("AUCTION_OUTBID_MAIL_SUBJECT", -1, GENDER_NOT_APPLICABLE);
                break;
            }

            case CGMailInfo::INVOICE_TYPE::BUYER: {
                format = FrameScript_GetText("AUCTION_WON_MAIL_SUBJECT", -1, GENDER_NOT_APPLICABLE);
                break;
            }

            case CGMailInfo::INVOICE_TYPE::SELLER: {
                format = FrameScript_GetText("AUCTION_SOLD_MAIL_SUBJECT", -1, GENDER_NOT_APPLICABLE);
                break;
            }

            case CGMailInfo::INVOICE_TYPE::EXPIRED: {
                format = FrameScript_GetText("AUCTION_EXPIRED_MAIL_SUBJECT", -1, GENDER_NOT_APPLICABLE);
                break;
            }

            case CGMailInfo::INVOICE_TYPE::REMOVED:
            case CGMailInfo::INVOICE_TYPE::REMOVED_UNKNOWN_5: {
                format = FrameScript_GetText("AUCTION_REMOVED_MAIL_SUBJECT", -1, GENDER_NOT_APPLICABLE);
                break;
            }

            case CGMailInfo::INVOICE_TYPE::SELLER_TEMP_INVOICE: {
                format = FrameScript_GetText("AUCTION_INVOICE_MAIL_SUBJECT", -1, GENDER_NOT_APPLICABLE);
                break;
            }

            default: {
                format = nullptr;
                break;
            }
        }

        if (format && *format) {
            SStrPrintf(message->m_subject, sizeof(message->m_subject), format, itemName);
        } else {
            message->m_subject[0] = '\0';
        }

        if (type == CGMailInfo::INVOICE_TYPE::BUYER || type == CGMailInfo::INVOICE_TYPE::SELLER || type == CGMailInfo::INVOICE_TYPE::SELLER_TEMP_INVOICE) {
            message->m_invoiceItemID = itemID;
            message->m_invoiceRandomPropertiesID = randomPropertiesID;
            message->m_invoiceType = type;
            message->m_invoiceValue = value;
        }

        return;
    }

    if (message->m_messageType == MAIL_MESSAGE_TYPE_CALENDAR) {
        const char* format;

        if (message->m_flags & MailboxMessageInfo::FLAGS::CALENDAR_INVITE_REMOVED) {
            format = FrameScript_GetText("CALENDAR_INVITE_REMOVED_MAIL_SUBJECT", -1, GENDER_NOT_APPLICABLE);
        } else {
            format = FrameScript_GetText("CALENDAR_EVENT_REMOVED_MAIL_SUBJECT", -1, GENDER_NOT_APPLICABLE);
        }

        if (format && *format) {
            SStrPrintf(message->m_subject, sizeof(message->m_subject), format, message->m_invoiceSubject);
        } else {
            message->m_subject[0] = '\0';
        }
    }
}

// VERIFY: 3d99ffcd manual
// OFFSET: 0x0056F770
void CGMailInfo::RemoveMoney(uint32_t messageID) {
    uint32_t i = 0;

    if (!CGMailInfo::m_numInboxItems) {
        return;
    }

    while (CGMailInfo::m_inbox.m_data[i]->m_messageID != static_cast<int32_t>(messageID)) {
        if (++i >= CGMailInfo::m_numInboxItems) {
            return;
        }
    }

    CGMailInfo::m_inbox.m_data[i]->m_money = 0;
    MailboxMessageInfo* message = CGMailInfo::m_inbox.m_data[i];

    if ((message->m_messageType == MAIL_MESSAGE_TYPE_AUCTION || (message->m_flags & MailboxMessageInfo::FLAGS::COD_PAYMENT) || (!SStrLen(message->m_body) && !message->m_mailTemplateID)) && !message->m_deletePending && !message->m_money && !GetNumAttachments(message)) {
        CDataStore msg;
        msg.Put(static_cast<uint32_t>(CMSG_MAIL_DELETE));
        msg.Put(CGMailInfo::m_object.m_guid);
        msg.Put(messageID);
        msg.Put(static_cast<uint32_t>(2));
        msg.Finalize();
        ClientServices::Send2(&msg);
        CGMailInfo::m_inbox.m_data[i]->m_deletePending = 1;
        FrameScript_SignalEvent(SCRIPT_EVENT_CLOSE_INBOX_ITEM, "%d", i + 1);
    }

    FrameScript_SignalEvent(SCRIPT_EVENT_MAIL_INBOX_UPDATE, nullptr);
}

// VERIFY: 9c3016d2 manual
// OFFSET: 0x0056F8D0
void CGMailInfo::RemoveItem(uint32_t messageID, uint32_t itemGuid) {
    uint32_t i = 0;

    if (!CGMailInfo::m_numInboxItems) {
        return;
    }

    while (CGMailInfo::m_inbox.m_data[i]->m_messageID != static_cast<int32_t>(messageID)) {
        if (++i >= CGMailInfo::m_numInboxItems) {
            return;
        }
    }

    MailboxMessageInfo* message = CGMailInfo::m_inbox.m_data[i];

    if (!message) {
        return;
    }

    uint32_t index = 0;

    while (!message->m_attachments[index].m_itemID || message->m_attachments[index].m_itemGuid != itemGuid) {
        if (++index >= MailboxMessageInfo::MAX_ATTACHMENTS) {
            return;
        }
    }

    MailAttachmentInfo* attachment = &message->m_attachments[index];

    if (!attachment) {
        return;
    }

    memset(attachment, 0, sizeof(*attachment));
    message->m_cod = 0;

    if ((message->m_messageType == MAIL_MESSAGE_TYPE_AUCTION || (message->m_flags & MailboxMessageInfo::FLAGS::COD_PAYMENT) || (!SStrLen(message->m_body) && !message->m_mailTemplateID)) && !message->m_deletePending && !message->m_money && !GetNumAttachments(message)) {
        CDataStore msg;
        msg.Put(static_cast<uint32_t>(CMSG_MAIL_DELETE));
        msg.Put(CGMailInfo::m_object.m_guid);
        msg.Put(messageID);
        msg.Put(static_cast<uint32_t>(3));
        msg.Finalize();
        ClientServices::Send2(&msg);
        message->m_deletePending = 1;
        FrameScript_SignalEvent(SCRIPT_EVENT_CLOSE_INBOX_ITEM, "%d", i + 1);
    }

    FrameScript_SignalEvent(SCRIPT_EVENT_MAIL_INBOX_UPDATE, nullptr);
}

// VERIFY: 42c0f17a manual
// OFFSET: 0x0056FA70
bool CGMailInfo::CanComplain(uint32_t index) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player || index >= CGMailInfo::m_numInboxItems) {
        return false;
    }

    MailboxMessageInfo* message = CGMailInfo::m_inbox.m_data[index];
    return message && message->m_messageType == MAIL_MESSAGE_TYPE_NORMAL && !(message->m_flags & MailboxMessageInfo::FLAGS::RETURNED) && message->m_stationery != CGMailInfo::GM_STATIONERY_ID && message->m_sender != player->m_obj->m_guid && !FriendList::s_friendList->IsFriend(message->m_sender);
}

// VERIFY: 56c85263 auto
// OFFSET: 0x0056FAF0
void CGMailInfo::Complain(uint32_t index) {
    if (CGMailInfo::m_commandPending || !CGChat::m_complaintsSystemStatus) {
        return;
    }

    WOWGUID mailbox = CGMailInfo::m_object;

    if (!mailbox || !CGMailInfo::CanComplain(index)) {
        return;
    }

    MailboxMessageInfo* message = CGMailInfo::GetInboxItem(index);

    if (!message) {
        return;
    }

    if (FriendList::s_friendList->IsComplained(message->m_sender)) {
        CGChat::AddChatMessage(FrameScript_GetText("COMPLAINT_ADDED", -1, GENDER_NOT_APPLICABLE), CHAT_MSG_SYSTEM, nullptr, 0, nullptr, nullptr, nullptr, WOWGUID(), 0, WOWGUID(), 0, false, nullptr);
        return;
    }

    FriendList::s_friendList->AddComplained(message->m_sender);
    CDataStore complaint;
    complaint.Put(static_cast<uint32_t>(CMSG_COMPLAINT));
    complaint.Put(static_cast<uint8_t>(0));
    complaint.Put(message->m_sender.m_guid);
    complaint.Put(static_cast<uint32_t>(0));
    complaint.Put(static_cast<uint32_t>(message->m_messageID));
    complaint.Put(static_cast<uint32_t>(0));
    complaint.Finalize();
    ClientServices::Send2(&complaint);
    FrameScript_SignalEvent(SCRIPT_EVENT_CLOSE_INBOX_ITEM, "%d", index + 1);
    CDataStore query;
    query.Put(static_cast<uint32_t>(CMSG_MAIL_GET_LIST));
    query.Put(mailbox.m_guid);
    query.Finalize();
    ClientServices::Send2(&query);
}

// VERIFY: 77c88115 manual
// OFFSET: 0x0056FC80
void CGMailInfo::UpdateStationeryList() {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        return;
    }

    CGMailInfo::m_numStationeries = 0;

    for (uint32_t i = 0; i < CGMailInfo::m_stationeries.m_count; i++) {
        StationeryRec* rec = g_stationeryDB.GetRecord(CGMailInfo::m_stationeries.m_data[i]->m_id);
        CGItem_C* item = player->m_bag.FindItemOfType(rec->m_itemID, BAG_SEARCH_NONE);
        CGMailInfo::m_stationeries.m_data[i]->m_itemGUID = item ? item->m_obj->m_guid : WOWGUID{ 0 };

        if (CGMailInfo::m_stationeries.m_data[i]->m_isDefault || CGMailInfo::m_stationeries.m_data[i]->m_itemGUID) {
            if (g_itemDBCache.GetRecord(rec->m_itemID, WOWGUID{ 0 }, nullptr, nullptr, false)) {
                CGMailInfo::m_numStationeries++;
            }
        }
    }

    qsort(CGMailInfo::m_stationeries.m_data, CGMailInfo::m_stationeries.m_count, sizeof(StationeryInfo*), QSortStationery);
}

// VERIFY: 79517299 manual
// OFFSET: 0x0056FDA0
int32_t CGMailInfo::SetSendMoney(uint32_t money) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (player && player->GetCoinage() >= money) {
        CGMailInfo::m_sendMoney = money;
        FrameScript_SignalEvent(SCRIPT_EVENT_SEND_MAIL_MONEY_CHANGED, nullptr);
        return 1;
    }

    CGGameUI::DisplayError(ERR_NOT_ENOUGH_MONEY);
    return 0;
}

// VERIFY: e2b77feb manual
// OFFSET: 0x0056FE30
void CGMailInfo::MarkAsRead(uint32_t index) {
    if (index >= CGMailInfo::m_numInboxItems || (CGMailInfo::m_inbox.m_data[index]->m_flags & MailboxMessageInfo::FLAGS::READ)) {
        return;
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_MAIL_MARK_AS_READ));
    msg.Put(CGMailInfo::m_object.m_guid);
    msg.Put(static_cast<uint32_t>(CGMailInfo::m_inbox.m_data[index]->m_messageID));
    msg.Finalize();
    ClientServices::Send2(&msg);
    CGMailInfo::m_inbox.m_data[index]->m_flags |= MailboxMessageInfo::FLAGS::READ;
    CGMailInfo::UpdateRecentSenders();

    if (fabs(CGMailInfo::m_nextMailTime) < 0.00000023841858f) {
        uint32_t i;

        for (i = 0; i < CGMailInfo::m_numInboxItems; i++) {
            if (!(CGMailInfo::m_inbox.m_data[i]->m_flags & MailboxMessageInfo::FLAGS::READ)) {
                break;
            }
        }

        if (i >= CGMailInfo::m_numInboxItems) {
            CGMailInfo::m_nextMailTime = -1.0f;
            FrameScript_SignalEvent(SCRIPT_EVENT_UPDATE_PENDING_MAIL, nullptr);
        }
    }

    FrameScript_SignalEvent(SCRIPT_EVENT_MAIL_INBOX_UPDATE, nullptr);
    CGMailInfo::m_doPendingQuery = 1;
}

// VERIFY: 4741646d manual
// OFFSET: 0x0056FF70
void CGMailInfo::QueryNextMailTime() {
    CDataStore msg;
    msg.Put(static_cast<uint32_t>(MSG_QUERY_NEXT_MAIL_TIME));
    msg.Finalize();
    ClientServices::Send2(&msg);
    CGMailInfo::m_nextMailTime = -1.0f;
    CGMailInfo::m_doPendingQuery = 0;
}

// VERIFY: db821221 manual
// OFFSET: 0x0056FFF0
bool CGMailInfo::AddItemToOutgoingMail(uint32_t index, WOWGUID item, WOWGUID container, uint8_t slot) {
    CGItem_C* object = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(item, TYPE_ITEM, __FILE__, __LINE__));

    if (!object) {
        return false;
    }

    if (CGMailInfo::m_lockSendItems) {
        CGGameUI::DisplayError(ERR_CLIENT_LOCKED_OUT);
        return false;
    }

    WOWGUID none = WOWGUID();
    ItemStats_C* stats = g_itemDBCache.GetRecord(object->m_obj->m_entryID, none, nullptr, nullptr, false);

    if (!stats) {
        CGGameUI::DisplayError(ERR_ITEM_NOT_FOUND);
        return false;
    }

    if (object->IsBound()) {
        if (stats->m_bonding == ITEM_BINDING::ITEM_BINDING_QUEST) {
            CGGameUI::DisplayError(ERR_MAIL_QUEST_ITEM);
            return false;
        }

        if (!(stats->m_flags[0] & ITEM_STATIC_FLAGS::ITEM_FLAG_IS_BOUND_TO_ACCOUNT)) {
            CGGameUI::DisplayError(ERR_MAIL_BOUND_ITEM);
            return false;
        }
    }

    if (object->GetItemStaticFlags(0) & ITEM_STATIC_FLAGS::ITEM_FLAG_CONJURED) {
        CGGameUI::DisplayError(ERR_MAIL_CONJURED_ITEM);
        return false;
    }

    if ((object->GetItemStaticFlags(0) & ITEM_STATIC_FLAGS::ITEM_FLAG_REAL_DURATION) || object->m_item->m_itemFieldDuration || stats->m_holidayId) {
        CGGameUI::DisplayError(ERR_MAIL_LIMITED_DURATION_ITEM);
        return false;
    }

    if (object->IsZoneBound() || object->IsInstanceBound()) {
        CGGameUI::DisplayError(ERR_MAIL_CONJURED_ITEM);
        return false;
    }

    if (object->m_obj->m_type & TYPE_CONTAINER) {
        CGBag_C* bag = object->GetBag();

        if (bag && bag->GetNumItems()) {
            CGGameUI::DisplayError(ERR_MAIL_BAG);
            return false;
        }
    }

    uint32_t sendIndex = index;

    if (index == static_cast<uint32_t>(-1)) {
        for (sendIndex = 0; CGMailInfo::GetSendItemGuid(sendIndex); sendIndex++) {
            if (sendIndex + 1 >= CGMailInfo::MAX_SEND_ITEMS) {
                CGGameUI::DisplayError(ERR_MAIL_INVALID_ATTACHMENT_SLOT);
                return false;
            }
        }
    }

    if (sendIndex > CGMailInfo::MAX_SEND_ITEM_INDEX) {
        CGGameUI::DisplayError(ERR_MAIL_INVALID_ATTACHMENT_SLOT);
        return false;
    }

    CGMailInfo::SetSendItem(sendIndex, item, container, slot);
    CGGameUI::LockItem(item);
    SndInterfacePlayItemSound(ITEMSOUND_DROP, object);
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (player) {
        CGItem_C::ItemPurchaseData* purchase = object->m_itemPurchaseData;

        if (purchase && static_cast<int32_t>(purchase->m_purchasePlayedTime - player->GetPlayedTime() + CGItem_C::ItemPurchaseData::REFUND_PERIOD_SECONDS) > 0 && !object->HasEnchantments()) {
            CGMailInfo::m_lockSendItems = 1;
            FrameScript_SignalEvent(SCRIPT_EVENT_MAIL_LOCK_SEND_ITEMS, "%d%s", sendIndex + 1, CGTooltip::GetItemHyperlinkString(object));
        }
    }

    FrameScript_SignalEvent(SCRIPT_EVENT_MAIL_SEND_INFO_UPDATE, nullptr);
    return true;
}

// VERIFY: 1854094b manual
// OFFSET: 0x00570270
void CGMailInfo::ProcessAutoLootAttachments(MailboxMessageInfo* message) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player || player->GetCoinage() < static_cast<uint32_t>(message->m_cod)) {
        CGGameUI::DisplayError(ERR_NOT_ENOUGH_MONEY);
        return;
    }

    uint32_t index = 0;
    MailAttachmentInfo* attachment;

    while (true) {
        attachment = GetAttachment(message, index);

        if (attachment && attachment->m_itemID) {
            break;
        }

        if (++index >= MailboxMessageInfo::MAX_ATTACHMENTS) {
            return;
        }
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_MAIL_TAKE_ITEM));
    msg.Put(CGMailInfo::m_object.m_guid);
    msg.Put(static_cast<uint32_t>(message->m_messageID));
    msg.Put(attachment->m_itemGuid);
    msg.Finalize();
    ClientServices::Send2(&msg);
    CGMailInfo::m_commandPending = 1;

    for (index++; index < MailboxMessageInfo::MAX_ATTACHMENTS; index++) {
        MailAttachmentInfo* next = GetAttachment(message, index);

        if (next && next->m_itemID) {
            CGMailInfo::m_autoLooting = message;
            break;
        }
    }
}

// VERIFY: 6524167f manual
// OFFSET: 0x00570410
void CGMailInfo::AutoLoot(uint32_t index) {
    STORM_ASSERT(!m_autoLooting);

    if (index >= CGMailInfo::m_numInboxItems) {
        return;
    }

    MailboxMessageInfo* message = CGMailInfo::m_inbox.m_data[index];

    if (!message) {
        return;
    }

    if (message->m_money) {
        CDataStore msg;
        msg.Put(static_cast<uint32_t>(CMSG_MAIL_TAKE_MONEY));
        msg.Put(CGMailInfo::m_object.m_guid);
        msg.Put(static_cast<uint32_t>(message->m_messageID));
        msg.Finalize();
        ClientServices::Send2(&msg);
    }

    CGMailInfo::ProcessAutoLootAttachments(message);
}

// VERIFY: 368dc0f5 manual
// OFFSET: 0x005704D0
void CGMailInfo::ReceivedMail(float delay) {
    if (CGMailInfo::m_object) {
        CGMailInfo::m_doPendingQuery = 1;
        return;
    }

    CGMailInfo::QueryNextMailTime();

    if (fnotequal(delay, 0.0f)) {
        if (CGMailInfo::m_nextMailTime < 0.0f || CGMailInfo::m_nextMailTime > delay) {
            CGMailInfo::m_nextMailTime = delay;
        }
    } else {
        CGMailInfo::m_nextMailTime = 0.0f;
        FrameScript_SignalEvent(SCRIPT_EVENT_UPDATE_PENDING_MAIL, nullptr);
    }
}

// VERIFY: a66c7d69 auto
// OFFSET: 0x00571520
void StationeryItemCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    STORM_ASSERT(CGMailInfo::m_pendingStationeryCallbacks); // 12213: "m_pendingStationeryCallbacks"

    if (!--CGMailInfo::m_pendingStationeryCallbacks) {
        CGMailInfo::UpdateStationeryList();
    }
}

// VERIFY: 917228b6 auto
// OFFSET: 0x00571530
void CGMailInfo::EnterWorld() {
    CGMailInfo::m_object = WOWGUID{ 0 };
    memset(CGMailInfo::m_sendItems, 0, sizeof(CGMailInfo::m_sendItems));
    CGMailInfo::m_nextMailTime = -1.0f;
    CGMailInfo::m_sendMoney = 0;
    CGMailInfo::m_lockSendItems = 0;
    CGMailInfo::m_sendPending = 0;
    CGMailInfo::m_numStationeries = 0;
    CGMailInfo::m_selectedStationery = 0;
    CGMailInfo::m_selectedPackage = 0;
    CGMailInfo::m_pendingStationeryCallbacks = 0;
    CGMailInfo::m_numInboxItems = 0;
    CGMailInfo::m_totalInboxItems = 0;
    CGMailInfo::m_nextUpdateTime = 0;
    CGMailInfo::m_commandPending = 0;
    CGMailInfo::m_sendMailShowing = 0;

    for (uint32_t i = 0; i < CGMailInfo::m_stationeries.m_count; i++) {
        if (!g_itemDBCache.GetRecord(CGMailInfo::m_stationeries.m_data[i]->m_itemID, WOWGUID{ 0 }, StationeryItemCallback, nullptr, false)) {
            CGMailInfo::m_pendingStationeryCallbacks++;
        }
    }

    if (!CGMailInfo::m_pendingStationeryCallbacks) {
        CGMailInfo::UpdateStationeryList();
    }

    memset(s_recentSenders, 0, sizeof(s_recentSenders));
    CGMailInfo::QueryNextMailTime();
    CGMailInfo::m_autoLooting = 0;
}

// VERIFY: a233ad46 auto
// OFFSET: 0x0056D290
void CGMailInfo::SetSendItem(uint32_t index, WOWGUID item, WOWGUID container, uint8_t slot) {
    if (index >= CGMailInfo::MAX_SEND_ITEMS) {
        return;
    }

    if (item) {
        for (uint32_t i = 0; i < CGMailInfo::MAX_SEND_ITEMS; i++) {
            if (i != index && CGMailInfo::m_sendItems[i].m_guid == item) {
                memset(&CGMailInfo::m_sendItems[i], 0, sizeof(SendMailItem));
            }
        }
    }

    CGMailInfo::m_sendItems[index].m_guid = item;
    CGMailInfo::m_sendItems[index].m_container = container;
    CGMailInfo::m_sendItems[index].m_slot = slot;
}

// VERIFY: 84774f72 auto
// OFFSET: 0x0056D320
void CGMailInfo::GetSendItem(uint32_t index, WOWGUID& item, WOWGUID& container, uint8_t& slot) {
    if (index >= CGMailInfo::NUM_SEND_ITEM_SLOTS) {
        item = WOWGUID();
        container = WOWGUID();
        slot = 0;
    } else {
        item = CGMailInfo::m_sendItems[index].m_guid;
        container = CGMailInfo::m_sendItems[index].m_container;
        slot = CGMailInfo::m_sendItems[index].m_slot;
    }
}

// VERIFY: 0362ced0 manual
// OFFSET: 0x0056D390
WOWGUID CGMailInfo::GetSendItemGuid(uint32_t index) {
    if (index >= CGMailInfo::NUM_SEND_ITEM_SLOTS) {
        return WOWGUID();
    }

    return CGMailInfo::m_sendItems[index].m_guid;
}

// VERIFY: f68c3d1a auto
// OFFSET: 0x0056D3C0
uint32_t CGMailInfo::GetNumSendItems() {
    uint32_t count = 0;

    for (uint32_t i = 0; i < CGMailInfo::NUM_SEND_ITEM_SLOTS; i++) {
        if (CGMailInfo::m_sendItems[i].m_guid) {
            count++;
        }
    }

    return count;
}

// VERIFY: b8f834cd manual
// OFFSET: 0x00753A10
bool CGMailInfo::IsSendItem(WOWGUID item) {
    if (!item) {
        return false;
    }

    for (uint32_t i = 0; i < CGMailInfo::NUM_SEND_ITEM_SLOTS; i++) {
        if (CGMailInfo::m_sendItems[i].m_guid == item) {
            return true;
        }
    }

    return false;
}

// VERIFY: 35113822 auto
// OFFSET: 0x0056D960
const char* GetSenderName(int32_t entry, int32_t type, WOWGUID guid, int32_t stationery) {
    switch (type) {
        case MAIL_MESSAGE_TYPE_NORMAL:
        case MAIL_MESSAGE_TYPE_CALENDAR: {
            if (stationery == CGMailInfo::GM_STATIONERY_ID) {
                return FrameScript_GetText("GM_EMAIL_NAME", -1, GENDER_NOT_APPLICABLE);
            }

            NameCache* name = g_nameDBCache.GetRecord(guid.m_guid, guid, &SenderNameQueryCallback, nullptr, false);
            return name ? name->m_name : nullptr;
        }

        case MAIL_MESSAGE_TYPE_AUCTION: {
            AuctionHouseRec* auctionHouse = g_auctionHouseDB.GetRecord(entry);

            if (auctionHouse) {
                return auctionHouse->m_name;
            }

            break;
        }

        case MAIL_MESSAGE_TYPE_CREATURE: {
            WOWGUID none = WOWGUID();
            CreatureStats_C* stats = g_creatureDBCache.GetRecord(entry, none, &SenderNameQueryCallback, nullptr, false);

            if (stats) {
                return stats->GetName(0);
            }

            break;
        }

        case MAIL_MESSAGE_TYPE_GAMEOBJECT: {
            WOWGUID none = WOWGUID();
            GameObjectStats_C* stats = g_gameObjectDBCache.GetRecord(entry, none, &SenderNameQueryCallback, nullptr, false);

            if (stats) {
                return stats->GetName(0);
            }

            break;
        }
    }

    return nullptr;
}

// VERIFY: 07864fcc manual
// OFFSET: 0x0056DAA0
void CGMailInfo::ParseInboxSubject(uint32_t messageID) {
    for (uint32_t i = 0; i < CGMailInfo::m_numInboxItems; i++) {
        MailboxMessageInfo* message = CGMailInfo::m_inbox.m_data[i];

        if (message->m_messageID == static_cast<int32_t>(messageID)) {
            CGMailInfo::ParseInboxSubject(message);
            return;
        }
    }
}

// VERIFY: 4c61a80a manual
// OFFSET: 0x0056DAF0
int32_t Packet_MSG_QUERY_NEXT_MAIL_TIME(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    msg->Get(CGMailInfo::m_nextMailTime);
    uint32_t count;
    msg->Get(count);

    for (uint32_t i = 0; i < count; i++) {
        if (i >= CGMailInfo::NUM_RECENT_SENDERS) {
            break;
        }

        MailSenderInfo& sender = s_recentSenders[i];
        msg->Get(sender.m_guid.m_guid);
        msg->Get(reinterpret_cast<uint32_t&>(sender.m_entry));
        msg->Get(reinterpret_cast<uint32_t&>(sender.m_messageType));
        msg->Get(reinterpret_cast<uint32_t&>(sender.m_stationery));
        msg->Get(sender.m_timeLeft);
    }

    for (uint32_t i = count; i < CGMailInfo::NUM_RECENT_SENDERS; i++) {
        MailSenderInfo& sender = s_recentSenders[i];
        sender.m_timeLeft = 0.0f;
        sender.m_guid = WOWGUID();
        sender.m_entry = 0;
        sender.m_messageType = MAIL_MESSAGE_TYPE_NORMAL;
        sender.m_stationery = 0;
    }

    FrameScript_SignalEvent(SCRIPT_EVENT_UPDATE_PENDING_MAIL, nullptr);
    return 1;
}

// VERIFY: 7438366f manual
// OFFSET: 0x00571630
void CGMailInfo::ShutdownGame() {
    uint32_t count = CGMailInfo::m_stationeries.m_count;

    for (uint32_t i = 0; i < count; i++) {
        delete CGMailInfo::m_stationeries.m_data[i];
    }

    CGMailInfo::m_stationeries.Clear();
    count = CGMailInfo::m_inbox.m_count;

    for (uint32_t i = 0; i < count; i++) {
        delete CGMailInfo::m_inbox.m_data[i];
    }

    CGMailInfo::m_inbox.Clear();
    ClientServices::ClearMessageHandler(SMSG_MAIL_COMMAND_RESULT);
    ClientServices::ClearMessageHandler(SMSG_MAIL_LIST_RESULT);
    ClientServices::ClearMessageHandler(MSG_QUERY_NEXT_MAIL_TIME);
    ClientServices::ClearMessageHandler(SMSG_RECEIVED_MAIL);
    ClientServices::ClearMessageHandler(SMSG_SHOW_MAILBOX);
}

// VERIFY: ffc9f0e4 auto
// OFFSET: 0x00571730
void CGMailInfo::CloseMail(bool leavingWorld) {
    CGMailInfo::ClearSendMail(false);

    if (leavingWorld) {
        CGMailInfo::m_object = WOWGUID{ 0 };
        CGMailInfo::m_numInboxItems = 0;
        CGMailInfo::m_totalInboxItems = 0;
        CGMailInfo::m_autoLooting = nullptr;
    } else if (CGMailInfo::m_object.m_guid) {
        CGGameUI::ClearInteractTarget(CGMailInfo::m_object, 0);
        CGMailInfo::m_object = WOWGUID{ 0 };
        CGMailInfo::m_autoLooting = nullptr;
        FrameScript_SignalEvent(SCRIPT_EVENT_MAIL_CLOSED, nullptr);

        if (CGMailInfo::m_doPendingQuery) {
            CGMailInfo::QueryNextMailTime();
        }
    }
}

// VERIFY: 6fccb8fb manual
// OFFSET: 0x00571BE0
void CGMailInfo::LeaveWorld() {
    CGMailInfo::CloseMail(true);

    for (uint32_t i = 0; i < CGMailInfo::m_stationeries.Count(); i++) {
        g_itemDBCache.CancelCallback(CGMailInfo::m_stationeries.m_data[i]->m_itemID, StationeryItemCallback, nullptr);
    }
}

// STATIC: 0x00BEB210
static char s_stationeryTexture[CGMailInfo::TEXTURE_PATH_BUFFER_SIZE];

// STATIC: 0x00BEB318
static char s_packageTexture[CGMailInfo::TEXTURE_PATH_BUFFER_SIZE];

// VERIFY: 27fef505 manual
// OFFSET: 0x0056D5D0
static int32_t Script_GetSendMailMoney(lua_State* L) {
    lua_pushnumber(L, CGMailInfo::m_sendMoney);
    return 1;
}

// VERIFY: 8948f687 manual
// OFFSET: 0x0056D690
static int32_t Script_GetSendMailCOD(lua_State* L) {
    lua_pushnumber(L, CGMailInfo::m_sendCOD);
    return 1;
}

// VERIFY: 8c50aec0 manual
// OFFSET: 0x0056F350
static int32_t Script_HasNewMail(lua_State* L) {
    if (fabsf(CGMailInfo::m_nextMailTime) >= 2.3841858e-7f) {
        lua_pushnil(L);
    } else {
        lua_pushnumber(L, 1.0);
    }

    return 1;
}

// VERIFY: d43f229a manual
// OFFSET: 0x0056D6D0
static int32_t Script_GetInboxNumItems(lua_State* L) {
    lua_pushnumber(L, CGMailInfo::m_numInboxItems);
    lua_pushnumber(L, CGMailInfo::m_totalInboxItems);
    return CGMailInfo::NUM_INBOX_COUNT_RESULTS;
}

// VERIFY: 54d478fd auto
// OFFSET: 0x0056E170
static int32_t Script_GetSelectedStationeryTexture(lua_State* L) {
    const StationeryRec* rec;

    if (CGMailInfo::m_selectedStationery && (rec = g_stationeryDB.GetRecord(CGMailInfo::m_selectedStationery))) {
        lua_pushstring(L, rec->m_texture);
        return 1;
    }

    lua_pushnil(L);
    return 1;
}

// VERIFY: c09e3381 auto
// OFFSET: 0x0056E310
static int32_t Script_SelectPackage(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: SelectPackage(index)");
        return 0;
    }

    int32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
    const PackageRec* rec;

    if (index >= 0 && index < g_packageDB.GetNumRecords() && (rec = &g_packageDB.m_records[index])) {
        CGMailInfo::m_selectedPackage = rec->m_id;
        return 0;
    }

    CGMailInfo::m_selectedPackage = 0;
    return 0;
}

// VERIFY: 699c569f manual
// OFFSET: 0x0056E440
static int32_t Script_CheckInbox(lua_State* L) {
    if (CGMailInfo::m_commandPending) {
        return 0;
    }

    WOWGUID object = CGMailInfo::m_object;

    if (!object) {
        return 0;
    }

    uint32_t now = OsGetAsyncTimeMs();

    if (CGMailInfo::m_nextUpdateTime && static_cast<int32_t>(now - CGMailInfo::m_nextUpdateTime) < 0) {
        FrameScript_SignalEvent(SCRIPT_EVENT_MAIL_INBOX_UPDATE, nullptr);
        return 0;
    }

    CGMailInfo::m_nextUpdateTime = now + CGMailInfo::INBOX_QUERY_INTERVAL_MS;
    CGMailInfo::m_commandPending = 1;
    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_MAIL_GET_LIST));
    msg.Put(object.m_guid);
    msg.Finalize();
    ClientServices::Send2(&msg);
    return 0;
}

// VERIFY: e89f0c93 auto
// OFFSET: 0x0056EDF0
static int32_t Script_TakeInboxMoney(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: TakeInboxMoney(index)");
        return 0;
    }

    if (!CGMailInfo::m_commandPending) {
        WOWGUID object = CGMailInfo::m_object;

        if (object) {
            uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;

            if (index < CGMailInfo::m_numInboxItems) {
                MailboxMessageInfo* mail = CGMailInfo::m_inbox.m_data[index];

                if (mail && mail->m_money) {
                    CDataStore msg;
                    msg.Put(static_cast<uint32_t>(CMSG_MAIL_TAKE_MONEY));
                    msg.Put(object.m_guid);
                    msg.Put(static_cast<uint32_t>(mail->m_messageID));
                    msg.Finalize();
                    ClientServices::Send2(&msg);
                    CGMailInfo::m_commandPending = 1;
                }
            }
        }
    }

    return 0;
}

// VERIFY: 0820303b auto
// OFFSET: 0x0056EEF0
static int32_t Script_TakeInboxTextItem(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: TakeInboxTextItem(index)");
        return 0;
    }

    if (!CGMailInfo::m_commandPending) {
        WOWGUID object = CGMailInfo::m_object;

        if (object) {
            uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;

            if (index < CGMailInfo::m_numInboxItems) {
                MailboxMessageInfo* mail = CGMailInfo::m_inbox.m_data[index];

                if (mail && (SStrLen(mail->m_body) || mail->m_mailTemplateID) && !(mail->m_flags & MailboxMessageInfo::FLAGS::COPIED)) {
                    CDataStore msg;
                    msg.Put(static_cast<uint32_t>(CMSG_MAIL_CREATE_TEXT_ITEM));
                    msg.Put(object.m_guid);
                    msg.Put(static_cast<uint32_t>(mail->m_messageID));
                    msg.Finalize();
                    ClientServices::Send2(&msg);
                    CGMailInfo::m_commandPending = 1;
                }
            }
        }
    }

    return 0;
}

// VERIFY: 0438c98b manual
// OFFSET: 0x0056E0E0
static int32_t Script_SelectStationery(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: SelectStationery(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;

    if (index >= CGMailInfo::m_numStationeries) {
        CGMailInfo::m_selectedStationery = 0;
    } else {
        CGMailInfo::m_selectedStationery = CGMailInfo::m_stationeries.m_data[index]->m_id;
    }

    return 0;
}

// VERIFY: 437ff54e manual
// OFFSET: 0x0056DF80
static int32_t Script_GetStationeryInfo(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetStationeryInfo(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    StationeryInfo* stationery;
    ItemStats_C* stats;
    WOWGUID none = { 0 };

    if (index < CGMailInfo::m_stationeries.Count() && (stationery = CGMailInfo::m_stationeries.m_data[index]) && (stats = g_itemDBCache.GetRecord(stationery->m_itemID, none, nullptr, nullptr, false))) {
        CGItem_C::GetInventoryArtPath(s_stationeryTexture, sizeof(s_stationeryTexture), stats->m_displayId);
        lua_pushstring(L, stats->m_name[0]);
        lua_pushstring(L, s_stationeryTexture);

        if (stationery->m_itemGUID) {
            lua_pushnil(L);
        } else {
            lua_pushnumber(L, stats->m_buyPrice);
        }

        return CGMailInfo::NUM_STATIONERY_INFO_RESULTS;
    }

    lua_pushnil(L);
    lua_pushnil(L);
    lua_pushnil(L);
    return CGMailInfo::NUM_STATIONERY_INFO_RESULTS;
}

// VERIFY: b60ccfe5 auto
// OFFSET: 0x0056D570
static int32_t Script_SetSendMailShowing(lua_State* L) {
    if (lua_type(L, 1) != LUA_TBOOLEAN) {
        luaL_error(L, "Usage: SetSendMailShowing(bool)");
        return 0;
    }

    CGMailInfo::m_sendMailShowing = lua_toboolean(L, 1);
    return 0;
}

// VERIFY: fddd3d55 auto
// OFFSET: 0x0056E210
static int32_t Script_GetPackageInfo(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetPackageInfo(index)");
        return 0;
    }

    int32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
    PackageRec* rec = index >= 0 && index < g_packageDB.GetNumRecords() ? &g_packageDB.m_records[index] : nullptr;
    double cost;

    if (rec) {
        const char* path = ClientDBStringLookup(SLOOKUP_INVENTORYICONPATH);
        SStrPrintf(s_packageTexture, sizeof(s_packageTexture), "%s%s", path, *path ? "\\" : "");
        SStrPack(s_packageTexture, rec->m_icon, sizeof(s_packageTexture));
        lua_pushstring(L, rec->m_name);
        lua_pushstring(L, s_packageTexture);
        cost = rec->m_cost;
    } else {
        lua_pushnil(L);
        lua_pushnil(L);
        cost = 0.0;
    }

    lua_pushnumber(L, cost);
    return CGMailInfo::NUM_PACKAGE_INFO_RESULTS;
}

// VERIFY: 4291f14f auto
// OFFSET: 0x0056E1E0
static int32_t Script_GetNumPackages(lua_State* L) {
    lua_pushnumber(L, g_packageDB.GetNumRecords());
    return 1;
}

// VERIFY: 12b74c11 auto
// OFFSET: 0x00571B00
static int32_t Script_GetSendMailPrice(lua_State* L) {
    uint32_t price = CGMailInfo::POSTAGE_PER_ITEM;
    uint32_t itemPrice = CGMailInfo::POSTAGE_PER_ITEM * CGMailInfo::GetNumSendItems();

    if (itemPrice >= CGMailInfo::POSTAGE_PER_ITEM) {
        price = itemPrice;
    }

    if (CGMailInfo::m_selectedStationery) {
        for (uint32_t i = 0; i < CGMailInfo::m_numStationeries; i++) {
            StationeryInfo* stationery = CGMailInfo::m_stationeries.m_data[i];

            if (stationery->m_id == CGMailInfo::m_selectedStationery) {
                if (!stationery->m_itemGUID) {
                    ItemStats_C* stats = g_itemDBCache.GetRecord(stationery->m_itemID, WOWGUID{ 0 }, nullptr, nullptr, false);

                    if (stats) {
                        price += stats->m_buyPrice;
                    }
                }

                break;
            }
        }
    }

    if (CGMailInfo::m_selectedPackage) {
        PackageRec* rec = g_packageDB.GetRecord(CGMailInfo::m_selectedPackage);

        if (rec) {
            price += rec->m_cost;
        }
    }

    lua_pushnumber(L, price + CGMailInfo::m_sendMoney);
    return 1;
}

// STATIC: 0x00ACE610
// VERIFY: 73554391 auto
// OFFSET: 0x0056D5C0
static int32_t Script_ClearSendMail(lua_State* L) {
    CGMailInfo::ClearSendMail(true);
    return 0;
}

// VERIFY: 0dd80945 auto
// OFFSET: 0x0056D610
static int32_t Script_SetSendMailCOD(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: SetSendMailCOD(amount)");
        return 0;
    }

    double amount = lua_tonumber(L, 1);

    if (CGMailInfo::GetNumSendItems()) {
        CGMailInfo::m_sendCOD = static_cast<uint32_t>(amount);
        FrameScript_SignalEvent(SCRIPT_EVENT_SEND_MAIL_COD_CHANGED, nullptr);
    }

    return 0;
}

// VERIFY: c2469762 manual
// OFFSET: 0x0056E3A0
static int32_t Script_GetSendMailItemLink(lua_State* L) {
    uint32_t index;

    if (lua_isnumber(L, 1)) {
        index = static_cast<int32_t>(lua_tonumber(L, 1) - 1.0);

        if (index >= CGMailInfo::NUM_SEND_ITEM_SLOTS) {
            return 0;
        }
    } else {
        index = 0;
    }

    WOWGUID guid = CGMailInfo::m_sendItems[index].m_guid;

    if (!guid) {
        return 0;
    }

    CGItem_C* item = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(guid, TYPE_ITEM, __FILE__, __LINE__));

    if (!item) {
        return 0;
    }

    lua_pushstring(L, CGTooltip::GetItemHyperlinkString(item));
    return 1;
}

// STATIC: 0x00BEB420
static char s_headerTexture[CGMailInfo::TEXTURE_PATH_BUFFER_SIZE];

// VERIFY: 4a59927a manual
// OFFSET: 0x0056E520
static int32_t Script_GetInboxHeaderInfo(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetInboxHeaderInfo(index)");
        return 0;
    }

    lua_checkstack(L, 13);
    uint32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
    MailboxMessageInfo* message;

    if (index >= CGMailInfo::m_numInboxItems || !(message = CGMailInfo::m_inbox.m_data[index])) {
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        return CGMailInfo::NUM_INBOX_HEADER_INFO_RESULTS;
    }

    uint32_t numAttachments = GetNumAttachments(message);
    MailAttachmentInfo* attachment = numAttachments == 1 ? GetFirstAttachment(message) : nullptr;
    const char* iconPath = ClientDBStringLookup(SLOOKUP_INVENTORYICONPATH);
    SStrPrintf(s_headerTexture, sizeof(s_headerTexture), "%s%s", iconPath, *iconPath ? "\\" : "");
    PackageRec* package = message->m_package ? g_packageDB.GetRecord(message->m_package) : nullptr;

    if (package) {
        SStrPack(s_headerTexture, package->m_icon, sizeof(s_headerTexture));
        lua_pushstring(L, s_headerTexture);
    } else if (numAttachments > 1) {
        SStrPack(s_headerTexture, CGItem_C::GetInventoryArt(CGMailInfo::MULTI_ATTACHMENT_ICON_DISPLAY_ID), sizeof(s_headerTexture));
        lua_pushstring(L, s_headerTexture);
    } else {
        ItemStats_C* stats = nullptr;

        if (attachment && attachment->m_itemID) {
            WOWGUID none = WOWGUID();
            stats = g_itemDBCache.GetRecord(attachment->m_itemID, none, &InboxItemQueryCallback, nullptr, false);
        }

        if (stats) {
            SStrPack(s_headerTexture, CGItem_C::GetInventoryArt(stats->m_displayId), sizeof(s_headerTexture));
            lua_pushstring(L, s_headerTexture);
        } else {
            lua_pushnil(L);
        }
    }

    SStrPrintf(s_headerTexture, sizeof(s_headerTexture), "%s%s", iconPath, *iconPath ? "\\" : "");
    StationeryRec* stationery = g_stationeryDB.GetRecord(message->m_stationery);
    ItemStats_C* stationeryStats = nullptr;

    if (stationery) {
        WOWGUID none = WOWGUID();
        stationeryStats = g_itemDBCache.GetRecord(stationery->m_itemID, none, &InboxItemQueryCallback, nullptr, false);
    }

    if (stationeryStats) {
        SStrPack(s_headerTexture, CGItem_C::GetInventoryArt(stationeryStats->m_displayId), sizeof(s_headerTexture));
        lua_pushstring(L, s_headerTexture);
    } else {
        lua_pushnil(L);
    }

    bool isGM = message->m_stationery == CGMailInfo::GM_STATIONERY_ID;
    lua_pushstring(L, GetSenderName(message->m_senderEntry, message->m_messageType, message->m_sender, message->m_stationery));

    if (message->m_flags & MailboxMessageInfo::FLAGS::COD_PAYMENT) {
        char subject[CGMailInfo::COD_SUBJECT_BUFFER_SIZE];
        SStrPrintf(subject, sizeof(subject), FrameScript_GetText("COD_PAYMENT", -1, GENDER_NOT_APPLICABLE), message->m_subject);
        lua_pushstring(L, subject);
    } else {
        lua_pushstring(L, message->m_subject);
    }

    lua_pushnumber(L, message->m_money);
    lua_pushnumber(L, message->m_cod);
    lua_pushnumber(L, message->m_expireTime);

    if (GetNumAttachments(message)) {
        lua_pushnumber(L, GetNumAttachments(message));
    } else {
        lua_pushnil(L);
    }

    if (message->m_flags & MailboxMessageInfo::FLAGS::READ) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    if ((message->m_flags & MailboxMessageInfo::FLAGS::RETURNED) || (message->m_flags & MailboxMessageInfo::FLAGS::UNKNOWN_200)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    if (message->m_flags & MailboxMessageInfo::FLAGS::COPIED) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    if (message->m_messageType != MAIL_MESSAGE_TYPE_NORMAL || isGM) {
        lua_pushnil(L);

        if (isGM) {
            lua_pushnumber(L, 1.0);
        } else {
            lua_pushnil(L);
        }
    } else {
        lua_pushnumber(L, 1.0);
        lua_pushnil(L);
    }

    if (numAttachments == 1 && attachment) {
        lua_pushnumber(L, static_cast<int32_t>(attachment->m_count));
    } else {
        lua_pushnil(L);
    }

    return CGMailInfo::NUM_INBOX_HEADER_INFO_RESULTS;
}

// VERIFY: 0bc89b80 manual
// OFFSET: 0x0056E9B0
static int32_t Script_GetInboxInvoiceInfo(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetInboxInvoiceInfo(index)");
        return 0;
    }

    uint32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
    MailboxMessageInfo* message;

    if (index >= CGMailInfo::m_numInboxItems || !(message = CGMailInfo::m_inbox.m_data[index]) || !SStrLen(message->m_body) || !message->m_invoiceItemID) {
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        return CGMailInfo::NUM_EMPTY_INBOX_INVOICE_INFO_RESULTS;
    }

    char itemName[CGMailInfo::ITEM_NAME_BUFFER_SIZE];
    CGItem_C::BuildItemName(itemName, sizeof(itemName), message->m_invoiceItemID, message->m_invoiceRandomPropertiesID);
    WOWGUID player = WOWGUID();
    int32_t bid = 0;
    int32_t buyout = 0;
    int32_t deposit = 0;
    int32_t consignment = 0;
    int32_t moneyDelay = 0;
    uint32_t etaTime = 0;

    switch (message->m_invoiceType) {
        case CGMailInfo::INVOICE_TYPE::SELLER:
            sscanf(message->m_body, "%16I64X:%d:%d:%d:%d", &player.m_guid, &bid, &buyout, &deposit, &consignment);
            break;

        case CGMailInfo::INVOICE_TYPE::SELLER_TEMP_INVOICE:
            sscanf(message->m_body, "%16I64X:%d:%d:%d:%d:%d:%d", &player.m_guid, &bid, &buyout, &deposit, &consignment, &moneyDelay, &etaTime);
            break;

        case CGMailInfo::INVOICE_TYPE::BUYER:
            sscanf(message->m_body, "%16I64X:%d:%d", &player.m_guid, &bid, &buyout);
            break;
    }

    WowTime eta;
    WowTime::WowDecodeTime(etaTime, &eta);

    if (message->m_invoiceType == CGMailInfo::INVOICE_TYPE::SELLER) {
        lua_pushstring(L, "seller");
    } else if (message->m_invoiceType == CGMailInfo::INVOICE_TYPE::SELLER_TEMP_INVOICE) {
        lua_pushstring(L, "seller_temp_invoice");
    } else {
        lua_pushstring(L, "buyer");
    }

    lua_pushstring(L, itemName);
    NameCache* name = g_nameDBCache.GetRecord(player.m_guid, player, &InboxItemQueryCallback, nullptr, false);
    lua_pushstring(L, name ? name->m_name : "");
    lua_pushnumber(L, bid);
    lua_pushnumber(L, buyout);
    lua_pushnumber(L, deposit);
    lua_pushnumber(L, consignment);
    lua_pushnumber(L, moneyDelay);
    lua_pushnumber(L, eta.m_hour);
    lua_pushnumber(L, eta.m_minute);
    return CGMailInfo::NUM_INBOX_INVOICE_INFO_RESULTS;
}

// VERIFY: 5d367394 auto
// OFFSET: 0x0056ECA0
static int32_t Script_GetInboxItemLink(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetInboxItemLink(messageIndex, attachIndex)");
        return 0;
    }

    uint32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
    uint32_t attachIndex = lua_isnumber(L, 2) ? static_cast<int32_t>(lua_tonumber(L, 2) - 1.0) : -1;

    if (index >= CGMailInfo::m_numInboxItems) {
        return 0;
    }

    MailboxMessageInfo* message = CGMailInfo::m_inbox.m_data[index];

    if (!message) {
        return 0;
    }

    MailAttachmentInfo* attachment = GetAttachment(message, attachIndex);

    if (!attachment || !attachment->m_itemID) {
        return 0;
    }

    WOWGUID none = WOWGUID();
    ItemStats_C* stats = g_itemDBCache.GetRecord(attachment->m_itemID, none, &InboxItemQueryCallback, nullptr, false);

    if (!stats) {
        return 0;
    }

    lua_pushstring(L, CGTooltip::CreateItemLink(attachment->m_itemID, stats->m_quality, attachment->m_enchantIDs[0], &attachment->m_enchantIDs[2], attachment->m_randomPropertiesID, attachment->m_suffixFactor));
    return 1;
}

// VERIFY: 9102324a auto
// OFFSET: 0x0056F000
static int32_t Script_ReturnInboxItem(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: ReturnInboxItem(index)");
        return 0;
    }

    if (CGMailInfo::m_commandPending) {
        return 0;
    }

    WOWGUID mailbox = CGMailInfo::m_object;

    if (!mailbox) {
        return 0;
    }

    uint32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;

    if (index >= CGMailInfo::m_numInboxItems) {
        return 0;
    }

    MailboxMessageInfo* message = CGMailInfo::m_inbox.m_data[index];

    if (!message || message->m_deletePending || message->m_messageType != MAIL_MESSAGE_TYPE_NORMAL || (!GetNumAttachments(message) && !message->m_money) || (message->m_flags & MailboxMessageInfo::FLAGS::RETURN_BLOCKED_MASK)) {
        return 0;
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_MAIL_RETURN_TO_SENDER));
    msg.Put(mailbox.m_guid);
    msg.Put(static_cast<uint32_t>(message->m_messageID));
    msg.Put(message->m_sender.m_guid);
    msg.Finalize();
    ClientServices::Send2(&msg);
    message->m_deletePending = 1;
    CGMailInfo::m_commandPending = 1;
    return 0;
}

// VERIFY: 4de0ffc3 auto
// OFFSET: 0x0056F140
static int32_t Script_DeleteInboxItem(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: DeleteInboxItem(index)");
        return 0;
    }

    if (CGMailInfo::m_commandPending) {
        return 0;
    }

    WOWGUID mailbox = CGMailInfo::m_object;

    if (!mailbox) {
        return 0;
    }

    uint32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;

    if (index >= CGMailInfo::m_numInboxItems) {
        return 0;
    }

    MailboxMessageInfo* message = CGMailInfo::m_inbox.m_data[index];

    if (!message || message->m_deletePending) {
        return 0;
    }

    if (!(message->m_flags & MailboxMessageInfo::FLAGS::RETURN_BLOCKED_MASK) && message->m_messageType == MAIL_MESSAGE_TYPE_NORMAL && (GetNumAttachments(message) || message->m_money)) {
        return 0;
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_MAIL_DELETE));
    msg.Put(mailbox.m_guid);
    msg.Put(static_cast<uint32_t>(message->m_messageID));
    msg.Put(static_cast<uint32_t>(0));
    msg.Finalize();
    ClientServices::Send2(&msg);
    message->m_deletePending = 1;
    CGMailInfo::m_commandPending = 1;
    return 0;
}

// VERIFY: bbafceb6 auto
// OFFSET: 0x0056F280
static int32_t Script_InboxItemCanDelete(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: InboxItemCanDelete(index)");
        return 0;
    }

    uint32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
    MailboxMessageInfo* message;

    if (index < CGMailInfo::m_numInboxItems && (message = CGMailInfo::m_inbox.m_data[index]) && ((message->m_flags & MailboxMessageInfo::FLAGS::RETURN_BLOCKED_MASK) || message->m_messageType != MAIL_MESSAGE_TYPE_NORMAL || (!GetNumAttachments(message) && !message->m_money))) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: bde1d865 auto
// OFFSET: 0x0056F3A0
static int32_t Script_GetLatestThreeSenders(lua_State* L) {
    int32_t count = 0;

    for (uint32_t i = 0; i < CGMailInfo::NUM_RECENT_SENDERS; i++) {
        MailSenderInfo& sender = s_recentSenders[i];

        if ((sender.m_guid || sender.m_entry) && sender.m_timeLeft <= 0.0f) {
            lua_pushstring(L, GetSenderName(sender.m_entry, sender.m_messageType, sender.m_guid, sender.m_stationery));
            count++;
        }
    }

    return count;
}

// VERIFY: f93ff448 manual
// OFFSET: 0x0056F410
static int32_t Script_RespondMailLockSendItem(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: RespondMailLockSendItem(slot, keepItem)");
        return 0;
    }

    uint32_t slot = lua_tointeger(L, 1) - 1;
    int32_t keepItem = StringToBOOL(L, 2, 0);

    if (!CGMailInfo::m_lockSendItems) {
        return 0;
    }

    CGMailInfo::m_lockSendItems = 0;

    if (keepItem) {
        FrameScript_SignalEvent(SCRIPT_EVENT_MAIL_UNLOCK_SEND_ITEMS, nullptr);
        return 0;
    }

    WOWGUID item;
    WOWGUID container;
    uint8_t itemSlot;
    CGMailInfo::GetSendItem(slot, item, container, itemSlot);
    CGMailInfo::ClearSendItem(slot);

    if (item) {
        CGGameUI::UnlockItem(item);
    }

    FrameScript_SignalEvent(SCRIPT_EVENT_MAIL_SEND_INFO_UPDATE, nullptr);
    FrameScript_SignalEvent(SCRIPT_EVENT_MAIL_UNLOCK_SEND_ITEMS, nullptr);
    return 0;
}

// VERIFY: 4f7f7cdf manual
// OFFSET: 0x00570550
static int32_t Script_ClickSendMailItemButton(lua_State* L) {
    uint32_t index = lua_isnumber(L, 1) ? static_cast<int32_t>(lua_tonumber(L, 1) - 1.0) : -1;

    if (!lua_toboolean(L, 2)) {
        WOWGUID cursorItem;
        WOWGUID cursorContainer;
        uint32_t cursorSlot;
        CGGameUI::GetCursorItem(cursorItem, cursorContainer, cursorSlot);
        WOWGUID item;
        WOWGUID container;
        uint8_t slot;
        CGMailInfo::GetSendItem(index, item, container, slot);

        if (item == cursorItem) {
            CGGameUI::ClearCursor(1, 1);
            return 0;
        }

        if (cursorItem) {
            if (!CGMailInfo::AddItemToOutgoingMail(index, cursorItem, cursorContainer, static_cast<uint8_t>(cursorSlot))) {
                return 0;
            }
        } else {
            CGMailInfo::ClearSendItem(index);
        }

        CGGameUI::SetCursorItem(item, container, slot, 0, 0, 1);
        FrameScript_SignalEvent(SCRIPT_EVENT_MAIL_SEND_INFO_UPDATE, nullptr);
        return 0;
    }

    if (index >= CGMailInfo::NUM_SEND_ITEM_SLOTS) {
        return 0;
    }

    WOWGUID item = CGMailInfo::m_sendItems[index].m_guid;

    if (!item) {
        return 0;
    }

    CGMailInfo::ClearSendItem(index);
    CGGameUI::UnlockItem(item);
    FrameScript_SignalEvent(SCRIPT_EVENT_MAIL_SEND_INFO_UPDATE, nullptr);
    return 0;
}

// VERIFY: f77670df auto
// OFFSET: 0x005706C0
static int32_t Script_SetSendMailMoney(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: SetSendMailMoney(amount)");
        return 0;
    }

    if (CGMailInfo::SetSendMoney(static_cast<int32_t>(lua_tonumber(L, 1)))) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: 987d2cb2 manual
// OFFSET: 0x00570750
static int32_t Script_GetSendMailItem(lua_State* L) {
    uint32_t index;

    if (lua_isnumber(L, 1)) {
        index = static_cast<int32_t>(lua_tonumber(L, 1) - 1.0);

        if (index >= CGMailInfo::NUM_SEND_ITEM_SLOTS) {
            lua_pushnil(L);
            lua_pushnil(L);
            lua_pushnumber(L, 0.0);
            lua_pushnumber(L, 0.0);
            return CGMailInfo::NUM_SEND_MAIL_ITEM_RESULTS;
        }
    } else {
        index = 0;
    }

    WOWGUID guid = CGMailInfo::m_sendItems[index].m_guid;
    CGItem_C* item = guid ? static_cast<CGItem_C*>(ClntObjMgrObjectPtr(guid, TYPE_ITEM, __FILE__, __LINE__)) : nullptr;
    ItemStats_C* stats = nullptr;

    if (item) {
        WOWGUID none = WOWGUID();
        stats = g_itemDBCache.GetRecord(item->m_obj->m_entryID, none, &SendItemQueryCallback, nullptr, false);
    }

    if (!stats) {
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        return CGMailInfo::NUM_SEND_MAIL_ITEM_RESULTS;
    }

    char name[CGMailInfo::ITEM_NAME_BUFFER_SIZE];
    item->GetFullItemName(name, sizeof(name));
    lua_pushstring(L, name);
    char texture[CGMailInfo::TEXTURE_PATH_BUFFER_SIZE];
    CGItem_C::GetInventoryArtPath(texture, sizeof(texture), stats->m_displayId);
    lua_pushstring(L, texture);
    lua_pushnumber(L, item->m_item->m_itemFieldStackCount);
    lua_pushnumber(L, stats->m_inventoryType ? static_cast<int32_t>(stats->m_quality) : -1);
    return CGMailInfo::NUM_SEND_MAIL_ITEM_RESULTS;
}

// VERIFY: 6c063b68 auto
// OFFSET: 0x00570910
static int32_t Script_SendMail(lua_State* L) {
    if (!lua_isstring(L, 1)) {
        luaL_error(L, "Usage: SendMail(target, subject, body)");
        return 0;
    }

    if (CGMailInfo::m_commandPending) {
        return 0;
    }

    WOWGUID mailbox = CGMailInfo::m_object;

    if (!mailbox || CGMailInfo::m_sendPending) {
        return 0;
    }

    const char* target = lua_tolstring(L, 1, nullptr);

    if (!*target || !lua_isstring(L, 2)) {
        return 0;
    }

    const char* subject = lua_tolstring(L, 2, nullptr);

    if (!*subject) {
        return 0;
    }

    const char* body = lua_isstring(L, 3) ? lua_tolstring(L, 3, nullptr) : "";
    int32_t stationery = CGMailInfo::m_selectedStationery;

    if (!stationery) {
        return 0;
    }

    uint32_t count = 0;

    for (uint32_t i = 0; i < CGMailInfo::NUM_SEND_ITEM_SLOTS; i++) {
        WOWGUID guid = CGMailInfo::GetSendItemGuid(i);

        if (!guid) {
            continue;
        }

        count++;
        CGItem_C* item = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(guid, TYPE_ITEM, __FILE__, __LINE__));

        if (!item || item->m_item->m_itemFieldOwner != ClntObjMgrGetActivePlayer()) {
            CGGameUI::DisplayError(static_cast<UIErrors>(GetDisplayErrorByInventoryError(BAG_ITEM_NOT_FOUND)));
            CGMailInfo::ClearSendItem(i);
            FrameScript_SignalEvent(SCRIPT_EVENT_MAIL_SEND_INFO_UPDATE, nullptr);
            return 0;
        }
    }

    int32_t package = count ? CGMailInfo::m_selectedPackage : 0;
    uint32_t money = CGMailInfo::m_sendMoney;
    uint32_t cod = CGMailInfo::m_sendCOD;

    if (money ? cod != 0 : (cod && !count)) {
        return 0;
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_SEND_MAIL));
    msg.Put(mailbox.m_guid);
    msg.PutString(target);
    msg.PutString(subject);
    msg.PutString(body);
    msg.Put(static_cast<uint32_t>(stationery));
    msg.Put(static_cast<uint32_t>(package));
    msg.Put(static_cast<uint8_t>(count));

    for (uint32_t i = 0; i < CGMailInfo::NUM_SEND_ITEM_SLOTS; i++) {
        WOWGUID guid = CGMailInfo::GetSendItemGuid(i);

        if (guid) {
            msg.Put(static_cast<uint8_t>(i));
            msg.Put(guid.m_guid);
        }
    }

    msg.Put(money);
    msg.Put(cod);
    msg.Put(static_cast<uint64_t>(0));
    msg.Put(static_cast<uint8_t>(0));
    msg.Finalize();
    ClientServices::Send2(&msg);
    CGMailInfo::m_sendPending = 1;
    CGMailInfo::m_commandPending = 1;
    return 0;
}

// VERIFY: a7b3383e manual
// OFFSET: 0x00570BD0
static int32_t Script_GetInboxText(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetInboxText(index)");
        return 0;
    }

    uint32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
    MailboxMessageInfo* message;

    if (index >= CGMailInfo::m_numInboxItems || !(message = CGMailInfo::m_inbox.m_data[index])) {
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        return CGMailInfo::NUM_INBOX_TEXT_RESULTS;
    }

    CGMailInfo::MarkAsRead(index);
    char buffer[MailboxMessageInfo::BODY_BUFFER_SIZE];
    char text[MailboxMessageInfo::BODY_BUFFER_SIZE];

    if (!SStrLen(message->m_body)) {
        MailTemplateRec* mailTemplate = message->m_mailTemplateID ? g_mailTemplateDB.GetRecord(message->m_mailTemplateID) : nullptr;

        if (mailTemplate) {
            WOWGUID player = ClntObjMgrGetActivePlayer();
            QuestParserParseText(mailTemplate->m_body, buffer, sizeof(buffer), player, nullptr, 0);
            lua_pushstring(L, buffer);
        } else {
            lua_pushnil(L);
        }
    } else {
        switch (message->m_messageType) {
            case MAIL_MESSAGE_TYPE_AUCTION:
                lua_pushnil(L);
                break;

            case MAIL_MESSAGE_TYPE_NORMAL:
                SStrCopy(text, message->m_body, sizeof(text));
                ProfanityFilter(text, false, false);
                lua_pushstring(L, text);
                break;

            case MAIL_MESSAGE_TYPE_CALENDAR: {
                CGCalendar::GetDateTimeText(buffer, sizeof(buffer), SStrToUnsigned(message->m_body));
                const char* format = FrameScript_GetText((message->m_flags & MailboxMessageInfo::FLAGS::CALENDAR_INVITE_REMOVED) ? "CALENDAR_INVITE_REMOVED_MAIL_BODY" : "CALENDAR_EVENT_REMOVED_MAIL_BODY", -1, GENDER_NOT_APPLICABLE);

                if (!format || !*format) {
                    text[0] = '\0';
                } else {
                    SStrPrintf(text, sizeof(text), format, GetSenderName(message->m_senderEntry, message->m_messageType, message->m_sender, message->m_stationery), message->m_invoiceSubject, buffer);
                }

                lua_pushstring(L, text);
                break;
            }

            default: {
                WOWGUID player = ClntObjMgrGetActivePlayer();
                QuestParserParseText(message->m_body, text, sizeof(text), player, nullptr, 0);
                lua_pushstring(L, text);
                break;
            }
        }
    }

    StationeryRec* stationery = g_stationeryDB.GetRecord(message->m_stationery);

    if (stationery) {
        lua_pushstring(L, stationery->m_texture);
    } else {
        lua_pushnil(L);
    }

    if ((!SStrLen(message->m_body) && !message->m_mailTemplateID) || (message->m_flags & MailboxMessageInfo::FLAGS::COPIED) || message->m_stationery == CGMailInfo::GM_STATIONERY_ID || message->m_messageType == MAIL_MESSAGE_TYPE_CALENDAR || (message->m_messageType == MAIL_MESSAGE_TYPE_AUCTION && !message->m_invoiceItemID)) {
        lua_pushnil(L);
    } else {
        lua_pushnumber(L, 1.0);
    }

    if (message->m_invoiceItemID) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return CGMailInfo::NUM_INBOX_TEXT_RESULTS;
}

// VERIFY: af16e1e0 manual
// OFFSET: 0x00570F10
static int32_t Script_GetInboxItem(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetInboxItem(messageIndex, attachIndex)");
        return 0;
    }

    uint32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
    uint32_t attachIndex = lua_isnumber(L, 2) ? static_cast<int32_t>(lua_tonumber(L, 2) - 1.0) : -1;
    MailAttachmentInfo* attachment = nullptr;

    if (index < CGMailInfo::m_numInboxItems) {
        MailboxMessageInfo* message = CGMailInfo::m_inbox.m_data[index];

        if (message) {
            attachment = GetAttachment(message, attachIndex);
        }
    }

    if (!attachment || !attachment->m_itemID) {
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        lua_pushnil(L);
        return CGMailInfo::NUM_INBOX_ITEM_RESULTS;
    }

    WOWGUID none = WOWGUID();
    ItemStats_C* stats = g_itemDBCache.GetRecord(attachment->m_itemID, none, &InboxItemQueryCallback, nullptr, false);
    char texture[CGMailInfo::TEXTURE_PATH_BUFFER_SIZE];

    if (!stats) {
        lua_pushstring(L, FrameScript_GetText("UNKNOWNOBJECT", -1, GENDER_NOT_APPLICABLE));
        const char* iconPath = ClientDBStringLookup(SLOOKUP_INVENTORYICONPATH);
        SStrPrintf(texture, sizeof(texture), "%s%s%s", iconPath, *iconPath ? "\\" : "", "INV_Misc_QuestionMark");
        lua_pushstring(L, texture);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        lua_pushnil(L);
        return CGMailInfo::NUM_INBOX_ITEM_RESULTS;
    }

    char name[CGMailInfo::ITEM_NAME_BUFFER_SIZE];
    CGItem_C::BuildItemName(name, sizeof(name), attachment->m_itemID, attachment->m_randomPropertiesID);
    lua_pushstring(L, name);
    CGItem_C::GetInventoryArtPath(texture, sizeof(texture), stats->m_displayId);
    lua_pushstring(L, texture);
    lua_pushnumber(L, static_cast<int32_t>(attachment->m_count));
    lua_pushnumber(L, stats->m_inventoryType ? static_cast<int32_t>(stats->m_quality) : -1);
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();
    int32_t error;

    if (!player || player->CanUseItem(stats, error)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return CGMailInfo::NUM_INBOX_ITEM_RESULTS;
}

// VERIFY: 46d21530 auto
// OFFSET: 0x005711C0
static int32_t Script_TakeInboxItem(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: TakeInboxItem(messageIndex, attachIndex)");
        return 0;
    }

    if (CGMailInfo::m_commandPending) {
        return 0;
    }

    WOWGUID mailbox = CGMailInfo::m_object;

    if (!mailbox) {
        return 0;
    }

    uint32_t index = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;

    if (index >= CGMailInfo::m_numInboxItems) {
        return 0;
    }

    MailboxMessageInfo* message = CGMailInfo::m_inbox.m_data[index];

    if (!message) {
        return 0;
    }

    uint32_t attachIndex = lua_isnumber(L, 2) ? static_cast<int32_t>(lua_tonumber(L, 2)) - 1 : -1;
    MailAttachmentInfo* attachment = GetAttachment(message, attachIndex);

    if (!attachment || !attachment->m_itemID) {
        return 0;
    }

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player || player->GetCoinage() < static_cast<uint32_t>(message->m_cod)) {
        CGGameUI::DisplayError(ERR_NOT_ENOUGH_MONEY);
        return 0;
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_MAIL_TAKE_ITEM));
    msg.Put(mailbox.m_guid);
    msg.Put(static_cast<uint32_t>(message->m_messageID));
    msg.Put(attachment->m_itemGuid);
    msg.Finalize();
    ClientServices::Send2(&msg);
    CGMailInfo::m_commandPending = 1;
    return 0;
}

// VERIFY: d282c11a auto
// OFFSET: 0x00571350
static int32_t Script_ComplainInboxItem(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: ComplainInboxItem(index)");
        return 0;
    }

    CGMailInfo::Complain(static_cast<int32_t>(lua_tonumber(L, 1)) - 1);
    return 0;
}

// VERIFY: cf2ffa69 auto
// OFFSET: 0x005713C0
static int32_t Script_CanComplainInboxItem(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: InboxItemCanComplain(index)");
        return 0;
    }

    if (CGMailInfo::CanComplain(static_cast<int32_t>(lua_tonumber(L, 1)) - 1)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: e42e96ea auto
// OFFSET: 0x00571450
static int32_t Script_AutoLootMailItem(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: AutoLootMailItem(index)");
        return 0;
    }

    if (!CGMailInfo::m_commandPending && CGMailInfo::m_object) {
        CGMailInfo::AutoLoot(static_cast<int32_t>(lua_tonumber(L, 1)) - 1);
    }

    return 0;
}

// VERIFY: 3ad96506 auto
// OFFSET: 0x00571A40
static int32_t Script_CloseMail(lua_State* L) {
    CGMailInfo::ClearSendMail(false);

    if (CGMailInfo::m_object) {
        CGGameUI::ClearInteractTarget(CGMailInfo::m_object, 0);
        CGMailInfo::m_object = WOWGUID();
        CGMailInfo::m_autoLooting = nullptr;
        FrameScript_SignalEvent(SCRIPT_EVENT_MAIL_CLOSED, nullptr);

        if (CGMailInfo::m_doPendingQuery) {
            CGMailInfo::QueryNextMailTime();
        }
    }

    return 0;
}

// VERIFY: 0b1d4227 auto
// OFFSET: 0x00571AB0
static int32_t Script_GetNumStationeries(lua_State* L) {
    if (!CGMailInfo::m_pendingStationeryCallbacks) {
        CGMailInfo::UpdateStationeryList();
    }

    lua_pushnumber(L, CGMailInfo::m_numStationeries);
    return 1;
}

static FrameScript_Method s_ScriptFunctions[] = {
    { "CloseMail", &Script_CloseMail },
    { "ClearSendMail", &Script_ClearSendMail },
    { "ClickSendMailItemButton", &Script_ClickSendMailItemButton },
    { "SetSendMailMoney", &Script_SetSendMailMoney },
    { "GetSendMailMoney", &Script_GetSendMailMoney },
    { "SetSendMailCOD", &Script_SetSendMailCOD },
    { "GetSendMailCOD", &Script_GetSendMailCOD },
    { "GetNumStationeries", &Script_GetNumStationeries },
    { "GetStationeryInfo", &Script_GetStationeryInfo },
    { "SelectStationery", &Script_SelectStationery },
    { "GetSelectedStationeryTexture", &Script_GetSelectedStationeryTexture },
    { "GetNumPackages", &Script_GetNumPackages },
    { "GetPackageInfo", &Script_GetPackageInfo },
    { "SelectPackage", &Script_SelectPackage },
    { "GetSendMailItem", &Script_GetSendMailItem },
    { "GetSendMailItemLink", &Script_GetSendMailItemLink },
    { "GetSendMailPrice", &Script_GetSendMailPrice },
    { "SendMail", &Script_SendMail },
    { "CheckInbox", &Script_CheckInbox },
    { "GetInboxNumItems", &Script_GetInboxNumItems },
    { "GetInboxHeaderInfo", &Script_GetInboxHeaderInfo },
    { "GetInboxText", &Script_GetInboxText },
    { "GetInboxInvoiceInfo", &Script_GetInboxInvoiceInfo },
    { "GetInboxItem", &Script_GetInboxItem },
    { "GetInboxItemLink", &Script_GetInboxItemLink },
    { "TakeInboxMoney", &Script_TakeInboxMoney },
    { "TakeInboxItem", &Script_TakeInboxItem },
    { "TakeInboxTextItem", &Script_TakeInboxTextItem },
    { "ReturnInboxItem", &Script_ReturnInboxItem },
    { "DeleteInboxItem", &Script_DeleteInboxItem },
    { "InboxItemCanDelete", &Script_InboxItemCanDelete },
    { "HasNewMail", &Script_HasNewMail },
    { "ComplainInboxItem", &Script_ComplainInboxItem },
    { "CanComplainInboxItem", &Script_CanComplainInboxItem },
    { "GetLatestThreeSenders", &Script_GetLatestThreeSenders },
    { "SetSendMailShowing", &Script_SetSendMailShowing },
    { "AutoLootMailItem", &Script_AutoLootMailItem },
    { "RespondMailLockSendItem", &Script_RespondMailLockSendItem },
};

// VERIFY: d763d4b6 auto
// OFFSET: 0x0056D730
void MailInfoRegisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_RegisterFunction(s_ScriptFunctions[i].name, s_ScriptFunctions[i].method);
    }
}

// VERIFY: 6a19438b auto
// OFFSET: 0x0056D760
void MailInfoUnregisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_UnregisterFunction(s_ScriptFunctions[i].name);
    }
}

// VERIFY: 587c3b2c manual
// OFFSET: 0x0056D4D0
void CGMailInfo::ClearSendMail(bool signal) {
    for (uint32_t i = 0; i < CGMailInfo::NUM_SEND_ITEM_SLOTS; i++) {
        if (CGMailInfo::m_sendItems[i].m_guid) {
            CGGameUI::UnlockItem(CGMailInfo::m_sendItems[i].m_guid);
        }
    }

    memset(CGMailInfo::m_sendItems, 0, sizeof(CGMailInfo::m_sendItems));
    CGMailInfo::m_sendMoney = 0;
    CGMailInfo::m_lockSendItems = 0;
    CGMailInfo::m_sendCOD = 0;
    CGMailInfo::m_sendPending = 0;
    CGMailInfo::m_selectedStationery = 0;
    CGMailInfo::m_selectedPackage = 0;

    if (signal) {
        FrameScript_SignalEvent(SCRIPT_EVENT_SEND_MAIL_MONEY_CHANGED, nullptr);
        FrameScript_SignalEvent(SCRIPT_EVENT_SEND_MAIL_COD_CHANGED, nullptr);
        FrameScript_SignalEvent(SCRIPT_EVENT_MAIL_SEND_SUCCESS, nullptr);
    }
}

// VERIFY: 41ce70d8 auto
// OFFSET: 0x0056DA60
void CGPlayer_C::TalkToMailbox(WOWGUID guid) {
    CGGameUI::SetInteractTarget(guid);
    CGMailInfo::m_object = guid;
    CGMailInfo::ClearSendMail(true);
    FrameScript_SignalEvent(SCRIPT_EVENT_MAIL_SHOW, nullptr);
}
