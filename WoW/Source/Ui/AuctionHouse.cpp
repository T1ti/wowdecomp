#include "AuctionHouse.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "Engine/Source/Base/CDataStore.h"
#include "Engine/Source/FrameScript/FrameScript.h"
#include "Engine/Source/Os/TimeManager.h"
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Source/DB/DBClient/DBCacheInstances.h"
#include "WoW/Source/Game/GameClient/NameCache.h"
#include "WoW/Source/Object/ItemStats.h"
#include "WoW/Source/Object/ObjectClient/Bag_C.h"
#include "WoW/Source/Object/ObjectClient/Item_C.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/Ui/GameUI.h"
#include "WoW/Source/Ui/MailInfo.h"
#include "WoW/Source/Ui/Types.h"
#include "WoW/Source/Ui/UILCD/LCD.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/ClientServices.h"
#include <cstdint>
#include "Engine/Source/FrameScript/FrameScript_Object.h"
#include "Engine/Source/lua-5.1/src/lauxlib.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/DB/Rec/AuctionHouseRec.h"
#include "WoW/Source/UIUtil/Tooltip.h"
#include "WoW/Source/DB/Rec/AuctionHouseRec.h"
#include "WoW/Source/DB/Rec/ItemClassRec.h"
#include "WoW/Source/DB/Rec/ItemSubClassRec.h"
#include "WoW/Source/Net/Types.h"

struct AuctionFindItemsParam {
    /* 0000 */ int32_t m_itemId;
    /* 0004 */ uint32_t m_total;
    /* 0008 */ uint32_t m_wanted;
    /* 000C */ bool m_collect;
};

// STATIC: 0x00A394BC
static const CGAuctionHouse::RUN_TIME s_depositRunTimes[CGAuctionHouse::RUN_TIME::NUM_RUN_TIMES] = { CGAuctionHouse::RUN_TIME::RUN_TIME_SHORT, CGAuctionHouse::RUN_TIME::RUN_TIME_DEFAULT, CGAuctionHouse::RUN_TIME::RUN_TIME_LONG };

// STATIC: 0x00C0E740
uint32_t CGAuctionHouse::m_multisellRemaining;

// STATIC: 0x00C0E748
WOWGUID CGAuctionHouse::m_multisellAuctioneer;

// STATIC: 0x00C0E750
uint32_t CGAuctionHouse::m_multisellBid;

// STATIC: 0x00C0E754
uint32_t CGAuctionHouse::m_multisellBuyout;

// STATIC: 0x00C0E758
CGAuctionHouse::RUN_TIME CGAuctionHouse::m_multisellDuration;

// STATIC: 0x00C0E75C
uint32_t CGAuctionHouse::m_multisellStackSize;

// STATIC: 0x00C0E760
uint32_t CGAuctionHouse::m_multisellTotal;

// STATIC: 0x00C0E764
uint32_t CGAuctionHouse::m_numSellItems;

// STATIC: 0x00C0E768
AuctionSellItem CGAuctionHouse::m_sellItems[CGAuctionHouse::MAX_SELL_ITEMS];

// STATIC: 0x00C0F434
int32_t CGAuctionHouse::m_havePendingSell;

// STATIC: 0x00C0F3F5
uint8_t CGAuctionHouse::m_auctionsTabShowing;

// STATIC: 0x00C0F3F0
int32_t CGAuctionHouse::m_auctionHouseID;

// STATIC: 0x00C0F3E8
WOWGUID CGAuctionHouse::m_auctioneer;

// STATIC: 0x00C0F408
uint32_t CGAuctionHouse::m_numTotalItems;

// STATIC: 0x00C0F410
uint32_t CGAuctionHouse::m_numTotalBid;

// STATIC: 0x00C0F440
TSGrowableArray<AuctionItemInfo> CGAuctionHouse::m_browseList;

// STATIC: 0x00C0F450
TSGrowableArray<AuctionItemInfo> CGAuctionHouse::m_ownerList;

// STATIC: 0x00C0F460
TSGrowableArray<AuctionItemInfo> CGAuctionHouse::m_bidderList;

// STATIC: 0x00ACF628
int32_t CGAuctionHouse::m_desiredDelayTime = CGAuctionHouse::DEFAULT_QUERY_DELAY_MS;

// STATIC: 0x00ACF62C
int32_t CGAuctionHouse::m_selectedBrowseItem = -1;

// STATIC: 0x00ACF630
int32_t CGAuctionHouse::m_selectedOwnedItem = -1;

// STATIC: 0x00ACF634
int32_t CGAuctionHouse::m_selectedBidItem = -1;

// STATIC: 0x00C0E728
uint32_t CGAuctionHouse::m_lastQueryTime[CGAuctionHouse::LIST_TYPE::NUM_LIST_TYPES];

// STATIC: 0x00C0E734
int32_t CGAuctionHouse::m_queryPending[CGAuctionHouse::LIST_TYPE::NUM_LIST_TYPES];

// STATIC: 0x00C0F3F4
uint8_t CGAuctionHouse::m_sellItemSlot;

// STATIC: 0x00C0F3F8
WOWGUID CGAuctionHouse::m_sellItem;

// STATIC: 0x00C0F400
WOWGUID CGAuctionHouse::m_sellItemContainer;

// STATIC: 0x00C0F40C
uint32_t CGAuctionHouse::m_numTotalOwned;

// STATIC: 0x00C0F41C
int32_t CGAuctionHouse::m_canGetOwnerList;

// STATIC: 0x00C0F420
int32_t CGAuctionHouse::m_canGetBidderList;

// STATIC: 0x00C0F424
int32_t CGAuctionHouse::m_pendingBrowseItems;

// STATIC: 0x00C0F428
int32_t CGAuctionHouse::m_pendingOwnedItems;

// STATIC: 0x00C0F42C
int32_t CGAuctionHouse::m_pendingSoldItems;

// STATIC: 0x00C0F430
int32_t CGAuctionHouse::m_pendingBidItems;

// STATIC: 0x00C0F438
int32_t CGAuctionHouse::m_lastBidderPage;

// STATIC: 0x00C0F43C
uint32_t CGAuctionHouse::m_lastBidAmount;

// STATIC: 0x00C0E578
AuctionSortCriteria CGAuctionHouse::m_bidSortCriteria[CGAuctionHouse::MAX_SORT_CRITERIA];

// STATIC: 0x00C0E608
AuctionSortCriteria CGAuctionHouse::m_ownedSortCriteria[CGAuctionHouse::MAX_SORT_CRITERIA];

// STATIC: 0x00C0E698
AuctionSortCriteria CGAuctionHouse::m_listSortCriteria[CGAuctionHouse::MAX_SORT_CRITERIA];

// STATIC: 0x00C0F414
int32_t CGAuctionHouse::m_numOutbidItems;

// STATIC: 0x00C0F418
uint32_t CGAuctionHouse::m_lastGetAllTime;

// STATIC: 0x00C0F470
TSGrowableArray<OutbidItemInfo*> CGAuctionHouse::m_outbidItems;

// VERIFY: de3c2741 manual
// OFFSET: 0x0059B280
AuctionItemInfo* GetListAuction(uint32_t index) {
    if (index >= CGAuctionHouse::m_browseList.m_count) {
        return nullptr;
    }

    return &CGAuctionHouse::m_browseList.m_data[index];
}

// VERIFY: 0061e252 manual
// OFFSET: 0x0059B2A0
AuctionItemInfo* GetOwnerAuction(uint32_t index) {
    if (index >= CGAuctionHouse::m_ownerList.m_count) {
        return nullptr;
    }

    return &CGAuctionHouse::m_ownerList.m_data[index];
}

// VERIFY: 3bbf2e96 manual
// OFFSET: 0x0059B2C0
AuctionItemInfo* GetBidderAuction(uint32_t index) {
    if (index >= CGAuctionHouse::m_bidderList.m_count) {
        return nullptr;
    }

    return &CGAuctionHouse::m_bidderList.m_data[index];
}

// VERIFY: 1c82549b auto
// OFFSET: 0x0059DFB0
void CGAuctionHouse::EnterWorld() {
    if (CGAuctionHouse::m_sellItem) {
        CGGameUI::UnlockItem(CGAuctionHouse::m_sellItem);
        CGAuctionHouse::m_sellItem = WOWGUID();
        CGAuctionHouse::m_sellItemContainer = WOWGUID();
        CGAuctionHouse::m_sellItemSlot = 0;
        FrameScript_SignalEvent(SCRIPT_EVENT_NEW_AUCTION_UPDATE, nullptr);
    }

    CGAuctionHouse::m_lastQueryTime[CGAuctionHouse::LIST_TYPE::BROWSE_LIST] = 0;
    CGAuctionHouse::m_lastQueryTime[CGAuctionHouse::LIST_TYPE::BIDDER_LIST] = 0;
    CGAuctionHouse::m_lastQueryTime[CGAuctionHouse::LIST_TYPE::OWNER_LIST] = 0;
    CGAuctionHouse::m_queryPending[CGAuctionHouse::LIST_TYPE::BROWSE_LIST] = 0;
    CGAuctionHouse::m_queryPending[CGAuctionHouse::LIST_TYPE::BIDDER_LIST] = 0;
    CGAuctionHouse::m_queryPending[CGAuctionHouse::LIST_TYPE::OWNER_LIST] = 0;
    CGAuctionHouse::m_auctioneer = WOWGUID();
    CGAuctionHouse::m_auctionHouseID = 0;
    CGAuctionHouse::m_browseList.m_count = 0;
    CGAuctionHouse::m_numTotalItems = 0;
    CGAuctionHouse::m_numTotalOwned = 0;
    CGAuctionHouse::m_numTotalBid = 0;
    CGAuctionHouse::m_canGetOwnerList = 0;
    CGAuctionHouse::m_canGetBidderList = 0;
    CGAuctionHouse::m_pendingBrowseItems = 0;
    CGAuctionHouse::m_pendingOwnedItems = 0;
    CGAuctionHouse::m_pendingSoldItems = 0;
    CGAuctionHouse::m_pendingBidItems = 0;
    CGAuctionHouse::m_auctionsTabShowing = 0;
    CGAuctionHouse::m_desiredDelayTime = CGAuctionHouse::DEFAULT_QUERY_DELAY_MS;
    CGAuctionHouse::m_selectedBrowseItem = -1;
    CGAuctionHouse::m_selectedOwnedItem = -1;
    CGAuctionHouse::m_selectedBidItem = -1;
}

// VERIFY: d859c970 auto
// OFFSET: 0x0059A280
void CGAuctionHouse::SetSellItem(WOWGUID item, WOWGUID container, uint8_t slot) {
    CGAuctionHouse::m_sellItem = item;
    CGAuctionHouse::m_sellItemContainer = container;
    CGAuctionHouse::m_sellItemSlot = slot;
}

// VERIFY: ece8da77 auto
// OFFSET: 0x0059A2B0
void CGAuctionHouse::GetSellItem(WOWGUID* item, WOWGUID* container, uint8_t* slot) {
    *item = CGAuctionHouse::m_sellItem;
    *container = CGAuctionHouse::m_sellItemContainer;
    *slot = CGAuctionHouse::m_sellItemSlot;
}

// VERIFY: dc362496 manual
// OFFSET: 0x0059A2F0
bool CGAuctionHouse::CanSendQuery(int32_t type) {
    if (type >= CGAuctionHouse::LIST_TYPE::NUM_LIST_TYPES || CGAuctionHouse::m_queryPending[type] > 0) {
        return false;
    }

    return !CGAuctionHouse::m_lastQueryTime[type] || static_cast<int32_t>(OsGetAsyncTimeMs() - CGAuctionHouse::m_lastQueryTime[type] - CGAuctionHouse::m_desiredDelayTime) >= 0;
}

// VERIFY: 82557b75 manual
// OFFSET: 0x0059A340
AuctionSortCriteria* CGAuctionHouse::GetBrowseSortCriteria(uint32_t index) {
    return index < CGAuctionHouse::MAX_SORT_CRITERIA ? &CGAuctionHouse::m_listSortCriteria[index] : nullptr;
}

// VERIFY: 68838e6e manual
// OFFSET: 0x0059A360
AuctionSortCriteria* CGAuctionHouse::GetBidSortCriteria(uint32_t index) {
    return index < CGAuctionHouse::MAX_SORT_CRITERIA ? &CGAuctionHouse::m_bidSortCriteria[index] : nullptr;
}

// VERIFY: 8a8f2619 auto
// OFFSET: 0x0059A380
void Signal_EVENT_AUCTION_ITEM_LIST_UPDATE(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (success) {
        FrameScript_SignalEvent(SCRIPT_EVENT_AUCTION_ITEM_LIST_UPDATE, nullptr);
    }
}

// VERIFY: 9651bd90 auto
// OFFSET: 0x0059A3A0
void Signal_EVENT_AUCTION_OWNED_LIST_UPDATE(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (success) {
        FrameScript_SignalEvent(SCRIPT_EVENT_AUCTION_OWNED_LIST_UPDATE, nullptr);
    }
}

// VERIFY: 43469796 auto
// OFFSET: 0x0059A3C0
void Signal_EVENT_AUCTION_BIDDER_LIST_UPDATE(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (success) {
        FrameScript_SignalEvent(SCRIPT_EVENT_AUCTION_BIDDER_LIST_UPDATE, nullptr);
    }
}

// VERIFY: b21805db auto
// OFFSET: 0x0059A3E0
void AuctionSellItemQueryCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (success) {
        FrameScript_SignalEvent(SCRIPT_EVENT_NEW_AUCTION_UPDATE, nullptr);
    }
}

// VERIFY: fa1bd128 manual
// OFFSET: 0x0059A400
static void AucNotifyCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    AuctionNotifyInfo* info = static_cast<AuctionNotifyInfo*>(param);

    if (success) {
        char name[256];
        CGItem_C::BuildItemName(name, sizeof(name), id, info->m_randomPropertyID);
        CGGameUI::DisplayError(static_cast<UIErrors>(info->m_error), name);

        switch (info->m_error) {
            case ERR_AUCTION_WON_S:
                CGLCD::AuctionWon(name);
                break;

            case ERR_AUCTION_SOLD_S:
                CGLCD::AuctionSold(name);
                break;

            case ERR_AUCTION_EXPIRED_S:
                CGLCD::AuctionExpired(name);
                break;
        }
    }

    delete info;
}

// VERIFY: 944a7872 manual
// OFFSET: 0x0059A4A0
static int32_t ParseAuctionMailSubject(const char* subject, uint32_t* itemId, uint32_t* randomPropertyId, uint32_t* action, uint32_t* auctionId) {
    *itemId = 0;
    *randomPropertyId = 0;
    *action = 0;
    *auctionId = 0;

    int32_t fields = 1;
    *itemId = SStrToInt(subject);

    const char* field = SStrChr(subject + 1, ':');

    if (!field || !*field) {
        return fields;
    }

    *randomPropertyId = SStrToInt(field + 1);
    fields++;
    field = SStrChr(field + 1, ':');

    if (!field || !*field) {
        return fields;
    }

    *action = SStrToInt(field + 1);
    fields++;
    field = SStrChr(field + 1, ':');

    if (!field || !*field) {
        return fields;
    }

    *auctionId = SStrToInt(field + 1);
    return fields + 1;
}

// VERIFY: dd44ff0f auto
// OFFSET: 0x0059A560
void CGAuctionHouse::ClearSellItem() {
    if (CGAuctionHouse::m_sellItem) {
        CGGameUI::UnlockItem(CGAuctionHouse::m_sellItem);
        CGAuctionHouse::m_sellItem = WOWGUID();
        CGAuctionHouse::m_sellItemContainer = WOWGUID();
        CGAuctionHouse::m_sellItemSlot = 0;
        FrameScript_SignalEvent(SCRIPT_EVENT_NEW_AUCTION_UPDATE, nullptr);
    }
}

// VERIFY: 1e8210f6 auto
// OFFSET: 0x0059A5B0
void CGAuctionHouse::ClearBrowseSortCriteria() {
    for (uint32_t i = 0; i < CGAuctionHouse::MAX_SORT_CRITERIA; i++) {
        CGAuctionHouse::m_listSortCriteria[i].m_valid = 0;
    }
}

// VERIFY: cb1e4eed manual
// OFFSET: 0x0059A5E0
void CGAuctionHouse::SetBrowseSortCriteria(int32_t column, bool reverse) {
    uint32_t index = 0;

    while (CGAuctionHouse::m_listSortCriteria[index].m_column != column && CGAuctionHouse::m_listSortCriteria[index].m_valid) {
        index++;

        if (index >= CGAuctionHouse::MAX_SORT_CRITERIA) {
            return;
        }
    }

    for (; index > 0; index--) {
        CGAuctionHouse::m_listSortCriteria[index] = CGAuctionHouse::m_listSortCriteria[index - 1];
    }

    CGAuctionHouse::m_listSortCriteria[0].m_column = static_cast<AuctionSortCriteria::COLUMN>(column);
    CGAuctionHouse::m_listSortCriteria[0].m_reverse = reverse;
    CGAuctionHouse::m_listSortCriteria[0].m_valid = 1;
}

// VERIFY: c8c4b7b4 auto
// OFFSET: 0x0059A660
void CGAuctionHouse::ClearOwnedSortCriteria() {
    for (uint32_t i = 0; i < CGAuctionHouse::MAX_SORT_CRITERIA; i++) {
        CGAuctionHouse::m_ownedSortCriteria[i].m_valid = 0;
    }
}

// VERIFY: 33383a3f manual
// OFFSET: 0x0059A690
void CGAuctionHouse::SetOwnedSortCriteria(int32_t column, bool reverse) {
    uint32_t index = 0;

    while (CGAuctionHouse::m_ownedSortCriteria[index].m_column != column && CGAuctionHouse::m_ownedSortCriteria[index].m_valid) {
        index++;

        if (index >= CGAuctionHouse::MAX_SORT_CRITERIA) {
            return;
        }
    }

    for (; index > 0; index--) {
        CGAuctionHouse::m_ownedSortCriteria[index] = CGAuctionHouse::m_ownedSortCriteria[index - 1];
    }

    CGAuctionHouse::m_ownedSortCriteria[0].m_column = static_cast<AuctionSortCriteria::COLUMN>(column);
    CGAuctionHouse::m_ownedSortCriteria[0].m_reverse = reverse;
    CGAuctionHouse::m_ownedSortCriteria[0].m_valid = 1;
}

// VERIFY: 7719865d auto
// OFFSET: 0x0059A710
void CGAuctionHouse::ClearBidSortCriteria() {
    for (uint32_t i = 0; i < CGAuctionHouse::MAX_SORT_CRITERIA; i++) {
        CGAuctionHouse::m_bidSortCriteria[i].m_valid = 0;
    }
}

// VERIFY: dcb842e3 manual
// OFFSET: 0x0059A740
void CGAuctionHouse::SetBidSortCriteria(int32_t column, bool reverse) {
    uint32_t index = 0;

    while (CGAuctionHouse::m_bidSortCriteria[index].m_column != column && CGAuctionHouse::m_bidSortCriteria[index].m_valid) {
        index++;

        if (index >= CGAuctionHouse::MAX_SORT_CRITERIA) {
            return;
        }
    }

    for (; index > 0; index--) {
        CGAuctionHouse::m_bidSortCriteria[index] = CGAuctionHouse::m_bidSortCriteria[index - 1];
    }

    CGAuctionHouse::m_bidSortCriteria[0].m_column = static_cast<AuctionSortCriteria::COLUMN>(column);
    CGAuctionHouse::m_bidSortCriteria[0].m_reverse = reverse;
    CGAuctionHouse::m_bidSortCriteria[0].m_valid = 1;
}

// VERIFY: 2152aa2c auto
// OFFSET: 0x0059A7C0
const char* CGAuctionHouse::SortTypeToName(int32_t column) {
    switch (column) {
        case AuctionSortCriteria::COLUMN::LEVEL:
            return "level";

        case AuctionSortCriteria::COLUMN::QUALITY:
            return "quality";

        case AuctionSortCriteria::COLUMN::BUYOUT_THEN_BID:
            return "buyoutthenbid";

        case AuctionSortCriteria::COLUMN::DURATION:
            return "duration";

        case AuctionSortCriteria::COLUMN::BID_STATUS:
            return "status";

        case AuctionSortCriteria::COLUMN::NAME:
            return "name";

        case AuctionSortCriteria::COLUMN::MIN_BID_BUYOUT:
            return "minbidbuyout";

        case AuctionSortCriteria::COLUMN::SELLER:
            return "seller";

        case AuctionSortCriteria::COLUMN::BID:
            return "bid";

        case AuctionSortCriteria::COLUMN::QUANTITY:
            return "quantity";

        case AuctionSortCriteria::COLUMN::BUYOUT:
            return "buyout";

        default:
            return nullptr;
    }
}

// VERIFY: 19c49428 auto
// OFFSET: 0x0059A850
bool AuctionSortToColumnIndex(const char* name, AuctionSortCriteria::COLUMN* column) {
    if (!SStrCmpI(name, "quality", STORM_MAX_STR)) {
        *column = AuctionSortCriteria::COLUMN::QUALITY;
        return true;
    }

    if (!SStrCmpI(name, "level", STORM_MAX_STR)) {
        *column = AuctionSortCriteria::COLUMN::LEVEL;
        return true;
    }

    if (!SStrCmpI(name, "duration", STORM_MAX_STR)) {
        *column = AuctionSortCriteria::COLUMN::DURATION;
        return true;
    }

    if (!SStrCmpI(name, "status", STORM_MAX_STR)) {
        *column = AuctionSortCriteria::COLUMN::BID_STATUS;
        return true;
    }

    if (!SStrCmpI(name, "bid", STORM_MAX_STR)) {
        *column = AuctionSortCriteria::COLUMN::BID;
        return true;
    }

    if (!SStrCmpI(name, "name", STORM_MAX_STR)) {
        *column = AuctionSortCriteria::COLUMN::NAME;
        return true;
    }

    if (!SStrCmpI(name, "minbidbuyout", STORM_MAX_STR)) {
        *column = AuctionSortCriteria::COLUMN::MIN_BID_BUYOUT;
        return true;
    }

    if (!SStrCmpI(name, "seller", STORM_MAX_STR)) {
        *column = AuctionSortCriteria::COLUMN::SELLER;
        return true;
    }

    if (!SStrCmpI(name, "buyoutthenbid", STORM_MAX_STR)) {
        *column = AuctionSortCriteria::COLUMN::BUYOUT_THEN_BID;
        return true;
    }

    if (!SStrCmpI(name, "quantity", STORM_MAX_STR)) {
        *column = AuctionSortCriteria::COLUMN::QUANTITY;
        return true;
    }

    if (!SStrCmpI(name, "buyout", STORM_MAX_STR)) {
        *column = AuctionSortCriteria::COLUMN::BUYOUT;
        return true;
    }

    return false;
}

// VERIFY: f11c9771 auto
// OFFSET: 0x0059A9D0
bool CGAuctionHouse::TableNameToType(const char* name, CGAuctionHouse::LIST_TYPE* type) {
    if (!SStrCmpI(name, "list", STORM_MAX_STR)) {
        *type = CGAuctionHouse::LIST_TYPE::BROWSE_LIST;
        return true;
    }

    if (!SStrCmpI(name, "owner", STORM_MAX_STR)) {
        *type = CGAuctionHouse::LIST_TYPE::OWNER_LIST;
        return true;
    }

    if (!SStrCmpI(name, "bidder", STORM_MAX_STR)) {
        *type = CGAuctionHouse::LIST_TYPE::BIDDER_LIST;
        return true;
    }

    return false;
}

// VERIFY: 7e97e9c2 manual
// OFFSET: 0x0059AA50
bool CGAuctionHouse::IsItemForSell(WOWGUID item) {
    if (!CGAuctionHouse::m_havePendingSell) {
        return false;
    }

    for (uint32_t i = 0; i < CGAuctionHouse::m_numSellItems; i++) {
        if (CGAuctionHouse::m_sellItems[i].m_guid == item) {
            return true;
        }
    }

    return false;
}

// VERIFY: 46ea6541 auto
// OFFSET: 0x0059AAA0
void CGAuctionHouse::LockAllSellItems() {
    for (uint32_t i = 0; i < CGAuctionHouse::m_numSellItems; i++) {
        CGGameUI::LockItem(CGAuctionHouse::m_sellItems[i].m_guid);
    }
}

// VERIFY: 97e0b16f auto
// OFFSET: 0x0059AAE0
void CGAuctionHouse::UnlockAllSellItems() {
    for (uint32_t i = 0; i < CGAuctionHouse::m_numSellItems; i++) {
        CGGameUI::UnlockItem(CGAuctionHouse::m_sellItems[i].m_guid);
    }
}

// VERIFY: 675ef94f manual
// OFFSET: 0x0059AB20
void CGAuctionHouse::OnMultisellFailure(bool silent) {
    CGAuctionHouse::m_havePendingSell = 0;
    CGAuctionHouse::UnlockAllSellItems();
    CGAuctionHouse::ClearSellItem();

    if (!silent) {
        FrameScript_SignalEvent(SCRIPT_EVENT_AUCTION_MULTISELL_FAILURE, nullptr);
    }
}

// VERIFY: 48084941 manual
// OFFSET: 0x0059B2E0
void CGAuctionHouse::SetSelectedBrowseItem(uint32_t index) {
    if (index >= CGAuctionHouse::m_browseList.Count()) {
        CGAuctionHouse::m_selectedBrowseItem = -1;
    } else {
        CGAuctionHouse::m_selectedBrowseItem = CGAuctionHouse::m_browseList.m_data[index].m_auctionID;
    }
}

// VERIFY: 12498d60 manual
// OFFSET: 0x0059B320
void CGAuctionHouse::SetSelectedOwnedItem(uint32_t index) {
    if (index >= CGAuctionHouse::m_ownerList.Count()) {
        CGAuctionHouse::m_selectedOwnedItem = -1;
    } else {
        CGAuctionHouse::m_selectedOwnedItem = CGAuctionHouse::m_ownerList.m_data[index].m_auctionID;
    }
}

// VERIFY: 34a62e17 manual
// OFFSET: 0x0059B360
void CGAuctionHouse::SetSelectedBidItem(uint32_t index) {
    if (index >= CGAuctionHouse::m_bidderList.Count()) {
        CGAuctionHouse::m_selectedBidItem = -1;
    } else {
        CGAuctionHouse::m_selectedBidItem = CGAuctionHouse::m_bidderList.m_data[index].m_auctionID;
    }
}

// VERIFY: a196d1d9 manual
// OFFSET: 0x0059B3A0
int32_t CGAuctionHouse::GetSelectedBrowseIndex() {
    if (CGAuctionHouse::m_selectedBrowseItem < 0) {
        return -1;
    }

    for (uint32_t i = 0; i < CGAuctionHouse::m_browseList.Count(); i++) {
        if (CGAuctionHouse::m_browseList.m_data[i].m_auctionID == static_cast<uint32_t>(CGAuctionHouse::m_selectedBrowseItem)) {
            return i;
        }
    }

    return -1;
}

// VERIFY: 8ecf791e manual
// OFFSET: 0x0059B3E0
int32_t CGAuctionHouse::GetSelectedOwnedIndex() {
    if (CGAuctionHouse::m_selectedOwnedItem < 0) {
        return -1;
    }

    for (uint32_t i = 0; i < CGAuctionHouse::m_ownerList.Count(); i++) {
        if (CGAuctionHouse::m_ownerList.m_data[i].m_auctionID == static_cast<uint32_t>(CGAuctionHouse::m_selectedOwnedItem)) {
            return i;
        }
    }

    return -1;
}

// VERIFY: 6c009016 manual
// OFFSET: 0x0059B420
int32_t CGAuctionHouse::GetSelectedBidIndex() {
    if (CGAuctionHouse::m_selectedBidItem < 0) {
        return -1;
    }

    for (uint32_t i = 0; i < CGAuctionHouse::m_bidderList.Count(); i++) {
        if (CGAuctionHouse::m_bidderList.m_data[i].m_auctionID == static_cast<uint32_t>(CGAuctionHouse::m_selectedBidItem)) {
            return i;
        }
    }

    return -1;
}

// VERIFY: cad54c03 manual
// OFFSET: 0x0059B460
static int32_t CheckSortCriteria(AuctionSortCriteria::COLUMN column, const AuctionItemInfo* a, const AuctionItemInfo* b) {
    switch (column) {
        case AuctionSortCriteria::COLUMN::LEVEL: {
            WOWGUID noneA = WOWGUID();
            ItemStats_C* statsA = g_itemDBCache.GetRecord(a->m_itemID, noneA, nullptr, nullptr, false);
            WOWGUID noneB = WOWGUID();
            ItemStats_C* statsB = g_itemDBCache.GetRecord(b->m_itemID, noneB, nullptr, nullptr, false);

            if (!statsA || !statsB) {
                return 0;
            }

            int32_t levelA = static_cast<int32_t>(statsA->m_requiredLevel);

            if (levelA < 1) {
                levelA = 1;
            }

            int32_t levelB = static_cast<int32_t>(statsB->m_requiredLevel);

            if (levelB < 1) {
                levelB = 1;
            }

            if (levelA == levelB) {
                return 0;
            }

            return levelA >= levelB ? 1 : -1;
        }

        case AuctionSortCriteria::COLUMN::QUALITY: {
            WOWGUID noneA = WOWGUID();
            ItemStats_C* statsA = g_itemDBCache.GetRecord(a->m_itemID, noneA, nullptr, nullptr, false);
            WOWGUID noneB = WOWGUID();
            ItemStats_C* statsB = g_itemDBCache.GetRecord(b->m_itemID, noneB, nullptr, nullptr, false);

            if (!statsA || !statsB || statsA->m_quality == statsB->m_quality) {
                return 0;
            }

            return statsA->m_quality < statsB->m_quality ? 1 : -1;
        }

        case AuctionSortCriteria::COLUMN::BUYOUT_THEN_BID: {
            uint32_t bidA = a->m_bid ? a->m_bid : a->m_minBid;
            uint32_t bidB = b->m_bid ? b->m_bid : b->m_minBid;
            uint32_t buyoutA = a->m_buyout ? a->m_buyout : bidA;
            uint32_t buyoutB = b->m_buyout ? b->m_buyout : bidB;

            if (buyoutA != buyoutB) {
                return buyoutA >= buyoutB ? 1 : -1;
            }

            if (bidA == bidB) {
                return 0;
            }

            return bidA >= bidB ? 1 : -1;
        }

        case AuctionSortCriteria::COLUMN::DURATION: {
            if (a->m_sold != b->m_sold) {
                return a->m_sold <= b->m_sold ? 1 : -1;
            }

            if (a->m_expireTime == b->m_expireTime) {
                return 0;
            }

            return a->m_expireTime >= b->m_expireTime ? 1 : -1;
        }

        case AuctionSortCriteria::COLUMN::BID_STATUS: {
            CGAuctionHouse::BIDDER_SORT_RANK statusA;

            if (a->m_bidder == ClntObjMgrGetActivePlayer()) {
                statusA = CGAuctionHouse::BIDDER_SORT_RANK::ACTIVE_PLAYER_MATCH;
            } else if (a->m_bidder) {
                statusA = CGAuctionHouse::BIDDER_SORT_RANK::OTHER_BIDDER;
            } else {
                statusA = CGAuctionHouse::BIDDER_SORT_RANK::NO_BIDDER;
            }

            CGAuctionHouse::BIDDER_SORT_RANK statusB = CGAuctionHouse::BIDDER_SORT_RANK::NO_BIDDER;

            if (b->m_bidder == ClntObjMgrGetActivePlayer()) {
                statusB = CGAuctionHouse::BIDDER_SORT_RANK::ACTIVE_PLAYER_MATCH;
            } else if (b->m_bidder) {
                statusB = CGAuctionHouse::BIDDER_SORT_RANK::OTHER_BIDDER;
            }

            if (statusA == statusB) {
                return 0;
            }

            return statusA < statusB ? 1 : -1;
        }

        case AuctionSortCriteria::COLUMN::NAME: {
            WOWGUID noneA = WOWGUID();
            ItemStats_C* statsA = g_itemDBCache.GetRecord(a->m_itemID, noneA, nullptr, nullptr, false);
            WOWGUID noneB = WOWGUID();
            ItemStats_C* statsB = g_itemDBCache.GetRecord(b->m_itemID, noneB, nullptr, nullptr, false);

            if (!statsA || !statsB) {
                return 0;
            }

            return SStrSortUTF8I(statsA->GetName(0), statsB->GetName(0), STORM_MAX_STR);
        }

        case AuctionSortCriteria::COLUMN::MIN_BID_BUYOUT: {
            uint32_t bidA = a->m_bid ? a->m_bid : a->m_minBid;
            uint32_t bidB = b->m_bid ? b->m_bid : b->m_minBid;
            uint32_t buyoutA = a->m_buyout ? a->m_buyout : bidA;
            uint32_t buyoutB = b->m_buyout ? b->m_buyout : bidB;

            if (buyoutA == buyoutB) {
                return 0;
            }

            return buyoutA >= buyoutB ? 1 : -1;
        }

        case AuctionSortCriteria::COLUMN::SELLER: {
            WOWGUID noneA = WOWGUID();
            NameCache* nameA = g_nameDBCache.GetRecord(a->m_owner.m_guid, noneA, nullptr, nullptr, false);
            WOWGUID noneB = WOWGUID();
            NameCache* nameB = g_nameDBCache.GetRecord(b->m_owner.m_guid, noneB, nullptr, nullptr, false);

            if (nameA && nameB) {
                return SStrCmp(nameA->m_name, nameB->m_name, STORM_MAX_STR);
            }

            if (a->m_owner.m_guid == b->m_owner.m_guid) {
                return 0;
            }

            return a->m_owner.m_guid < b->m_owner.m_guid ? -1 : 1;
        }

        case AuctionSortCriteria::COLUMN::BID: {
            uint32_t bidA = a->m_bid ? a->m_bid : a->m_minBid;
            uint32_t bidB = b->m_bid ? b->m_bid : b->m_minBid;

            if (bidA == bidB) {
                return 0;
            }

            return bidA >= bidB ? 1 : -1;
        }

        case AuctionSortCriteria::COLUMN::QUANTITY: {
            if (a->m_count == b->m_count) {
                return 0;
            }

            return a->m_count >= b->m_count ? 1 : -1;
        }

        case AuctionSortCriteria::COLUMN::BUYOUT: {
            if (a->m_buyout == b->m_buyout) {
                return 0;
            }

            return a->m_buyout >= b->m_buyout ? 1 : -1;
        }

        default:
            return 0;
    }
}

// VERIFY: a6bde7a8 manual
// OFFSET: 0x0059B890
int32_t AuctionListComparer(const void* a, const void* b) {
    for (uint32_t i = 0; i < CGAuctionHouse::MAX_SORT_CRITERIA; i++) {
        int32_t result = CheckSortCriteria(CGAuctionHouse::m_listSortCriteria[i].m_column, static_cast<const AuctionItemInfo*>(a), static_cast<const AuctionItemInfo*>(b));

        if (result) {
            return CGAuctionHouse::m_listSortCriteria[i].m_reverse ? -result : result;
        }
    }

    return 0;
}

// VERIFY: 8d1b1c27 manual
// OFFSET: 0x0059B8E0
int32_t CompareFunction(const void* a, const void* b) {
    for (uint32_t i = 0; i < CGAuctionHouse::MAX_SORT_CRITERIA; i++) {
        int32_t result = CheckSortCriteria(CGAuctionHouse::m_ownedSortCriteria[i].m_column, static_cast<const AuctionItemInfo*>(a), static_cast<const AuctionItemInfo*>(b));

        if (result) {
            return CGAuctionHouse::m_ownedSortCriteria[i].m_reverse ? -result : result;
        }
    }

    return 0;
}

// VERIFY: 7f1b65b0 manual
// OFFSET: 0x0059B930
int32_t AuctionBidderListComparer(const void* a, const void* b) {
    for (uint32_t i = 0; i < CGAuctionHouse::MAX_SORT_CRITERIA; i++) {
        int32_t result = CheckSortCriteria(CGAuctionHouse::m_bidSortCriteria[i].m_column, static_cast<const AuctionItemInfo*>(a), static_cast<const AuctionItemInfo*>(b));

        if (result) {
            return CGAuctionHouse::m_bidSortCriteria[i].m_reverse ? -result : result;
        }
    }

    return 0;
}

// VERIFY: 27279a9d auto
// OFFSET: 0x0059B980
void CGAuctionHouse::ApplyBrowseSort() {
    qsort(CGAuctionHouse::m_browseList.m_data, CGAuctionHouse::m_browseList.Count(), sizeof(AuctionItemInfo), AuctionListComparer);
    FrameScript_SignalEvent(SCRIPT_EVENT_AUCTION_ITEM_LIST_UPDATE, nullptr);
}

// VERIFY: bf9a3158 auto
// OFFSET: 0x0059B9E0
void CGAuctionHouse::ApplyBidderSort() {
    qsort(CGAuctionHouse::m_bidderList.m_data, CGAuctionHouse::m_bidderList.Count(), sizeof(AuctionItemInfo), AuctionBidderListComparer);
    FrameScript_SignalEvent(SCRIPT_EVENT_AUCTION_BIDDER_LIST_UPDATE, nullptr);
}

// VERIFY: 3f8a8a99 manual
// OFFSET: 0x0059BA10
void CGAuctionHouse::ClearOutbidID(int32_t auctionID) {
    for (uint32_t i = 0; i < static_cast<uint32_t>(CGAuctionHouse::m_numOutbidItems); i++) {
        if (CGAuctionHouse::m_outbidItems.m_data[i]->m_auctionID == auctionID) {
            CGAuctionHouse::m_numOutbidItems--;

            for (; i < static_cast<uint32_t>(CGAuctionHouse::m_numOutbidItems); i++) {
                *CGAuctionHouse::m_outbidItems.m_data[i] = *CGAuctionHouse::m_outbidItems.m_data[i + 1];
            }

            return;
        }
    }
}

// VERIFY: cd43ef56 manual
// OFFSET: 0x0059BA80
void CGAuctionHouse::SellNextItem() {
    if (!CGAuctionHouse::m_multisellRemaining) {
        CGAuctionHouse::m_havePendingSell = 0;
        CGAuctionHouse::UnlockAllSellItems();
        CGAuctionHouse::ClearSellItem();
        return;
    }

    CGAuctionHouse::m_multisellRemaining--;

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_AUCTION_SELL_ITEM));
    msg.Put(CGAuctionHouse::m_multisellAuctioneer.m_guid);

    uint32_t remaining = CGAuctionHouse::m_multisellStackSize;
    int32_t itemIndex = CGAuctionHouse::m_numSellItems - 1;

    while (remaining > CGAuctionHouse::m_sellItems[itemIndex].m_count) {
        remaining -= CGAuctionHouse::m_sellItems[itemIndex].m_count;
        itemIndex--;

        if (itemIndex < 0) {
            STORM_ASSERT_RECOVERABLE(itemIndex >= 0);
            CGAuctionHouse::OnMultisellFailure(false);
            return;
        }
    }

    msg.Put(static_cast<uint32_t>(CGAuctionHouse::m_numSellItems - itemIndex));

    for (int32_t i = CGAuctionHouse::m_numSellItems - 1; i > itemIndex; i--) {
        msg.Put(CGAuctionHouse::m_sellItems[i].m_guid.m_guid);
        msg.Put(CGAuctionHouse::m_sellItems[i].m_count);
    }

    msg.Put(CGAuctionHouse::m_sellItems[itemIndex].m_guid.m_guid);
    msg.Put(remaining);

    bool emptied = CGAuctionHouse::m_sellItems[itemIndex].m_count == remaining;
    CGAuctionHouse::m_sellItems[itemIndex].m_count -= remaining;

    if (!emptied) {
        itemIndex++;
    }

    CGAuctionHouse::m_numSellItems = itemIndex;

    msg.Put(CGAuctionHouse::m_multisellBid);
    msg.Put(CGAuctionHouse::m_multisellBuyout);
    msg.Put(CGAuctionHouse::m_multisellDuration);
    msg.Finalize();
    ClientServices::Send2(&msg);
}

// VERIFY: 39c2f087 auto
// OFFSET: 0x0059CB70
void AuctionListItemQueryCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (CGAuctionHouse::m_pendingBrowseItems) {
        CGAuctionHouse::m_pendingBrowseItems--;

        if (CGAuctionHouse::m_pendingBrowseItems) {
            return;
        }
    }

    CGAuctionHouse::ApplyBrowseSort();
}

// VERIFY: 9033446b auto
// OFFSET: 0x0059CBB0
void AuctionOwnedItemQueryCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (CGAuctionHouse::m_pendingOwnedItems) {
        CGAuctionHouse::m_pendingOwnedItems--;

        if (CGAuctionHouse::m_pendingOwnedItems) {
            return;
        }
    }

    if (!CGAuctionHouse::m_pendingSoldItems && CGAuctionHouse::m_queryPending[CGAuctionHouse::LIST_TYPE::OWNER_LIST] <= 0) {
        qsort(CGAuctionHouse::m_ownerList.m_data, CGAuctionHouse::m_ownerList.Count(), sizeof(AuctionItemInfo), CompareFunction);
        FrameScript_SignalEvent(SCRIPT_EVENT_AUCTION_OWNED_LIST_UPDATE, nullptr);
    }
}

// VERIFY: f2909fa8 auto
// OFFSET: 0x0059CBE0
void AuctionOwnedSoldItemQueryCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (CGAuctionHouse::m_pendingSoldItems) {
        CGAuctionHouse::m_pendingSoldItems--;
    }

    if (!CGAuctionHouse::m_pendingOwnedItems && !CGAuctionHouse::m_pendingSoldItems && CGAuctionHouse::m_queryPending[CGAuctionHouse::LIST_TYPE::OWNER_LIST] <= 0) {
        qsort(CGAuctionHouse::m_ownerList.m_data, CGAuctionHouse::m_ownerList.Count(), sizeof(AuctionItemInfo), CompareFunction);
        FrameScript_SignalEvent(SCRIPT_EVENT_AUCTION_OWNED_LIST_UPDATE, nullptr);
    }
}

// VERIFY: 857effd2 auto
// OFFSET: 0x0059CC10
void AuctionBidItemQueryCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    if (CGAuctionHouse::m_pendingBidItems) {
        CGAuctionHouse::m_pendingBidItems--;

        if (CGAuctionHouse::m_pendingBidItems) {
            return;
        }
    }

    CGAuctionHouse::ApplyBidderSort();
}

// VERIFY: 45fce788 manual
// OFFSET: 0x0059CC50
void CGAuctionHouse::GetOwnerList() {
    if (!CGAuctionHouse::m_canGetOwnerList || !CGAuctionHouse::CanSendQuery(CGAuctionHouse::LIST_TYPE::OWNER_LIST)) {
        return;
    }

    CDataStore ownerMsg;
    ownerMsg.Put(static_cast<uint32_t>(CMSG_AUCTION_LIST_OWNER_ITEMS));
    ownerMsg.Put(CGAuctionHouse::m_auctioneer.m_guid);
    ownerMsg.Put(static_cast<uint32_t>(0));
    ownerMsg.Finalize();
    ClientServices::Send2(&ownerMsg);

    CDataStore salesMsg;
    salesMsg.Put(static_cast<uint32_t>(CMSG_AUCTION_LIST_PENDING_SALES));
    salesMsg.Put(CGAuctionHouse::m_auctioneer.m_guid);
    salesMsg.Finalize();
    ClientServices::Send2(&salesMsg);

    CGAuctionHouse::m_queryPending[CGAuctionHouse::LIST_TYPE::OWNER_LIST] += 2;

    if (CGAuctionHouse::m_queryPending[CGAuctionHouse::LIST_TYPE::OWNER_LIST] < 0) {
        CGAuctionHouse::m_queryPending[CGAuctionHouse::LIST_TYPE::OWNER_LIST] = 0;
    }

    CGAuctionHouse::m_lastQueryTime[CGAuctionHouse::LIST_TYPE::OWNER_LIST] = OsGetAsyncTimeMs();
    CGAuctionHouse::m_canGetOwnerList = 0;
}

// VERIFY: 8157fca2 manual
// OFFSET: 0x0059CD90
void RequestListPendingSales() {
    if (!CGAuctionHouse::CanSendQuery(CGAuctionHouse::LIST_TYPE::OWNER_LIST)) {
        return;
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_AUCTION_LIST_PENDING_SALES));
    msg.Put(CGAuctionHouse::m_auctioneer.m_guid);
    msg.Finalize();
    ClientServices::Send2(&msg);

    if (++CGAuctionHouse::m_queryPending[CGAuctionHouse::LIST_TYPE::OWNER_LIST] < 0) {
        CGAuctionHouse::m_queryPending[CGAuctionHouse::LIST_TYPE::OWNER_LIST] = 0;
    }

    CGAuctionHouse::m_lastQueryTime[CGAuctionHouse::LIST_TYPE::OWNER_LIST] = OsGetAsyncTimeMs();
}

// VERIFY: 07dc7173 manual
// OFFSET: 0x0059CE50
void BidderListItems(int32_t page) {
    if (!CGAuctionHouse::m_canGetBidderList) {
        return;
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_AUCTION_LIST_BIDDER_ITEMS));
    msg.Put(CGAuctionHouse::m_auctioneer.m_guid);
    msg.Put(static_cast<uint32_t>(page));

    uint32_t countPos = msg.m_size;
    msg.Put(static_cast<uint32_t>(0));

    uint32_t count = 0;

    for (uint32_t i = 0; i < static_cast<uint32_t>(CGAuctionHouse::m_numOutbidItems); i++) {
        if (CGAuctionHouse::m_outbidItems.m_data[i]->m_auctionHouseID == CGAuctionHouse::m_auctionHouseID) {
            msg.Put(static_cast<uint32_t>(CGAuctionHouse::m_outbidItems.m_data[i]->m_auctionID));
            count++;
        }
    }

    msg.Set(countPos, count);
    msg.Finalize();
    ClientServices::Send2(&msg);

    if (++CGAuctionHouse::m_queryPending[CGAuctionHouse::LIST_TYPE::BIDDER_LIST] < 0) {
        CGAuctionHouse::m_queryPending[CGAuctionHouse::LIST_TYPE::BIDDER_LIST] = 0;
    }

    CGAuctionHouse::m_lastQueryTime[CGAuctionHouse::LIST_TYPE::BIDDER_LIST] = OsGetAsyncTimeMs();
    CGAuctionHouse::m_canGetBidderList = 0;
    CGAuctionHouse::m_lastBidderPage = page;
}

// VERIFY: 997708e3 auto
// OFFSET: 0x0059CF90
void CGAuctionHouse::SortBrowseList(int32_t column) {
    if (CGAuctionHouse::m_listSortCriteria[0].m_column == column && CGAuctionHouse::m_listSortCriteria[0].m_valid) {
        CGAuctionHouse::SetBrowseSortCriteria(column, !CGAuctionHouse::m_listSortCriteria[0].m_reverse);
    } else {
        CGAuctionHouse::SetBrowseSortCriteria(column, false);
    }

    CGAuctionHouse::ApplyBrowseSort();
}

// VERIFY: 6aacb4e0 auto
// OFFSET: 0x0059CFF0
void CGAuctionHouse::SortOwnedList(int32_t column) {
    if (CGAuctionHouse::m_ownedSortCriteria[0].m_column == column && CGAuctionHouse::m_ownedSortCriteria[0].m_valid) {
        CGAuctionHouse::SetOwnedSortCriteria(column, !CGAuctionHouse::m_ownedSortCriteria[0].m_reverse);
    } else {
        CGAuctionHouse::SetOwnedSortCriteria(column, false);
    }

    qsort(CGAuctionHouse::m_ownerList.m_data, CGAuctionHouse::m_ownerList.Count(), sizeof(AuctionItemInfo), CompareFunction);
    FrameScript_SignalEvent(SCRIPT_EVENT_AUCTION_OWNED_LIST_UPDATE, nullptr);
}

// VERIFY: 4d902f57 auto
// OFFSET: 0x0059D050
void CGAuctionHouse::SortBidderList(int32_t column) {
    if (CGAuctionHouse::m_bidSortCriteria[0].m_column == column && CGAuctionHouse::m_bidSortCriteria[0].m_valid) {
        CGAuctionHouse::SetBidSortCriteria(column, !CGAuctionHouse::m_bidSortCriteria[0].m_reverse);
    } else {
        CGAuctionHouse::SetBidSortCriteria(column, false);
    }

    CGAuctionHouse::ApplyBidderSort();
}

// VERIFY: a9ee9c34 manual
// OFFSET: 0x0059D0B0
bool CGAuctionHouse::IsSellItemValid(CGItem_C* item, BOOL showError) {
    UIErrors error;
    WOWGUID none = WOWGUID();
    ItemStats_C* stats = g_itemDBCache.GetRecord(item->m_obj->m_entryID, none, nullptr, nullptr, false);

    if (!stats) {
        error = ERR_ITEM_NOT_FOUND;
    } else if (item->GetMaxDurability() && item->GetDurability() < item->GetMaxDurability()) {
        error = ERR_AUCTION_REPAIR_ITEM;
    } else if (stats->m_spellId[0] && item->m_item->m_itemFieldSpellCharges[0] != stats->m_spellCharges[0]) {
        error = ERR_AUCTION_USED_CHARGES;
    } else if (item->IsBound()) {
        error = stats->m_bonding != ITEM_BINDING::ITEM_BINDING_QUEST ? ERR_AUCTION_BOUND_ITEM : ERR_AUCTION_QUEST_ITEM;
    } else if (item->GetItemStaticFlags(0) & ITEM_STATIC_FLAGS::ITEM_FLAG_CONJURED) {
        error = ERR_AUCTION_CONJURED_ITEM;
    } else if (((item->GetItemStaticFlags(0) & ITEM_STATIC_FLAGS::ITEM_FLAG_REAL_DURATION) && static_cast<int32_t>(stats->m_duration) > 0) || stats->m_holidayId) {
        error = ERR_AUCTION_LIMITED_DURATION_ITEM;
    } else if (item->m_item->m_itemFieldDuration) {
        error = ERR_AUCTION_LIMITED_DURATION_ITEM;
    } else if (item->IsZoneBound() || item->IsInstanceBound()) {
        error = ERR_AUCTION_CONJURED_ITEM;
    } else {
        const CGBag_C* bag;

        if ((item->m_obj->m_type & TYPE_CONTAINER) && (bag = static_cast<const CGItem_C*>(item)->GetBag()) && bag->GetNumItems()) {
            error = ERR_AUCTION_BAG;
        } else if (item->m_item->m_itemFieldFlags & ITEM_DYNAMIC_FLAGS::ITEM_DFLAG_WRAPPED) {
            error = ERR_AUCTION_WRAPPED_ITEM;
        } else if (item->GetItemStaticFlags(0) & ITEM_STATIC_FLAGS::ITEM_FLAG_HAS_LOOT) {
            error = ERR_AUCTION_LOOT_ITEM;
        } else {
            return true;
        }
    }

    if (showError) {
        CGGameUI::DisplayError(error);
    }

    return false;
}

// VERIFY: d1664376 manual
// OFFSET: 0x0059E160
int32_t Packet_SMSG_AUCTION_LIST_RESULT(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    if (--CGAuctionHouse::m_queryPending[CGAuctionHouse::LIST_TYPE::BROWSE_LIST] < 0) {
        CGAuctionHouse::m_queryPending[CGAuctionHouse::LIST_TYPE::BROWSE_LIST] = 0;
    }

    CGAuctionHouse::m_lastQueryTime[CGAuctionHouse::LIST_TYPE::BROWSE_LIST] = OsGetAsyncTimeMs();

    if (CGAuctionHouse::m_pendingBrowseItems) {
        CGAuctionHouse::m_pendingBrowseItems = 0;

        for (uint32_t i = 0; i < CGAuctionHouse::m_browseList.Count(); i++) {
            g_itemDBCache.CancelCallback(CGAuctionHouse::m_browseList.m_data[i].m_itemID, AuctionListItemQueryCallback, nullptr);
        }
    }

    uint32_t count;
    msg->Get(count);
    CGAuctionHouse::m_browseList.SetCount(count);

    uint32_t now = OsGetAsyncTimeMs();

    for (uint32_t i = 0; i < count; i++) {
        AuctionItemInfo* auction = &CGAuctionHouse::m_browseList.m_data[i];
        auction->m_auctionHouseID = CGAuctionHouse::m_auctionHouseID;
        msg->Get(auction->m_auctionID);
        msg->Get(auction->m_itemID);

        for (uint32_t j = 0; j < AuctionItemInfo::NUM_ENCHANTMENTS; j++) {
            msg->Get(auction->m_enchantID[j]);
            msg->Get(auction->m_enchantDuration[j]);
            msg->Get(auction->m_enchantCharges[j]);
        }

        msg->Get(auction->m_randomPropertyID);
        msg->Get(auction->m_suffixFactor);
        msg->Get(auction->m_count);
        msg->Get(auction->m_spellCharges);
        msg->Get(auction->m_flags);
        msg->Get(auction->m_owner.m_guid);
        msg->Get(auction->m_minBid);
        msg->Get(auction->m_minIncrement);
        msg->Get(auction->m_buyout);

        uint32_t timeLeft = 0;
        msg->Get(timeLeft);
        auction->m_expireTime = now + timeLeft;

        msg->Get(auction->m_bidder.m_guid);
        msg->Get(auction->m_bid);
        auction->m_sold = AuctionItemInfo::SALE_STATE::UNSOLD;

        WOWGUID none = WOWGUID();

        if (!g_itemDBCache.GetRecord(auction->m_itemID, none, AuctionListItemQueryCallback, nullptr, false)) {
            CGAuctionHouse::m_pendingBrowseItems++;
        }
    }

    msg->Get(CGAuctionHouse::m_numTotalItems);
    msg->Get(reinterpret_cast<uint32_t&>(CGAuctionHouse::m_desiredDelayTime));

    if (!CGAuctionHouse::m_pendingBrowseItems) {
        CGAuctionHouse::ApplyBrowseSort();
    }

    return 1;
}

// VERIFY: 143f6b55 manual
// OFFSET: 0x0059E480
int32_t Packet_SMSG_AUCTION_OWNER_LIST_RESULT(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    if (--CGAuctionHouse::m_queryPending[CGAuctionHouse::LIST_TYPE::OWNER_LIST] < 0) {
        CGAuctionHouse::m_queryPending[CGAuctionHouse::LIST_TYPE::OWNER_LIST] = 0;
    }

    CGAuctionHouse::m_lastQueryTime[CGAuctionHouse::LIST_TYPE::OWNER_LIST] = OsGetAsyncTimeMs();

    uint32_t kept = 0;

    for (uint32_t i = 0; i < CGAuctionHouse::m_ownerList.Count(); i++) {
        AuctionItemInfo* auction = &CGAuctionHouse::m_ownerList.m_data[i];

        if (!auction->m_sold) {
            if (CGAuctionHouse::m_pendingOwnedItems) {
                g_itemDBCache.CancelCallback(auction->m_itemID, AuctionOwnedItemQueryCallback, nullptr);
            }
        } else {
            if (i != kept) {
                memcpy(&CGAuctionHouse::m_ownerList.m_data[kept], auction, sizeof(AuctionItemInfo));
            }

            kept++;
        }
    }

    CGAuctionHouse::m_ownerList.SetCount(kept);
    CGAuctionHouse::m_pendingOwnedItems = 0;

    uint32_t count;
    msg->Get(count);

    if (CGAuctionHouse::m_ownerList.Count() + count > CGAuctionHouse::m_ownerList.m_alloc) {
        CGAuctionHouse::m_ownerList.ReallocData(CGAuctionHouse::m_ownerList.Count() + count);
    }

    uint32_t now = OsGetAsyncTimeMs();

    for (uint32_t i = 0; i < count; i++) {
        uint32_t index = kept + i;
        CGAuctionHouse::m_ownerList.SetCount(index + 1);

        AuctionItemInfo* auction = &CGAuctionHouse::m_ownerList.m_data[index];
        auction->m_auctionHouseID = CGAuctionHouse::m_auctionHouseID;
        msg->Get(auction->m_auctionID);
        msg->Get(auction->m_itemID);

        for (uint32_t j = 0; j < AuctionItemInfo::NUM_ENCHANTMENTS; j++) {
            msg->Get(auction->m_enchantID[j]);
            msg->Get(auction->m_enchantDuration[j]);
            msg->Get(auction->m_enchantCharges[j]);
        }

        msg->Get(auction->m_randomPropertyID);
        msg->Get(auction->m_suffixFactor);
        msg->Get(auction->m_count);
        msg->Get(auction->m_spellCharges);
        msg->Get(auction->m_flags);
        msg->Get(auction->m_owner.m_guid);
        msg->Get(auction->m_minBid);
        msg->Get(auction->m_minIncrement);
        msg->Get(auction->m_buyout);

        uint32_t timeLeft = 0;
        msg->Get(timeLeft);
        auction->m_expireTime = now + timeLeft;

        msg->Get(auction->m_bidder.m_guid);
        msg->Get(auction->m_bid);
        auction->m_sold = AuctionItemInfo::SALE_STATE::UNSOLD;

        WOWGUID none = WOWGUID();

        if (!g_itemDBCache.GetRecord(auction->m_itemID, none, AuctionOwnedItemQueryCallback, nullptr, false)) {
            CGAuctionHouse::m_pendingOwnedItems++;
        }
    }

    msg->Get(CGAuctionHouse::m_numTotalOwned);
    msg->Get(reinterpret_cast<uint32_t&>(CGAuctionHouse::m_desiredDelayTime));

    if (!CGAuctionHouse::m_pendingOwnedItems && !CGAuctionHouse::m_pendingSoldItems && CGAuctionHouse::m_queryPending[CGAuctionHouse::LIST_TYPE::OWNER_LIST] <= 0) {
        qsort(CGAuctionHouse::m_ownerList.m_data, CGAuctionHouse::m_ownerList.Count(), sizeof(AuctionItemInfo), CompareFunction);
        FrameScript_SignalEvent(SCRIPT_EVENT_AUCTION_OWNED_LIST_UPDATE, nullptr);
    }

    return 1;
}

// VERIFY: 2b014930 manual
// OFFSET: 0x0059E880
int32_t Packet_SMSG_AUCTION_LIST_PENDING_SALES(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    if (--CGAuctionHouse::m_queryPending[CGAuctionHouse::LIST_TYPE::OWNER_LIST] < 0) {
        CGAuctionHouse::m_queryPending[CGAuctionHouse::LIST_TYPE::OWNER_LIST] = 0;
    }

    CGAuctionHouse::m_lastQueryTime[CGAuctionHouse::LIST_TYPE::OWNER_LIST] = OsGetAsyncTimeMs();

    uint32_t kept = 0;

    for (uint32_t i = 0; i < CGAuctionHouse::m_ownerList.Count(); i++) {
        AuctionItemInfo* auction = &CGAuctionHouse::m_ownerList.m_data[i];

        if (auction->m_sold == AuctionItemInfo::SALE_STATE::SOLD) {
            if (CGAuctionHouse::m_pendingSoldItems) {
                g_itemDBCache.CancelCallback(auction->m_itemID, AuctionOwnedSoldItemQueryCallback, nullptr);
            }
        } else {
            if (i != kept) {
                memcpy(&CGAuctionHouse::m_ownerList.m_data[kept], auction, sizeof(AuctionItemInfo));
            }

            kept++;
        }
    }

    CGAuctionHouse::m_ownerList.SetCount(kept);
    CGAuctionHouse::m_pendingSoldItems = 0;

    uint32_t count;
    msg->Get(count);

    if (CGAuctionHouse::m_ownerList.Count() + count > CGAuctionHouse::m_ownerList.m_alloc) {
        CGAuctionHouse::m_ownerList.ReallocData(CGAuctionHouse::m_ownerList.Count() + count);
    }

    uint32_t now = OsGetAsyncTimeMs();
    uint32_t index = kept;

    for (uint32_t i = 0; i < count; i++) {
        char subject[256];
        char body[256];
        uint32_t mailId;
        uint32_t mailTemplate;
        float daysLeft;
        msg->GetString(subject, sizeof(subject));
        msg->GetString(body, sizeof(body));
        msg->Get(mailId);
        msg->Get(mailTemplate);
        msg->Get(daysLeft);

        uint32_t itemId;
        uint32_t randomPropertyId;
        uint32_t action;
        uint32_t auctionId;

        if (ParseAuctionMailSubject(subject, &itemId, &randomPropertyId, &action, &auctionId) != 4 || action != CGMailInfo::INVOICE_TYPE::SELLER) {
            continue;
        }

        uint64_t buyer = 0;
        int32_t bid = 0;
        int32_t buyout = 0;
        int32_t deposit = 0;
        int32_t consignment = 0;
        sscanf(body, "%16I64X:%d:%d:%d:%d", &buyer, &bid, &buyout, &deposit, &consignment);

        CGAuctionHouse::m_ownerList.SetCount(index + 1);

        AuctionItemInfo* auction = &CGAuctionHouse::m_ownerList.m_data[index];
        auction->m_auctionHouseID = CGAuctionHouse::m_auctionHouseID;
        auction->m_auctionID = auctionId;
        auction->m_itemID = itemId;

        for (uint32_t j = 0; j < AuctionItemInfo::NUM_ENCHANTMENTS; j++) {
            auction->m_enchantID[j] = 0;
            auction->m_enchantDuration[j] = 0;
            auction->m_enchantCharges[j] = 0;
        }

        auction->m_randomPropertyID = randomPropertyId;
        auction->m_suffixFactor = 0;
        auction->m_count = 0;
        auction->m_spellCharges = 0;
        auction->m_flags = 0;
        auction->m_owner = ClntObjMgrGetActivePlayer();
        auction->m_minBid = 0;
        auction->m_minIncrement = 0;
        auction->m_buyout = buyout;
        auction->m_expireTime = now - static_cast<int64_t>(daysLeft * -86400000.0);
        auction->m_bidder.m_guid = buyer;
        auction->m_bid = bid;
        auction->m_sold = AuctionItemInfo::SALE_STATE::SOLD;

        WOWGUID none = WOWGUID();

        if (!g_itemDBCache.GetRecord(auction->m_itemID, none, AuctionOwnedSoldItemQueryCallback, nullptr, false)) {
            CGAuctionHouse::m_pendingSoldItems++;
        }

        index++;
    }

    if (!CGAuctionHouse::m_pendingOwnedItems && !CGAuctionHouse::m_pendingSoldItems && CGAuctionHouse::m_queryPending[CGAuctionHouse::LIST_TYPE::OWNER_LIST] <= 0) {
        qsort(CGAuctionHouse::m_ownerList.m_data, CGAuctionHouse::m_ownerList.Count(), sizeof(AuctionItemInfo), CompareFunction);
        FrameScript_SignalEvent(SCRIPT_EVENT_AUCTION_OWNED_LIST_UPDATE, nullptr);
    }

    return 1;
}

// VERIFY: 6dc0db61 manual
// OFFSET: 0x0059ECD0
int32_t Packet_SMSG_AUCTION_BIDDER_LIST_RESULT(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    if (--CGAuctionHouse::m_queryPending[CGAuctionHouse::LIST_TYPE::BIDDER_LIST] < 0) {
        CGAuctionHouse::m_queryPending[CGAuctionHouse::LIST_TYPE::BIDDER_LIST] = 0;
    }

    CGAuctionHouse::m_lastQueryTime[CGAuctionHouse::LIST_TYPE::BIDDER_LIST] = OsGetAsyncTimeMs();

    if (CGAuctionHouse::m_pendingBidItems) {
        CGAuctionHouse::m_pendingBidItems = 0;

        for (uint32_t i = 0; i < CGAuctionHouse::m_bidderList.Count(); i++) {
            g_itemDBCache.CancelCallback(CGAuctionHouse::m_bidderList.m_data[i].m_itemID, AuctionBidItemQueryCallback, nullptr);
        }
    }

    uint32_t count;
    msg->Get(count);
    CGAuctionHouse::m_bidderList.SetCount(count);

    uint32_t now = OsGetAsyncTimeMs();

    for (uint32_t i = 0; i < count; i++) {
        AuctionItemInfo* auction = &CGAuctionHouse::m_bidderList.m_data[i];
        auction->m_auctionHouseID = CGAuctionHouse::m_auctionHouseID;
        msg->Get(auction->m_auctionID);
        msg->Get(auction->m_itemID);

        for (uint32_t j = 0; j < AuctionItemInfo::NUM_ENCHANTMENTS; j++) {
            msg->Get(auction->m_enchantID[j]);
            msg->Get(auction->m_enchantDuration[j]);
            msg->Get(auction->m_enchantCharges[j]);
        }

        msg->Get(auction->m_randomPropertyID);
        msg->Get(auction->m_suffixFactor);
        msg->Get(auction->m_count);
        msg->Get(auction->m_spellCharges);
        msg->Get(auction->m_flags);
        msg->Get(auction->m_owner.m_guid);
        msg->Get(auction->m_minBid);
        msg->Get(auction->m_minIncrement);
        msg->Get(auction->m_buyout);

        uint32_t timeLeft = 0;
        msg->Get(timeLeft);
        auction->m_expireTime = now + timeLeft;

        msg->Get(auction->m_bidder.m_guid);
        msg->Get(auction->m_bid);
        auction->m_sold = AuctionItemInfo::SALE_STATE::UNSOLD;

        WOWGUID none = WOWGUID();

        if (!g_itemDBCache.GetRecord(auction->m_itemID, none, AuctionBidItemQueryCallback, nullptr, false)) {
            CGAuctionHouse::m_pendingBidItems++;
        }
    }

    msg->Get(CGAuctionHouse::m_numTotalBid);
    msg->Get(reinterpret_cast<uint32_t&>(CGAuctionHouse::m_desiredDelayTime));

    if (count != CGAuctionHouse::m_numTotalBid) {
        CGAuctionHouse::m_canGetBidderList = 1;
    }

    if (!CGAuctionHouse::m_pendingBidItems) {
        CGAuctionHouse::ApplyBidderSort();
    }

    return 1;
}

// VERIFY: db534163 manual
// OFFSET: 0x0059F000
void CGAuctionHouse::SetAuctioneer(WOWGUID auctioneer, int32_t auctionHouseID) {
    CGGameUI::SetInteractTarget(auctioneer);
    CGAuctionHouse::m_auctionHouseID = auctionHouseID;
    CGAuctionHouse::m_lastQueryTime[CGAuctionHouse::LIST_TYPE::BROWSE_LIST] = 0;
    CGAuctionHouse::m_lastQueryTime[CGAuctionHouse::LIST_TYPE::BIDDER_LIST] = 0;
    CGAuctionHouse::m_lastQueryTime[CGAuctionHouse::LIST_TYPE::OWNER_LIST] = 0;
    CGAuctionHouse::m_queryPending[CGAuctionHouse::LIST_TYPE::BROWSE_LIST] = 0;
    CGAuctionHouse::m_queryPending[CGAuctionHouse::LIST_TYPE::BIDDER_LIST] = 0;
    CGAuctionHouse::m_queryPending[CGAuctionHouse::LIST_TYPE::OWNER_LIST] = 0;
    CGAuctionHouse::m_canGetOwnerList = 1;
    CGAuctionHouse::m_canGetBidderList = 1;
    CGAuctionHouse::m_auctioneer = auctioneer;
    CGAuctionHouse::m_desiredDelayTime = CGAuctionHouse::DEFAULT_QUERY_DELAY_MS;
    CGAuctionHouse::m_browseList.Clear();
    CGAuctionHouse::m_numTotalItems = 0;
    CGAuctionHouse::m_ownerList.Clear();
    CGAuctionHouse::m_numTotalOwned = 0;
    CGAuctionHouse::m_bidderList.Clear();
    CGAuctionHouse::m_numTotalBid = 0;
    CGAuctionHouse::m_lastBidderPage = 0;
    CGAuctionHouse::ClearSellItem();
    FrameScript_SignalEvent(SCRIPT_EVENT_AUCTION_HOUSE_SHOW, nullptr);
}

// VERIFY: eaf143bf manual
// OFFSET: 0x0059F150
void CGAuctionHouse::CloseAuctionHouse() {
    if (!CGAuctionHouse::m_auctioneer) {
        return;
    }

    FrameScript_SignalEvent(SCRIPT_EVENT_AUCTION_HOUSE_CLOSED, nullptr);

    if (CGAuctionHouse::m_havePendingSell) {
        CGAuctionHouse::OnMultisellFailure(false);
    }

    CGGameUI::ClearInteractTarget(CGAuctionHouse::m_auctioneer, 0);
    CGAuctionHouse::m_auctioneer = WOWGUID();
    CGAuctionHouse::m_auctionHouseID = 0;
    CGAuctionHouse::m_canGetOwnerList = 0;
    CGAuctionHouse::m_browseList.Clear();
    CGAuctionHouse::m_ownerList.Clear();
    CGAuctionHouse::m_bidderList.Clear();
    CGAuctionHouse::m_canGetBidderList = 0;
    CGAuctionHouse::ClearSellItem();
}

// VERIFY: 3f70f54a manual
// OFFSET: 0x0059F240
void CGAuctionHouse::AddOutbidID(int32_t auctionHouseID, int32_t auctionID) {
    uint32_t capacity = CGAuctionHouse::m_outbidItems.Count();

    if (static_cast<uint32_t>(CGAuctionHouse::m_numOutbidItems) >= capacity) {
        CGAuctionHouse::m_outbidItems.SetCount(2 * capacity);

        for (uint32_t i = capacity; i < 2 * capacity; i++) {
            CGAuctionHouse::m_outbidItems.m_data[i] = static_cast<OutbidItemInfo*>(SMemAlloc(sizeof(OutbidItemInfo), __FILE__, __LINE__, 0));
        }
    }

    CGAuctionHouse::m_outbidItems.m_data[CGAuctionHouse::m_numOutbidItems]->m_auctionHouseID = auctionHouseID;
    CGAuctionHouse::m_outbidItems.m_data[CGAuctionHouse::m_numOutbidItems]->m_auctionID = auctionID;
    CGAuctionHouse::m_numOutbidItems++;
}

// VERIFY: b6d03a91 manual
// OFFSET: 0x0059F2F0
void CGAuctionHouse::AuctionItemExpired(int32_t auctionID) {
    for (uint32_t i = 0; i < CGAuctionHouse::m_browseList.Count(); i++) {
        if (CGAuctionHouse::m_browseList.m_data[i].m_auctionID == static_cast<uint32_t>(auctionID)) {
            if (i < CGAuctionHouse::m_browseList.Count() - 1) {
                memmove(&CGAuctionHouse::m_browseList.m_data[i], &CGAuctionHouse::m_browseList.m_data[i + 1], sizeof(AuctionItemInfo) * (CGAuctionHouse::m_browseList.Count() - i - 1));
            }

            CGAuctionHouse::m_browseList.SetCount(CGAuctionHouse::m_browseList.Count() - 1);
            CGAuctionHouse::m_numTotalItems--;

            if (!CGAuctionHouse::m_pendingBrowseItems) {
                FrameScript_SignalEvent(SCRIPT_EVENT_AUCTION_ITEM_LIST_UPDATE, nullptr);
            }

            break;
        }
    }

    for (uint32_t i = 0; i < CGAuctionHouse::m_ownerList.Count(); i++) {
        if (CGAuctionHouse::m_ownerList.m_data[i].m_auctionID == static_cast<uint32_t>(auctionID)) {
            if (i < CGAuctionHouse::m_ownerList.Count() - 1) {
                memmove(&CGAuctionHouse::m_ownerList.m_data[i], &CGAuctionHouse::m_ownerList.m_data[i + 1], sizeof(AuctionItemInfo) * (CGAuctionHouse::m_ownerList.Count() - i - 1));
            }

            CGAuctionHouse::m_ownerList.SetCount(CGAuctionHouse::m_ownerList.Count() - 1);
            CGAuctionHouse::m_numTotalOwned--;
            RequestListPendingSales();
            break;
        }
    }

    for (uint32_t i = 0; i < CGAuctionHouse::m_bidderList.Count(); i++) {
        if (CGAuctionHouse::m_bidderList.m_data[i].m_auctionID == static_cast<uint32_t>(auctionID)) {
            if (i < CGAuctionHouse::m_bidderList.Count() - 1) {
                memmove(&CGAuctionHouse::m_bidderList.m_data[i], &CGAuctionHouse::m_bidderList.m_data[i + 1], sizeof(AuctionItemInfo) * (CGAuctionHouse::m_bidderList.Count() - i - 1));
            }

            CGAuctionHouse::m_bidderList.SetCount(CGAuctionHouse::m_bidderList.Count() - 1);
            CGAuctionHouse::m_numTotalBid--;

            if (!CGAuctionHouse::m_pendingBidItems) {
                FrameScript_SignalEvent(SCRIPT_EVENT_AUCTION_BIDDER_LIST_UPDATE, nullptr);
            }

            return;
        }
    }
}

// VERIFY: 033f8959 auto
// OFFSET: 0x0059F5A0
static int32_t FindSellItemsCallback(const CGItem_C* item, void* param) {
    AuctionFindItemsParam* find = static_cast<AuctionFindItemsParam*>(param);

    if (static_cast<int32_t>(item->m_obj->m_entryID) != find->m_itemId || !CGAuctionHouse::IsSellItemValid(const_cast<CGItem_C*>(item), 0)) {
        return 0;
    }

    find->m_total += item->m_item->m_itemFieldStackCount;

    if (find->m_collect) {
        if (CGAuctionHouse::m_numSellItems >= CGAuctionHouse::MAX_SELL_ITEMS) {
            CGAuctionHouse::m_numSellItems = 0;
            return 1;
        }

        CGAuctionHouse::m_sellItems[CGAuctionHouse::m_numSellItems].m_guid = item->m_obj->m_guid;
        CGAuctionHouse::m_sellItems[CGAuctionHouse::m_numSellItems].m_count = item->m_item->m_itemFieldStackCount;
        CGAuctionHouse::m_numSellItems++;
    }

    if (find->m_wanted && find->m_total >= find->m_wanted) {
        return 1;
    }

    return 0;
}

// VERIFY: 26ac0b42 manual
// OFFSET: 0x0059F640
int32_t FindItemForAuction(WOWGUID item, uint32_t count) {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        return 0;
    }

    CGItem_C* sellItem = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(item, TYPE_ITEM, __FILE__, __LINE__));

    if (!sellItem) {
        return 0;
    }

    AuctionFindItemsParam find;
    find.m_itemId = sellItem->m_obj->m_entryID;
    find.m_wanted = count;
    find.m_total = 0;
    find.m_collect = true;
    CGAuctionHouse::m_numSellItems = 0;

    WOWGUID container;
    uint32_t slot;
    return player->m_bag.FindItem(FindSellItemsCallback, &find, container, slot, BAG_SEARCH_FLAGS::BAG_SEARCH_BAG_SLOTS | BAG_SEARCH_FLAGS::BAG_SEARCH_BACKPACK | BAG_SEARCH_FLAGS::BAG_SEARCH_KEYRING) ? CGAuctionHouse::m_numSellItems : 0;
}

// VERIFY: f69c4580 manual
// OFFSET: 0x0059F6E0
int32_t FindSellableItems(int32_t itemId) {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        return 0;
    }

    AuctionFindItemsParam find;
    find.m_total = 0;
    find.m_wanted = 0;
    find.m_collect = false;
    find.m_itemId = itemId;

    WOWGUID container;
    uint32_t slot;
    player->m_bag.FindItem(FindSellItemsCallback, &find, container, slot, BAG_SEARCH_FLAGS::BAG_SEARCH_BAG_SLOTS | BAG_SEARCH_FLAGS::BAG_SEARCH_BACKPACK | BAG_SEARCH_FLAGS::BAG_SEARCH_KEYRING);
    return find.m_total;
}

// VERIFY: 32cfa04f auto
// OFFSET: 0x0059FF40
int32_t Packet_MSG_AUCTION_HELLO(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    WOWGUID auctioneer;
    uint32_t auctionHouseID;
    msg->Get(auctioneer.m_guid);
    msg->Get(auctionHouseID);

    uint8_t enabled = 0;
    msg->Get(enabled);

    if (enabled) {
        CGAuctionHouse::SetAuctioneer(auctioneer, auctionHouseID);
    } else {
        FrameScript_SignalEvent(SCRIPT_EVENT_AUCTION_HOUSE_DISABLED, nullptr);
    }

    return 1;
}

// VERIFY: 7f72240d manual
// OFFSET: 0x0059FFB0
int32_t Packet_SMSG_AUCTION_COMMAND_RESULT(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    uint32_t inventoryError = BAG_INTERNAL_BAG_ERROR;
    uint32_t auctionID;
    uint32_t action;
    uint32_t result;
    msg->Get(auctionID);
    msg->Get(action);
    msg->Get(result);

    if (result == CGAuctionHouse::COMMAND_RESULT::INVENTORY_ERROR) {
        msg->Get(inventoryError);
    }

    if (CGAuctionHouse::m_havePendingSell && !action && result) {
        CGAuctionHouse::OnMultisellFailure(false);
    }

    switch (result) {
        case CGAuctionHouse::COMMAND_RESULT::SUCCESS: {
            CGAuctionHouse::COMMAND_ACTION commandAction = static_cast<CGAuctionHouse::COMMAND_ACTION>(action);

            if (commandAction == CGAuctionHouse::COMMAND_ACTION::START_AUCTION) {
                if (CGAuctionHouse::m_havePendingSell) {
                    FrameScript_SignalEvent(SCRIPT_EVENT_AUCTION_MULTISELL_UPDATE, "%d%d", CGAuctionHouse::m_multisellTotal - CGAuctionHouse::m_multisellRemaining, CGAuctionHouse::m_multisellTotal);
                    CGAuctionHouse::SellNextItem();
                }

                CGGameUI::DisplayError(ERR_AUCTION_STARTED);
                CGAuctionHouse::m_canGetOwnerList = 1;
                CGAuctionHouse::GetOwnerList();
            } else if (commandAction == CGAuctionHouse::COMMAND_ACTION::PLACE_BID) {
                uint32_t minIncrement;
                msg->Get(minIncrement);
                CGGameUI::DisplayError(ERR_AUCTION_BID_PLACED);
                CGAuctionHouse::ClearOutbidID(auctionID);
                CGAuctionHouse::m_canGetBidderList = 1;
                BidderListItems(CGAuctionHouse::m_lastBidderPage);

                if (CGAuctionHouse::m_auctioneer) {
                    for (uint32_t i = 0; i < CGAuctionHouse::m_browseList.Count(); i++) {
                        AuctionItemInfo* auction = &CGAuctionHouse::m_browseList.m_data[i];

                        if (auction->m_auctionID == auctionID) {
                            auction->m_bid = CGAuctionHouse::m_lastBidAmount;
                            auction->m_minIncrement = minIncrement;
                            auction->m_bidder = ClntObjMgrGetActivePlayer();
                            auction->m_expireTime = auction->m_expireTime <= OsGetAsyncTimeMs() + CGAuctionHouse::BID_EXTENSION_MS ? OsGetAsyncTimeMs() + CGAuctionHouse::BID_EXTENSION_MS : auction->m_expireTime;

                            if (!CGAuctionHouse::m_pendingBrowseItems) {
                                FrameScript_SignalEvent(SCRIPT_EVENT_AUCTION_ITEM_LIST_UPDATE, nullptr);
                            }

                            break;
                        }
                    }
                }

                CDataStore emote;
                emote.Put(static_cast<uint32_t>(CMSG_EMOTE));
                emote.Put(static_cast<uint32_t>(3));
                emote.Finalize();
                ClientServices::Send2(&emote);
            } else if (commandAction == CGAuctionHouse::COMMAND_ACTION::CANCEL_AUCTION) {
                CGGameUI::DisplayError(ERR_AUCTION_REMOVED);
                CGMailInfo::ReceivedMail(0.0f);
                CGAuctionHouse::AuctionItemExpired(auctionID);
            }

            return 1;
        }

        case CGAuctionHouse::COMMAND_RESULT::INVENTORY_ERROR:
            CGGameUI::DisplayError(static_cast<UIErrors>(GetDisplayErrorByInventoryError(inventoryError)));
            return 1;

        case CGAuctionHouse::COMMAND_RESULT::NOT_ENOUGH_MONEY:
            CGGameUI::DisplayError(ERR_NOT_ENOUGH_MONEY);
            return 1;

        case CGAuctionHouse::COMMAND_RESULT::ITEM_NOT_FOUND:
            CGGameUI::DisplayError(ERR_ITEM_NOT_FOUND);
            return 1;

        case CGAuctionHouse::COMMAND_RESULT::HIGHER_BID: {
            WOWGUID bidder;
            uint32_t bid;
            uint32_t minIncrement;
            msg->Get(bidder.m_guid);
            msg->Get(bid);
            msg->Get(minIncrement);

            if (CGAuctionHouse::m_auctioneer) {
                for (uint32_t i = 0; i < CGAuctionHouse::m_browseList.Count(); i++) {
                    AuctionItemInfo* auction = &CGAuctionHouse::m_browseList.m_data[i];

                    if (auction->m_auctionID == auctionID) {
                        auction->m_bid = bid;
                        auction->m_minIncrement = minIncrement;
                        auction->m_bidder = bidder;

                        if (!CGAuctionHouse::m_pendingBrowseItems) {
                            FrameScript_SignalEvent(SCRIPT_EVENT_AUCTION_ITEM_LIST_UPDATE, nullptr);
                        }

                        break;
                    }
                }

                for (uint32_t i = 0; i < CGAuctionHouse::m_bidderList.Count(); i++) {
                    AuctionItemInfo* auction = &CGAuctionHouse::m_bidderList.m_data[i];

                    if (auction->m_auctionID == auctionID) {
                        auction->m_bid = bid;
                        auction->m_minIncrement = minIncrement;
                        auction->m_bidder = bidder;

                        if (!CGAuctionHouse::m_pendingBidItems) {
                            FrameScript_SignalEvent(SCRIPT_EVENT_AUCTION_BIDDER_LIST_UPDATE, nullptr);
                        }

                        break;
                    }
                }
            }

            CGGameUI::DisplayError(ERR_AUCTION_HIGHER_BID);
            return 1;
        }

        case CGAuctionHouse::COMMAND_RESULT::BID_INCREMENT:
            CGGameUI::DisplayError(ERR_AUCTION_BID_INCREMENT);
            return 1;

        case CGAuctionHouse::COMMAND_RESULT::BID_OWN_AUCTION:
            CGGameUI::DisplayError(ERR_AUCTION_BID_OWN);
            return 1;

        case CGAuctionHouse::COMMAND_RESULT::RESTRICTED_ACCOUNT:
            CGGameUI::DisplayError(ERR_RESTRICTED_ACCOUNT);
            return 1;

        default:
            CGGameUI::DisplayError(ERR_AUCTION_DATABASE_ERROR);
            return 1;
    }
}

// VERIFY: ed9ac24c manual
// OFFSET: 0x005A0480
int32_t CGAuctionHouse::OnBidderNotification(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    uint32_t auctionHouseID;
    uint32_t auctionID;
    WOWGUID bidder;
    uint32_t bid;
    uint32_t minIncrement;
    uint32_t itemID;
    uint32_t randomPropertyID;
    msg->Get(auctionHouseID);
    msg->Get(auctionID);
    msg->Get(bidder.m_guid);
    msg->Get(bid);
    msg->Get(minIncrement);
    msg->Get(itemID);
    msg->Get(randomPropertyID);

    WOWGUID none = WOWGUID();
    ItemStats_C* stats = g_itemDBCache.GetRecord(itemID, none, nullptr, nullptr, false);

    if (!stats) {
        AuctionNotifyInfo* info = static_cast<AuctionNotifyInfo*>(SMemAlloc(sizeof(AuctionNotifyInfo), __FILE__, __LINE__, 0));
        info->m_randomPropertyID = randomPropertyID;
        info->m_error = bid ? ERR_AUCTION_OUTBID_S : ERR_AUCTION_WON_S;
        none = WOWGUID();
        stats = g_itemDBCache.GetRecord(itemID, none, AucNotifyCallback, info, false);
        STORM_ASSERT(!stats);
    }

    char name[256];
    CGItem_C::BuildItemName(name, sizeof(name), itemID, randomPropertyID);

    if (bid) {
        if (stats) {
            CGGameUI::DisplayError(ERR_AUCTION_OUTBID_S, name);
            CGLCD::AuctionOutbid(name);
        }

        CGAuctionHouse::AddOutbidID(auctionHouseID, auctionID);

        if (CGAuctionHouse::m_auctionHouseID == static_cast<int32_t>(auctionHouseID)) {
            for (uint32_t i = 0; i < CGAuctionHouse::m_bidderList.Count(); i++) {
                AuctionItemInfo* auction = &CGAuctionHouse::m_bidderList.m_data[i];

                if (auction->m_auctionID == auctionID) {
                    auction->m_bid = bid;
                    auction->m_minIncrement = minIncrement;
                    auction->m_bidder = bidder;
                    auction->m_expireTime = auction->m_expireTime <= OsGetAsyncTimeMs() + CGAuctionHouse::BID_EXTENSION_MS ? OsGetAsyncTimeMs() + CGAuctionHouse::BID_EXTENSION_MS : auction->m_expireTime;

                    if (!CGAuctionHouse::m_pendingBidItems) {
                        FrameScript_SignalEvent(SCRIPT_EVENT_AUCTION_BIDDER_LIST_UPDATE, nullptr);
                    }

                    break;
                }
            }

            for (uint32_t i = 0; i < CGAuctionHouse::m_browseList.Count(); i++) {
                AuctionItemInfo* auction = &CGAuctionHouse::m_browseList.m_data[i];

                if (auction->m_auctionID == auctionID) {
                    auction->m_bid = bid;
                    auction->m_minIncrement = minIncrement;
                    auction->m_bidder = bidder;
                    auction->m_expireTime = auction->m_expireTime <= OsGetAsyncTimeMs() + CGAuctionHouse::BID_EXTENSION_MS ? OsGetAsyncTimeMs() + CGAuctionHouse::BID_EXTENSION_MS : auction->m_expireTime;

                    if (!CGAuctionHouse::m_pendingBrowseItems) {
                        FrameScript_SignalEvent(SCRIPT_EVENT_AUCTION_ITEM_LIST_UPDATE, nullptr);
                    }

                    break;
                }
            }
        }
    } else {
        if (stats) {
            CGGameUI::DisplayError(ERR_AUCTION_WON_S, name);
            CGLCD::AuctionWon(name);
        }

        CGAuctionHouse::AuctionItemExpired(auctionID);
    }

    CGMailInfo::ReceivedMail(0.0f);
    return 1;
}

// VERIFY: 664618d2 manual
// OFFSET: 0x005A0790
int32_t CGAuctionHouse::OnOwnerNotification(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    uint32_t auctionID;
    uint32_t bid;
    uint32_t minIncrement;
    WOWGUID bidder;
    uint32_t itemID;
    uint32_t randomPropertyID;
    float mailDelay;
    msg->Get(auctionID);
    msg->Get(bid);
    msg->Get(minIncrement);
    msg->Get(bidder.m_guid);
    msg->Get(itemID);
    msg->Get(randomPropertyID);
    msg->Get(mailDelay);

    if (bidder) {
        if (!CGAuctionHouse::m_auctioneer) {
            return 1;
        }

        for (uint32_t i = 0; i < CGAuctionHouse::m_ownerList.Count(); i++) {
            AuctionItemInfo* auction = &CGAuctionHouse::m_ownerList.m_data[i];

            if (auction->m_auctionID == auctionID) {
                auction->m_bid = bid;
                auction->m_minIncrement = minIncrement;
                auction->m_bidder = bidder;
                auction->m_expireTime = auction->m_expireTime <= OsGetAsyncTimeMs() + CGAuctionHouse::BID_EXTENSION_MS ? OsGetAsyncTimeMs() + CGAuctionHouse::BID_EXTENSION_MS : auction->m_expireTime;

                if (!CGAuctionHouse::m_pendingOwnedItems && !CGAuctionHouse::m_pendingSoldItems) {
                    FrameScript_SignalEvent(SCRIPT_EVENT_AUCTION_OWNED_LIST_UPDATE, nullptr);
                }

                break;
            }
        }

        for (uint32_t i = 0; i < CGAuctionHouse::m_browseList.Count(); i++) {
            AuctionItemInfo* auction = &CGAuctionHouse::m_browseList.m_data[i];

            if (auction->m_auctionID == auctionID) {
                auction->m_bid = bid;
                auction->m_minIncrement = minIncrement;
                auction->m_bidder = bidder;
                auction->m_expireTime = auction->m_expireTime <= OsGetAsyncTimeMs() + CGAuctionHouse::BID_EXTENSION_MS ? OsGetAsyncTimeMs() + CGAuctionHouse::BID_EXTENSION_MS : auction->m_expireTime;

                if (!CGAuctionHouse::m_pendingBrowseItems) {
                    FrameScript_SignalEvent(SCRIPT_EVENT_AUCTION_ITEM_LIST_UPDATE, nullptr);
                }

                break;
            }
        }

        return 1;
    }

    WOWGUID none = WOWGUID();

    ItemStats_C* stats = g_itemDBCache.GetRecord(itemID, none, nullptr, nullptr, false);
    if (stats) {
        char name[256];
        CGItem_C::BuildItemName(name, sizeof(name), itemID, randomPropertyID);

        if (bid) {
            CGGameUI::DisplayError(ERR_AUCTION_SOLD_S, name);
            CGLCD::AuctionSold(name);
        } else {
            CGGameUI::DisplayError(ERR_AUCTION_EXPIRED_S, name);
            CGLCD::AuctionExpired(name);
        }
    } else {
        AuctionNotifyInfo* info = static_cast<AuctionNotifyInfo*>(SMemAlloc(sizeof(AuctionNotifyInfo), __FILE__, __LINE__, 0));
        info->m_randomPropertyID = randomPropertyID;
        info->m_error = bid ? ERR_AUCTION_SOLD_S : ERR_AUCTION_EXPIRED_S;
        none = WOWGUID();
        stats = g_itemDBCache.GetRecord(itemID, none, AucNotifyCallback, info, false);
        STORM_ASSERT(!stats);
    }

    CGMailInfo::ReceivedMail(bid ? mailDelay : 0.0f);
    CGAuctionHouse::AuctionItemExpired(auctionID);
    return 1;
}

// VERIFY: bb5f4e66 manual
// OFFSET: 0x005A0AC0
int32_t CGAuctionHouse::OnAuctionRemovedNotification(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    uint32_t auctionID;
    uint32_t itemID;
    uint32_t randomPropertyID;
    msg->Get(auctionID);
    msg->Get(itemID);
    msg->Get(randomPropertyID);

    WOWGUID none = WOWGUID();

    ItemStats_C* stats = g_itemDBCache.GetRecord(itemID, none, nullptr, nullptr, false);
    if (stats) {
        char name[256];
        CGItem_C::BuildItemName(name, sizeof(name), itemID, randomPropertyID);
        CGGameUI::DisplayError(ERR_AUCTION_REMOVED_S, name);
    } else {
        AuctionNotifyInfo* info = static_cast<AuctionNotifyInfo*>(SMemAlloc(sizeof(AuctionNotifyInfo), __FILE__, __LINE__, 0));
        info->m_randomPropertyID = randomPropertyID;
        info->m_error = ERR_AUCTION_REMOVED_S;
        none = WOWGUID();
        stats = g_itemDBCache.GetRecord(itemID, none, AucNotifyCallback, info, false);
        STORM_ASSERT(!stats);
    }

    CGAuctionHouse::AuctionItemExpired(auctionID);
    return 1;
}

// VERIFY: 85fd82d7 manual
// OFFSET: 0x005A0BA0
void CGAuctionHouse::InitializeGame() {
    ClientServices::SetMessageHandler(MSG_AUCTION_HELLO, Packet_MSG_AUCTION_HELLO, nullptr);
    ClientServices::SetMessageHandler(SMSG_AUCTION_COMMAND_RESULT, Packet_SMSG_AUCTION_COMMAND_RESULT, nullptr);
    ClientServices::SetMessageHandler(SMSG_AUCTION_LIST_RESULT, Packet_SMSG_AUCTION_LIST_RESULT, nullptr);
    ClientServices::SetMessageHandler(SMSG_AUCTION_LIST_OWNER_ITEMS_RESULT, Packet_SMSG_AUCTION_OWNER_LIST_RESULT, nullptr);
    ClientServices::SetMessageHandler(SMSG_AUCTION_LIST_BIDDER_ITEMS_RESULT, Packet_SMSG_AUCTION_BIDDER_LIST_RESULT, nullptr);
    ClientServices::SetMessageHandler(SMSG_AUCTION_BIDDER_NOTIFICATION, CGAuctionHouse::OnBidderNotification, nullptr);
    ClientServices::SetMessageHandler(SMSG_AUCTION_OWNER_NOTIFICATION, CGAuctionHouse::OnOwnerNotification, nullptr);
    ClientServices::SetMessageHandler(SMSG_AUCTION_REMOVED_NOTIFICATION, CGAuctionHouse::OnAuctionRemovedNotification, nullptr);
    ClientServices::SetMessageHandler(SMSG_AUCTION_LIST_PENDING_SALES, Packet_SMSG_AUCTION_LIST_PENDING_SALES, nullptr);

    CGAuctionHouse::m_ownerList.SetCount(0);
    CGAuctionHouse::m_bidderList.SetCount(0);
    CGAuctionHouse::m_browseList.SetCount(0);
    CGAuctionHouse::m_lastGetAllTime = 0;
    CGAuctionHouse::m_lastQueryTime[CGAuctionHouse::LIST_TYPE::BROWSE_LIST] = 0;
    CGAuctionHouse::m_lastQueryTime[CGAuctionHouse::LIST_TYPE::BIDDER_LIST] = 0;
    CGAuctionHouse::m_lastQueryTime[CGAuctionHouse::LIST_TYPE::OWNER_LIST] = 0;
    CGAuctionHouse::m_queryPending[CGAuctionHouse::LIST_TYPE::BROWSE_LIST] = 0;
    CGAuctionHouse::m_queryPending[CGAuctionHouse::LIST_TYPE::BIDDER_LIST] = 0;
    CGAuctionHouse::m_queryPending[CGAuctionHouse::LIST_TYPE::OWNER_LIST] = 0;
    CGAuctionHouse::m_numOutbidItems = 0;

    CGAuctionHouse::m_outbidItems.SetCount(CGAuctionHouse::INITIAL_OUTBID_CAPACITY);

    for (uint32_t i = 0; i < CGAuctionHouse::INITIAL_OUTBID_CAPACITY; i++) {
        CGAuctionHouse::m_outbidItems.m_data[i] = static_cast<OutbidItemInfo*>(SMemAlloc(sizeof(OutbidItemInfo), __FILE__, __LINE__, 0));
    }

    for (uint32_t i = 0; i < CGAuctionHouse::MAX_SORT_CRITERIA; i++) {
        CGAuctionHouse::m_listSortCriteria[i].m_valid = 0;
    }

    CGAuctionHouse::SetBrowseSortCriteria(AuctionSortCriteria::COLUMN::DURATION, false);
    CGAuctionHouse::SetBrowseSortCriteria(AuctionSortCriteria::COLUMN::BID, false);
    CGAuctionHouse::SetBrowseSortCriteria(AuctionSortCriteria::COLUMN::QUANTITY, true);
    CGAuctionHouse::SetBrowseSortCriteria(AuctionSortCriteria::COLUMN::MIN_BID_BUYOUT, false);
    CGAuctionHouse::SetBrowseSortCriteria(AuctionSortCriteria::COLUMN::NAME, false);
    CGAuctionHouse::SetBrowseSortCriteria(AuctionSortCriteria::COLUMN::LEVEL, true);
    CGAuctionHouse::SetBrowseSortCriteria(AuctionSortCriteria::COLUMN::QUALITY, false);

    for (uint32_t i = 0; i < CGAuctionHouse::MAX_SORT_CRITERIA; i++) {
        CGAuctionHouse::m_ownedSortCriteria[i].m_valid = 0;
    }

    CGAuctionHouse::SetOwnedSortCriteria(AuctionSortCriteria::COLUMN::QUANTITY, true);
    CGAuctionHouse::SetOwnedSortCriteria(AuctionSortCriteria::COLUMN::BID, false);
    CGAuctionHouse::SetOwnedSortCriteria(AuctionSortCriteria::COLUMN::NAME, false);
    CGAuctionHouse::SetOwnedSortCriteria(AuctionSortCriteria::COLUMN::LEVEL, true);
    CGAuctionHouse::SetOwnedSortCriteria(AuctionSortCriteria::COLUMN::QUALITY, false);
    CGAuctionHouse::SetOwnedSortCriteria(AuctionSortCriteria::COLUMN::BID_STATUS, false);
    CGAuctionHouse::SetOwnedSortCriteria(AuctionSortCriteria::COLUMN::DURATION, false);

    for (uint32_t i = 0; i < CGAuctionHouse::MAX_SORT_CRITERIA; i++) {
        CGAuctionHouse::m_bidSortCriteria[i].m_valid = 0;
    }

    CGAuctionHouse::SetBidSortCriteria(AuctionSortCriteria::COLUMN::QUANTITY, false);
    CGAuctionHouse::SetBidSortCriteria(AuctionSortCriteria::COLUMN::NAME, false);
    CGAuctionHouse::SetBidSortCriteria(AuctionSortCriteria::COLUMN::LEVEL, true);
    CGAuctionHouse::SetBidSortCriteria(AuctionSortCriteria::COLUMN::QUALITY, false);
    CGAuctionHouse::SetBidSortCriteria(AuctionSortCriteria::COLUMN::MIN_BID_BUYOUT, false);
    CGAuctionHouse::SetBidSortCriteria(AuctionSortCriteria::COLUMN::BID_STATUS, false);
    CGAuctionHouse::SetBidSortCriteria(AuctionSortCriteria::COLUMN::BID, false);
    CGAuctionHouse::SetBidSortCriteria(AuctionSortCriteria::COLUMN::DURATION, false);
}

// VERIFY: 93924a65 manual
// OFFSET: 0x0059E090
void CGAuctionHouse::ShutdownGame() {
    ClientServices::ClearMessageHandler(MSG_AUCTION_HELLO);
    ClientServices::ClearMessageHandler(SMSG_AUCTION_COMMAND_RESULT);
    ClientServices::ClearMessageHandler(SMSG_AUCTION_LIST_RESULT);
    ClientServices::ClearMessageHandler(SMSG_AUCTION_LIST_OWNER_ITEMS_RESULT);
    ClientServices::ClearMessageHandler(SMSG_AUCTION_LIST_BIDDER_ITEMS_RESULT);
    ClientServices::ClearMessageHandler(SMSG_AUCTION_BIDDER_NOTIFICATION);
    ClientServices::ClearMessageHandler(SMSG_AUCTION_OWNER_NOTIFICATION);
    ClientServices::ClearMessageHandler(SMSG_AUCTION_REMOVED_NOTIFICATION);
    ClientServices::ClearMessageHandler(SMSG_AUCTION_LIST_PENDING_SALES);

    for (uint32_t i = 0; i < CGAuctionHouse::m_outbidItems.m_count; i++) {
        delete CGAuctionHouse::m_outbidItems.m_data[i];
    }

    CGAuctionHouse::m_outbidItems.Clear();
    CGAuctionHouse::m_numOutbidItems = 0;
}

// VERIFY: c943a21b manual
// OFFSET: 0x0076DDE0
uint32_t CalculateAuctionDeposit(uint32_t depositRate, uint32_t sellPrice, uint32_t runTime) {
    for (uint32_t i = 0; i < CGAuctionHouse::RUN_TIME::NUM_RUN_TIMES; i++) {
        if (runTime == s_depositRunTimes[i]) {
            uint32_t deposit = static_cast<uint32_t>(static_cast<float>(depositRate * sellPrice / 100) * runTime * 0.0041666669f);
            return deposit < CGAuctionHouse::MIN_DEPOSIT ? CGAuctionHouse::MIN_DEPOSIT : deposit;
        }
    }

    return CGAuctionHouse::MIN_DEPOSIT;
}

// STATIC: 0x00A14F70
static const AuctionItemClass s_auctionClasses[CGAuctionHouse::NUM_CLASS_FILTERS] = {
    { ITEM_CLASS::ITEM_CLASS_WEAPON, 1 },
    { ITEM_CLASS::ITEM_CLASS_ARMOR, 1 },
    { ITEM_CLASS::ITEM_CLASS_CONTAINER, 1 },
    { ITEM_CLASS::ITEM_CLASS_CONSUMABLE, 1 },
    { ITEM_CLASS::ITEM_CLASS_GLYPH, 1 },
    { ITEM_CLASS::ITEM_CLASS_TRADE_GOODS, 1 },
    { ITEM_CLASS::ITEM_CLASS_PROJECTILE, 1 },
    { ITEM_CLASS::ITEM_CLASS_QUIVER, 1 },
    { ITEM_CLASS::ITEM_CLASS_RECIPE, 1 },
    { ITEM_CLASS::ITEM_CLASS_GEM, 1 },
    { ITEM_CLASS::ITEM_CLASS_MISCELLANEOUS, 1 },
    { ITEM_CLASS::ITEM_CLASS_QUEST, 0 },
};

// STATIC: 0x00A14FD0
static const AuctionInvType s_auctionInvTypes[CGAuctionHouse::NUM_INVENTORY_FILTERS] = {
    { INVTYPE_HEAD, "INVTYPE_HEAD", 1, 0 },
    { INVTYPE_NECK, "INVTYPE_NECK", 1, 1 },
    { INVTYPE_SHOULDERS, "INVTYPE_SHOULDER", 0, 0 },
    { INVTYPE_BODY, "INVTYPE_BODY", 1, 1 },
    { INVTYPE_CHEST, "INVTYPE_CHEST", 0, 0 },
    { INVTYPE_WAIST, "INVTYPE_WAIST", 0, 0 },
    { INVTYPE_LEGS, "INVTYPE_LEGS", 0, 0 },
    { INVTYPE_FEET, "INVTYPE_FEET", 0, 0 },
    { INVTYPE_WRISTS, "INVTYPE_WRIST", 0, 0 },
    { INVTYPE_HANDS, "INVTYPE_HAND", 0, 0 },
    { INVTYPE_FINGER, "INVTYPE_FINGER", 1, 1 },
    { INVTYPE_TRINKET, "INVTYPE_TRINKET", 1, 1 },
    { INVTYPE_CLOAK, "INVTYPE_CLOAK", 0, 1 },
    { INVTYPE_HOLDABLE, "INVTYPE_HOLDABLE", 1, 1 },
};

// VERIFY: 95a282d9 auto
// OFFSET: 0x0059B0B0
static int32_t Script_SetAuctionsTabShowing(lua_State* L) {
    if (lua_type(L, 1) != LUA_TBOOLEAN) {
        luaL_error(L, "Usage: SetAuctionsTabShowing(bool)");
        return 0;
    }

    CGAuctionHouse::m_auctionsTabShowing = lua_toboolean(L, 1);
    return 0;
}

// VERIFY: 1477dadf auto
// OFFSET: 0x0059BC90
static int32_t Script_GetAuctionHouseDepositRate(lua_State* L) {
    const AuctionHouseRec* rec = g_auctionHouseDB.GetRecord(CGAuctionHouse::m_auctionHouseID);

    if (rec) {
        lua_pushnumber(L, rec->m_depositRate);
        return 1;
    }

    lua_pushnumber(L, 0.0);
    return 1;
}

// VERIFY: d9ff6315 auto
// OFFSET: 0x0059C420
static int32_t Script_GetAuctionItemClasses(lua_State* L) {
    int32_t count = 0;

    for (uint32_t i = 0; i < CGAuctionHouse::NUM_CLASS_FILTERS; i++) {
        ItemClassRec* rec = g_itemClassDB.GetRecord(s_auctionClasses[i].m_classID);

        if (rec) {
            lua_pushstring(L, rec->m_className_lang);
            count++;
        }
    }

    return count;
}

// VERIFY: f1905a55 manual
// OFFSET: 0x0059C480
static int32_t Script_GetAuctionItemSubClasses(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetAuctionItemSubClasses(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;

    if (index >= CGAuctionHouse::NUM_CLASS_FILTERS || !s_auctionClasses[index].m_hasSubClasses) {
        return 0;
    }

    int32_t count = 0;

    for (int32_t i = 0; i < g_itemSubClassDB.GetNumRecords(); i++) {
        ItemSubClassRec* rec = i < 0 || i >= g_itemSubClassDB.GetNumRecords() ? nullptr : &g_itemSubClassDB.m_records[i];

        if (rec->m_classID == s_auctionClasses[index].m_classID && !(rec->m_displayFlags & ITEM_SUBCLASS_DISPLAY_FLAG_HIDE_IN_AUCTION)) {
            lua_checkstack(L, 1);
            lua_pushstring(L, *rec->m_verboseName_lang ? rec->m_verboseName_lang : rec->m_displayName_lang);
            count++;
        }
    }

    return count;
}

// VERIFY: 5c03f091 manual
// OFFSET: 0x0059C590
static int32_t Script_GetAuctionInvTypes(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: GetAuctionInvTypes(classIndex, subClassIndex)");
        return 0;
    }

    uint32_t classIndex = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    int32_t subClass = static_cast<int32_t>(lua_tonumber(L, 2)) - 1;

    if (classIndex >= CGAuctionHouse::NUM_CLASS_FILTERS || !s_auctionClasses[classIndex].m_hasSubClasses) {
        return 0;
    }

    int32_t remaining = subClass;

    for (int32_t i = 0; i < g_itemSubClassDB.GetNumRecords(); i++) {
        ItemSubClassRec* rec = i < 0 || i >= g_itemSubClassDB.GetNumRecords() ? nullptr : &g_itemSubClassDB.m_records[i];

        if (rec->m_classID != s_auctionClasses[classIndex].m_classID || (rec->m_displayFlags & ITEM_SUBCLASS_DISPLAY_FLAG_HIDE_IN_AUCTION)) {
            continue;
        }

        if (!remaining) {
            if (!(rec->m_flags & ITEM_SUBCLASS_FLAG_AUCTION_INVENTORY_FILTER)) {
                return 0;
            }

            break;
        }

        remaining--;
    }

    lua_checkstack(L, 2 * CGAuctionHouse::NUM_INVENTORY_FILTERS);

    for (uint32_t i = 0; i < CGAuctionHouse::NUM_INVENTORY_FILTERS; i++) {
        lua_pushstring(L, s_auctionInvTypes[i].m_token);

        if (s_auctionClasses[classIndex].m_classID == ITEM_CLASS::ITEM_CLASS_ARMOR) {
            if (subClass) {
                if ((subClass != 1 || s_auctionInvTypes[i].m_invType != INVTYPE_CLOAK) && s_auctionInvTypes[i].m_hideForTypedArmor) {
                    lua_pushnil(L);
                    continue;
                }
            } else if (!s_auctionInvTypes[i].m_showForMiscArmor) {
                lua_pushnil(L);
                continue;
            }
        }

        lua_pushnumber(L, 1.0);
    }

    return 2 * CGAuctionHouse::NUM_INVENTORY_FILTERS;
}

// VERIFY: a694c251 auto
// OFFSET: 0x0059C9F0
static int32_t Script_CanCancelAuction(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: CanCancelAuction(index)");
        return 0;
    }

    if (!CGAuctionHouse::m_auctioneer) {
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    AuctionItemInfo* auction;

    if (index >= CGAuctionHouse::m_ownerList.Count() || !(auction = &CGAuctionHouse::m_ownerList.m_data[index]) || auction->m_sold) {
        lua_pushnil(L);
        return 1;
    }

    lua_pushnumber(L, 1.0);
    return 1;
}

// VERIFY: afaf3777 manual
// OFFSET: 0x0059DDF0
static int32_t Script_CancelAuction(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: SetSelectedAuctionItem(index)");
        return 0;
    }

    if (!CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_AUCTION)) {
        return 0;
    }

    WOWGUID auctioneer = CGAuctionHouse::m_auctioneer;

    if (!auctioneer) {
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;

    if (index >= CGAuctionHouse::m_ownerList.Count()) {
        return 0;
    }

    AuctionItemInfo* auction = &CGAuctionHouse::m_ownerList.m_data[index];

    if (!auction || auction->m_sold) {
        return 0;
    }

    if (auction->m_bid) {
        CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

        if (!player || player->GetCoinage() < static_cast<uint32_t>(auction->m_bid * 0.05f)) {
            CGGameUI::DisplayError(ERR_NOT_ENOUGH_MONEY);
            return 0;
        }
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_AUCTION_REMOVE_ITEM));
    msg.Put(auctioneer.m_guid);
    msg.Put(static_cast<uint32_t>(auction->m_auctionID));
    msg.Finalize();
    ClientServices::Send2(&msg);
    return 0;
}

// VERIFY: c9d2ca3b auto
// OFFSET: 0x0059C1A0
static int32_t Script_GetNumAuctionItems(lua_State* L) {
    if (!lua_isstring(L, 1)) {
        luaL_error(L, "Usage: GetNumAuctionItems(\"type\")");
        return 0;
    }

    const char* type = lua_tolstring(L, 1, nullptr);
    uint32_t total;

    if (!SStrCmpI(type, "owner", STORM_MAX_STR)) {
        lua_pushnumber(L, CGAuctionHouse::m_ownerList.Count());
        total = CGAuctionHouse::m_ownerList.Count();
    } else if (!SStrCmpI(type, "bidder", STORM_MAX_STR)) {
        lua_pushnumber(L, CGAuctionHouse::m_bidderList.Count());
        total = CGAuctionHouse::m_numTotalBid;
    } else if (!SStrCmpI(type, "list", STORM_MAX_STR)) {
        lua_pushnumber(L, CGAuctionHouse::m_browseList.Count());
        total = CGAuctionHouse::m_numTotalItems;
    } else {
        return 2;
    }

    lua_pushnumber(L, total);
    return 2;
}

// STATIC: 0x00A15238
static const uint32_t s_timeLeftThresholds[CGAuctionHouse::NUM_TIME_LEFT_THRESHOLDS] = { 1800000, 7200000, 43200000 };

// STATIC: 0x00A15248
static const CGAuctionHouse::RUN_TIME AUCTION_RUN_TIMES[CGAuctionHouse::RUN_TIME::NUM_RUN_TIMES] = { CGAuctionHouse::RUN_TIME::RUN_TIME_SHORT, CGAuctionHouse::RUN_TIME::RUN_TIME_DEFAULT, CGAuctionHouse::RUN_TIME::RUN_TIME_LONG };

// VERIFY: ae094fc9 manual
// OFFSET: 0x0059AB90
static int32_t Script_IsAuctionSortReversed(lua_State* L) {
    if (!lua_isstring(L, 1) || !lua_isstring(L, 2)) {
        luaL_error(L, "Usage: IsAuctionSortReversed(\"type\", \"sort\")");
        return 0;
    }

    AuctionSortCriteria::COLUMN column = AuctionSortCriteria::COLUMN::QUALITY;
    const char* type = lua_tolstring(L, 1, nullptr);
    const char* sort = lua_tolstring(L, 2, nullptr);

    if (!AuctionSortToColumnIndex(sort, &column)) {
        return 0;
    }

    AuctionSortCriteria* criteria;

    if (!SStrCmpI(type, "owner", STORM_MAX_STR)) {
        criteria = CGAuctionHouse::m_ownedSortCriteria;
    } else if (!SStrCmpI(type, "bidder", STORM_MAX_STR)) {
        criteria = CGAuctionHouse::m_bidSortCriteria;
    } else if (!SStrCmpI(type, "list", STORM_MAX_STR)) {
        criteria = CGAuctionHouse::m_listSortCriteria;
    } else {
        lua_pushnil(L);
        lua_pushnil(L);
        return 2;
    }

    for (uint32_t i = 0; i < CGAuctionHouse::MAX_SORT_CRITERIA; i++) {
        AuctionSortCriteria* entry = i < CGAuctionHouse::MAX_SORT_CRITERIA ? &criteria[i] : nullptr;

        if (entry->m_valid && entry->m_column == column) {
            if (entry->m_reverse) {
                lua_pushnumber(L, 1.0);
            } else {
                lua_pushnil(L);
            }

            lua_pushnumber(L, 1.0);
            return 2;
        }
    }

    lua_pushnil(L);
    lua_pushnil(L);
    return 2;
}

// VERIFY: 7b782a18 manual
// OFFSET: 0x0059AD40
static int32_t Script_GetAuctionSort(lua_State* L) {
    if (!lua_isstring(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: GetAuctionSort(\"type\", \"index\")");
        return 0;
    }

    const char* type = lua_tolstring(L, 1, nullptr);
    uint32_t index = static_cast<uint32_t>(lua_tointeger(L, 2)) - 1;
    AuctionSortCriteria* criteria;

    if (!SStrCmpI(type, "owner", STORM_MAX_STR)) {
        criteria = index < CGAuctionHouse::MAX_SORT_CRITERIA ? &CGAuctionHouse::m_ownedSortCriteria[index] : nullptr;
    } else if (!SStrCmpI(type, "bidder", STORM_MAX_STR)) {
        criteria = CGAuctionHouse::GetBidSortCriteria(index);
    } else if (!SStrCmpI(type, "list", STORM_MAX_STR)) {
        criteria = CGAuctionHouse::GetBrowseSortCriteria(index);
    } else {
        criteria = nullptr;
    }

    if (!criteria || !criteria->m_valid) {
        lua_pushnil(L);
        lua_pushnil(L);
        return 2;
    }

    lua_pushstring(L, CGAuctionHouse::SortTypeToName(criteria->m_column));

    if (criteria->m_reverse) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 2;
}

// VERIFY: a7708e62 auto
// OFFSET: 0x0059AE70
static int32_t Script_SortAuctionClearSort(lua_State* L) {
    if (!lua_isstring(L, 1)) {
        luaL_error(L, "Usage: SortAuctionClearSort(\"type\")");
        return 0;
    }

    const char* type = lua_tolstring(L, 1, nullptr);

    if (!SStrCmpI(type, "owner", STORM_MAX_STR)) {
        CGAuctionHouse::ClearOwnedSortCriteria();
    } else if (!SStrCmpI(type, "bidder", STORM_MAX_STR)) {
        CGAuctionHouse::ClearBidSortCriteria();
    } else if (!SStrCmpI(type, "list", STORM_MAX_STR)) {
        CGAuctionHouse::ClearBrowseSortCriteria();
    }

    return 0;
}

// VERIFY: bf332834 auto
// OFFSET: 0x0059AF10
static int32_t Script_SortAuctionSetSort(lua_State* L) {
    if (!lua_isstring(L, 1) || !lua_isstring(L, 2)) {
        luaL_error(L, "Usage: SortAuctionAddSort(\"type\", \"sort\", \"reverse\")");
        return 0;
    }

    AuctionSortCriteria::COLUMN column = AuctionSortCriteria::COLUMN::QUALITY;
    const char* type = lua_tolstring(L, 1, nullptr);
    const char* sort = lua_tolstring(L, 2, nullptr);
    bool reverse = lua_type(L, 3) == LUA_TBOOLEAN && lua_toboolean(L, 3);

    if (!AuctionSortToColumnIndex(sort, &column)) {
        return 0;
    }

    if (!SStrCmpI(type, "owner", STORM_MAX_STR)) {
        CGAuctionHouse::SetOwnedSortCriteria(column, reverse);
    } else if (!SStrCmpI(type, "bidder", STORM_MAX_STR)) {
        CGAuctionHouse::SetBidSortCriteria(column, reverse);
    } else if (!SStrCmpI(type, "list", STORM_MAX_STR)) {
        CGAuctionHouse::SetBrowseSortCriteria(column, reverse);
    }

    return 0;
}

// VERIFY: c7c95ee4 manual
// OFFSET: 0x0059B040
static int32_t Script_CancelSell(lua_State* L) {
    if (CGAuctionHouse::m_havePendingSell) {
        CGAuctionHouse::OnMultisellFailure(false);
    }

    return 0;
}

// VERIFY: 048eae8f manual
// OFFSET: 0x0059BCF0
static int32_t Script_QueryAuctionItems(lua_State* L) {
    WOWGUID auctioneer = CGAuctionHouse::m_auctioneer;

    if (!auctioneer || !CGAuctionHouse::CanSendQuery(CGAuctionHouse::LIST_TYPE::BROWSE_LIST)) {
        return 0;
    }

    const char* name = lua_isstring(L, 1) ? lua_tolstring(L, 1, nullptr) : "";
    uint8_t minLevel = 0;
    uint8_t maxLevel = 0;

    if (lua_isnumber(L, 2)) {
        minLevel = static_cast<uint8_t>(lua_tonumber(L, 2));
    }

    if (lua_isnumber(L, 3)) {
        maxLevel = static_cast<uint8_t>(lua_tonumber(L, 3));
    }

    int32_t invType = INVTYPE_INVALID;

    if (lua_isnumber(L, 4)) {
        uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 4)) - 1;

        if (index < CGAuctionHouse::NUM_INVENTORY_FILTERS) {
            invType = s_auctionInvTypes[index].m_invType;
        }
    }

    ITEM_CLASS classID = ITEM_CLASS_NONE;

    if (lua_isnumber(L, 5)) {
        uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 5)) - 1;

        if (index < CGAuctionHouse::NUM_CLASS_FILTERS) {
            classID = s_auctionClasses[index].m_classID;
        }
    }

    int32_t subClassID = -1;

    if (classID >= 0 && lua_isnumber(L, 6)) {
        int32_t remaining = static_cast<int32_t>(lua_tonumber(L, 6)) - 1;

        for (int32_t i = 0; i < g_itemSubClassDB.GetNumRecords(); i++) {
            ItemSubClassRec* rec = i < 0 || i >= g_itemSubClassDB.GetNumRecords() ? nullptr : &g_itemSubClassDB.m_records[i];

            if (rec->m_classID == classID && !(rec->m_displayFlags & ITEM_SUBCLASS_DISPLAY_FLAG_HIDE_IN_AUCTION)) {
                if (!remaining) {
                    subClassID = rec->m_subClassID;
                    break;
                }

                remaining--;
            }
        }
    }

    int32_t page = 0;

    if (lua_isnumber(L, 7)) {
        page = CGAuctionHouse::ITEMS_PER_PAGE * static_cast<int32_t>(lua_tonumber(L, 7));
    }

    uint8_t usable = 0;

    if (lua_isnumber(L, 8)) {
        usable = static_cast<uint8_t>(lua_tonumber(L, 8));
    }

    int32_t quality = -1;

    if (lua_isnumber(L, 9)) {
        quality = static_cast<int32_t>(lua_tonumber(L, 9));
    }

    bool getAll = lua_type(L, 10) == LUA_TBOOLEAN && lua_toboolean(L, 10);

    if (getAll && (CGAuctionHouse::m_queryPending[CGAuctionHouse::LIST_TYPE::BROWSE_LIST] > 0 || (CGAuctionHouse::m_lastGetAllTime && static_cast<int32_t>(OsGetAsyncTimeMs() - CGAuctionHouse::m_lastGetAllTime - CGAuctionHouse::GET_ALL_QUERY_COOLDOWN_MS) < 0) || !CGAuctionHouse::CanSendQuery(CGAuctionHouse::LIST_TYPE::BROWSE_LIST))) {
        return 0;
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_AUCTION_LIST_ITEMS));
    msg.Put(auctioneer.m_guid);
    msg.Put(static_cast<uint32_t>(page));
    msg.PutString(name);
    msg.Put(minLevel);
    msg.Put(maxLevel);
    msg.Put(static_cast<uint32_t>(invType));
    msg.Put(static_cast<uint32_t>(classID));
    msg.Put(static_cast<uint32_t>(subClassID));
    msg.Put(static_cast<uint32_t>(quality));
    msg.Put(usable);
    msg.Put(static_cast<uint8_t>(getAll));

    uint8_t numCriteria = 0;
    uint32_t countPos = msg.m_size;
    msg.Put(static_cast<uint8_t>(0));

    for (uint32_t i = 0; i < CGAuctionHouse::MAX_SORT_CRITERIA; i++) {
        AuctionSortCriteria* criteria = i < CGAuctionHouse::MAX_SORT_CRITERIA ? &CGAuctionHouse::m_listSortCriteria[i] : nullptr;

        if (criteria && criteria->m_valid) {
            msg.Put(static_cast<uint8_t>(criteria->m_column));
            msg.Put(static_cast<uint8_t>(criteria->m_reverse != 0));
            numCriteria++;
        }
    }

    msg.Set(countPos, numCriteria);
    msg.Finalize();
    ClientServices::Send2(&msg);

    if (++CGAuctionHouse::m_queryPending[CGAuctionHouse::LIST_TYPE::BROWSE_LIST] < 0) {
        CGAuctionHouse::m_queryPending[CGAuctionHouse::LIST_TYPE::BROWSE_LIST] = 0;
    }

    CGAuctionHouse::m_lastQueryTime[CGAuctionHouse::LIST_TYPE::BROWSE_LIST] = OsGetAsyncTimeMs();

    if (getAll) {
        CGAuctionHouse::m_lastGetAllTime = OsGetAsyncTimeMs();
    }

    return 0;
}

// VERIFY: 33aafb9b manual
// OFFSET: 0x0059C2D0
static int32_t Script_GetAuctionItemLink(lua_State* L) {
    if (!lua_isstring(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: GetAuctionItemLink(\"type\", index)");
        return 0;
    }

    const char* type = lua_tolstring(L, 1, nullptr);
    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;
    AuctionItemInfo* auction;

    if (!SStrCmpI(type, "owner", STORM_MAX_STR)) {
        if (index >= CGAuctionHouse::m_ownerList.Count()) {
            return 0;
        }

        auction = &CGAuctionHouse::m_ownerList.m_data[index];
    } else if (!SStrCmpI(type, "bidder", STORM_MAX_STR)) {
        auction = GetBidderAuction(index);
    } else if (!SStrCmpI(type, "list", STORM_MAX_STR)) {
        auction = GetListAuction(index);
    } else {
        return 0;
    }

    if (!auction) {
        return 0;
    }

    WOWGUID none = WOWGUID();
    ItemStats_C* stats = g_itemDBCache.GetRecord(auction->m_itemID, none, nullptr, nullptr, false);

    if (!stats) {
        return 0;
    }

    lua_pushstring(L, CGTooltip::CreateItemLink(auction->m_itemID, stats->m_quality, auction->m_enchantID[0], reinterpret_cast<const int32_t*>(&auction->m_enchantID[2]), auction->m_randomPropertyID, auction->m_suffixFactor));
    return 1;
}

// VERIFY: d702b148 auto
// OFFSET: 0x0059C740
static int32_t Script_CanSendAuctionQuery(lua_State* L) {
    CGAuctionHouse::LIST_TYPE type = CGAuctionHouse::LIST_TYPE::BROWSE_LIST;

    if (lua_isstring(L, 1)) {
        CGAuctionHouse::TableNameToType(lua_tolstring(L, 1, nullptr), &type);
    }

    if (CGAuctionHouse::CanSendQuery(type)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    if (type >= CGAuctionHouse::LIST_TYPE::NUM_LIST_TYPES || CGAuctionHouse::m_queryPending[type] > 0 || (CGAuctionHouse::m_lastGetAllTime && static_cast<int32_t>(OsGetAsyncTimeMs() - CGAuctionHouse::m_lastGetAllTime - CGAuctionHouse::GET_ALL_QUERY_COOLDOWN_MS) < 0) || !CGAuctionHouse::CanSendQuery(type)) {
        lua_pushnil(L);
    } else {
        lua_pushnumber(L, 1.0);
    }

    return 2;
}

// VERIFY: ec7c594c manual
// OFFSET: 0x0059C830
static int32_t Script_SetSelectedAuctionItem(lua_State* L) {
    if (!lua_isstring(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: SetSelectedAuctionItem(\"type\", index)");
        return 0;
    }

    const char* type = lua_tolstring(L, 1, nullptr);
    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;

    if (!SStrCmpI(type, "owner", STORM_MAX_STR)) {
        CGAuctionHouse::SetSelectedOwnedItem(index);
    } else if (!SStrCmpI(type, "bidder", STORM_MAX_STR)) {
        CGAuctionHouse::SetSelectedBidItem(index);
    } else if (!SStrCmpI(type, "list", STORM_MAX_STR)) {
        CGAuctionHouse::SetSelectedBrowseItem(index);
    }

    return 0;
}

// VERIFY: f95e702d auto
// OFFSET: 0x0059C920
static int32_t Script_GetSelectedAuctionItem(lua_State* L) {
    if (!lua_isstring(L, 1)) {
        luaL_error(L, "Usage: GetSelectedAuctionItem(\"type\")");
        return 0;
    }

    const char* type = lua_tolstring(L, 1, nullptr);

    if (!SStrCmpI(type, "owner", STORM_MAX_STR)) {
        lua_pushnumber(L, CGAuctionHouse::GetSelectedOwnedIndex() + 1);
    } else if (!SStrCmpI(type, "bidder", STORM_MAX_STR)) {
        lua_pushnumber(L, CGAuctionHouse::GetSelectedBidIndex() + 1);
    } else if (!SStrCmpI(type, "list", STORM_MAX_STR)) {
        lua_pushnumber(L, CGAuctionHouse::GetSelectedBrowseIndex() + 1);
    } else {
        lua_pushnumber(L, 1.0);
    }

    return 1;
}

// VERIFY: 7cc1108f auto
// OFFSET: 0x0059CAB0
static int32_t Script_SortAuctionApplySort(lua_State* L) {
    if (!lua_isstring(L, 1)) {
        luaL_error(L, "Usage: SortAuctionApplySort(\"type\")");
        return 0;
    }

    const char* type = lua_tolstring(L, 1, nullptr);

    if (!SStrCmpI(type, "owner", STORM_MAX_STR)) {
        qsort(CGAuctionHouse::m_ownerList.m_data, CGAuctionHouse::m_ownerList.Count(), sizeof(AuctionItemInfo), CompareFunction);
        FrameScript_SignalEvent(SCRIPT_EVENT_AUCTION_OWNED_LIST_UPDATE, nullptr);
    } else if (!SStrCmpI(type, "bidder", STORM_MAX_STR)) {
        CGAuctionHouse::ApplyBidderSort();
    } else if (!SStrCmpI(type, "list", STORM_MAX_STR)) {
        CGAuctionHouse::ApplyBrowseSort();
    }

    return 0;
}

// VERIFY: 3de5ed5e auto
// OFFSET: 0x0059D270
static int32_t Script_CalculateAuctionDeposit(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: CalculateAuctionDeposit(runTime)");
        return 0;
    }

    const AuctionHouseRec* rec = g_auctionHouseDB.GetRecord(CGAuctionHouse::m_auctionHouseID);
    WOWGUID sellItem;
    CGItem_C* item;
    ItemStats_C* stats;

    if (!rec || !(sellItem = CGAuctionHouse::m_sellItem) || !(item = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(CGAuctionHouse::m_sellItem, TYPE_ITEM, __FILE__, __LINE__))) || !(stats = g_itemDBCache.GetRecord(item->m_obj->m_entryID, sellItem, AuctionSellItemQueryCallback, nullptr, false))) {
        lua_pushnumber(L, 0.0);
        return 1;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1) - 1.0);
    CGAuctionHouse::RUN_TIME runTime = index >= CGAuctionHouse::RUN_TIME::NUM_RUN_TIMES ? CGAuctionHouse::RUN_TIME::RUN_TIME_DEFAULT : AUCTION_RUN_TIMES[index];
    int32_t count;

    if (lua_isnumber(L, 2)) {
        count = static_cast<int32_t>(lua_tonumber(L, 2));
    } else {
        count = item->m_item->m_itemFieldStackCount;
    }

    lua_pushnumber(L, CalculateAuctionDeposit(rec->m_depositRate, count * stats->m_sellPrice, runTime));
    return 1;
}

// VERIFY: a2920350 manual
// OFFSET: 0x0059D410
static int32_t Script_ClickAuctionSellItemButton(lua_State* L) {
    WOWGUID item;
    WOWGUID container;
    uint32_t slot;
    CGGameUI::GetCursorItem(item, container, slot);

    CGItem_C* object = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(item, TYPE_ITEM, __FILE__, __LINE__));

    if (object && !CGAuctionHouse::IsSellItemValid(object, 1)) {
        return 0;
    }

    WOWGUID previous = CGAuctionHouse::m_sellItem;

    if (CGAuctionHouse::m_sellItem == item) {
        CGGameUI::ClearCursor(1, 1);
        return 0;
    }

    CGAuctionHouse::m_sellItem = item;
    uint8_t previousSlot = CGAuctionHouse::m_sellItemSlot;
    WOWGUID previousContainer = CGAuctionHouse::m_sellItemContainer;
    CGAuctionHouse::m_sellItemContainer = container;
    CGAuctionHouse::m_sellItemSlot = slot;
    CGGameUI::SetCursorItem(previous, previousContainer, previousSlot, 0, 0, 1);
    FrameScript_SignalEvent(SCRIPT_EVENT_NEW_AUCTION_UPDATE, nullptr);
    return 0;
}

// VERIFY: a837f6c9 manual
// OFFSET: 0x0059D4F0
static int32_t Script_GetOwnerAuctionItems(lua_State* L) {
    if (CGAuctionHouse::m_auctioneer && CGAuctionHouse::m_canGetOwnerList && CGAuctionHouse::CanSendQuery(CGAuctionHouse::LIST_TYPE::OWNER_LIST)) {
        CGAuctionHouse::GetOwnerList();
    }

    return 0;
}

// VERIFY: 34540ddd manual
// OFFSET: 0x0059D540
static int32_t Script_GetBidderAuctionItems(lua_State* L) {
    if (CGAuctionHouse::m_auctioneer && CGAuctionHouse::m_canGetBidderList && CGAuctionHouse::CanSendQuery(CGAuctionHouse::LIST_TYPE::BIDDER_LIST)) {
        int32_t page = 0;

        if (lua_isnumber(L, 1)) {
            page = CGAuctionHouse::ITEMS_PER_PAGE * static_cast<int32_t>(lua_tonumber(L, 1));
        }

        BidderListItems(page);
    }

    return 0;
}

// VERIFY: d3a6eff0 manual
// OFFSET: 0x0059D5E0
static int32_t Script_GetAuctionItemInfo(lua_State* L) {
    if (!lua_isstring(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: GetAuctionItemInfo(\"type\", index)");
        return 0;
    }

    lua_checkstack(L, 12);

    const char* type = lua_tolstring(L, 1, nullptr);
    bool owned = false;
    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;
    AuctionItemInfo* auction = nullptr;
    void (*callback)(int32_t, const WOWGUID&, void*, bool) = nullptr;

    if (!SStrCmpI(type, "owner", STORM_MAX_STR)) {
        auction = index < CGAuctionHouse::m_ownerList.Count() ? &CGAuctionHouse::m_ownerList.m_data[index] : nullptr;
        owned = true;
        callback = Signal_EVENT_AUCTION_OWNED_LIST_UPDATE;
    } else if (!SStrCmpI(type, "bidder", STORM_MAX_STR)) {
        auction = GetBidderAuction(index);
        callback = Signal_EVENT_AUCTION_BIDDER_LIST_UPDATE;
    } else if (!SStrCmpI(type, "list", STORM_MAX_STR)) {
        auction = GetListAuction(index);
        callback = Signal_EVENT_AUCTION_ITEM_LIST_UPDATE;
    }

    ItemStats_C* stats = nullptr;

    if (auction) {
        WOWGUID none = WOWGUID();
        stats = g_itemDBCache.GetRecord(auction->m_itemID, none, nullptr, nullptr, false);
    }

    if (!stats) {
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnumber(L, 1.0);
        lua_pushnumber(L, -1.0);
        lua_pushnil(L);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnumber(L, 0.0);
        return CGAuctionHouse::NUM_ITEM_INFO_RESULTS;
    }

    char name[256];
    CGItem_C::BuildItemName(name, sizeof(name), auction->m_itemID, auction->m_randomPropertyID);
    lua_pushstring(L, name);

    char texture[260];
    CGItem_C::GetInventoryArtPath(texture, sizeof(texture), stats->m_displayId);
    lua_pushstring(L, texture);

    lua_pushnumber(L, auction->m_count);
    lua_pushnumber(L, stats->m_quality);

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();
    int32_t error;

    if (!player || player->CanUseItem(stats, error)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    int32_t level = static_cast<int32_t>(stats->m_requiredLevel);
    lua_pushnumber(L, level >= 1 ? level : 1);
    lua_pushnumber(L, auction->m_minBid);
    lua_pushnumber(L, auction->m_minIncrement);
    lua_pushnumber(L, auction->m_buyout);
    lua_pushnumber(L, auction->m_bid);

    if (owned && auction->m_owner == ClntObjMgrGetActivePlayer()) {
        NameCache* bidder;

        if (auction->m_bidder && (bidder = g_nameDBCache.GetRecord(auction->m_bidder.m_guid, auction->m_bidder, callback, nullptr, true))) {
            lua_pushstring(L, bidder->m_name);
        } else {
            lua_pushnil(L);
        }
    } else if (auction->m_bidder == ClntObjMgrGetActivePlayer()) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    NameCache* owner;

    if (auction->m_owner && (owner = g_nameDBCache.GetRecord(auction->m_owner.m_guid, auction->m_owner, callback, nullptr, true))) {
        lua_pushstring(L, owner->m_name);
    } else {
        lua_pushnil(L);
    }

    lua_pushnumber(L, auction->m_sold);
    return CGAuctionHouse::NUM_ITEM_INFO_RESULTS;
}

// VERIFY: e2337546 manual
// OFFSET: 0x0059DA40
static int32_t Script_PlaceAuctionBid(lua_State* L) {
    if (!lua_isstring(L, 1) || !lua_isnumber(L, 2) || !lua_isnumber(L, 3)) {
        luaL_error(L, "Usage: PlaceAuctionBid(\"type\", index, bid)");
        return 0;
    }

    if (!CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_AUCTION)) {
        return 0;
    }

    const char* type = lua_tolstring(L, 1, nullptr);
    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;
    AuctionItemInfo* auction = nullptr;
    uint32_t bid = static_cast<uint32_t>(lua_tonumber(L, 3));

    if (!SStrCmpI(type, "owner", STORM_MAX_STR)) {
        auction = GetOwnerAuction(index);
    } else if (!SStrCmpI(type, "bidder", STORM_MAX_STR)) {
        auction = GetBidderAuction(index);
    } else if (!SStrCmpI(type, "list", STORM_MAX_STR)) {
        auction = GetListAuction(index);
    }

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!auction || !player) {
        return 0;
    }

    WOWGUID auctioneer = CGAuctionHouse::m_auctioneer;

    if (!auctioneer) {
        return 0;
    }

    if (auction->m_buyout && bid > auction->m_buyout) {
        bid = auction->m_buyout;
    }

    if (bid < auction->m_minBid) {
        CGGameUI::DisplayError(ERR_AUCTION_MIN_BID);
        return 0;
    }

    if (bid <= auction->m_bid) {
        CGGameUI::DisplayError(ERR_AUCTION_HIGHER_BID);
        return 0;
    }

    if (auction->m_bid && bid < auction->m_bid + auction->m_minIncrement && (!auction->m_buyout || bid < auction->m_buyout)) {
        CGGameUI::DisplayError(ERR_AUCTION_BID_INCREMENT);
        return 0;
    }

    if (bid > CGAuctionHouse::HIGH_BID_THRESHOLD && bid > auction->m_bid + auction->m_minIncrement) {
        return 0;
    }

    uint32_t cost = bid;

    if (auction->m_bidder == player->m_obj->m_guid) {
        cost = bid - auction->m_bid;
    }

    if (player->GetCoinage() < cost) {
        CGGameUI::DisplayError(ERR_NOT_ENOUGH_MONEY);
        return 0;
    }

    WOWGUID none = WOWGUID();
    ItemStats_C* stats = g_itemDBCache.GetRecord(auction->m_itemID, none, nullptr, nullptr, false);

    if (stats && !player->GetBag()->ItemCountValid(auction->m_itemID, stats, auction->m_count, true)) {
        return 0;
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_AUCTION_PLACE_BID));
    msg.Put(auctioneer.m_guid);
    msg.Put(auction->m_auctionID);
    msg.Put(bid);
    msg.Finalize();
    ClientServices::Send2(&msg);
    CGAuctionHouse::m_lastBidAmount = bid;
    return 0;
}

// VERIFY: bd9b02e3 auto
// OFFSET: 0x0059DD00
static int32_t Script_SortAuctionItems(lua_State* L) {
    if (!lua_isstring(L, 1) || !lua_isstring(L, 2)) {
        luaL_error(L, "Usage: SortAuctionItems(\"type\", \"sort\")");
        return 0;
    }

    AuctionSortCriteria::COLUMN column = AuctionSortCriteria::COLUMN::QUALITY;
    const char* type = lua_tolstring(L, 1, nullptr);
    const char* sort = lua_tolstring(L, 2, nullptr);

    if (!AuctionSortToColumnIndex(sort, &column)) {
        return 0;
    }

    if (!SStrCmpI(type, "owner", STORM_MAX_STR)) {
        CGAuctionHouse::SortOwnedList(column);
    } else if (!SStrCmpI(type, "bidder", STORM_MAX_STR)) {
        CGAuctionHouse::SortBidderList(column);
    } else if (!SStrCmpI(type, "list", STORM_MAX_STR)) {
        CGAuctionHouse::SortBrowseList(column);
    }

    return 0;
}

// VERIFY: 312c5739 auto
// OFFSET: 0x0059F750
static int32_t Script_CloseAuctionHouse(lua_State* L) {
    CGAuctionHouse::CloseAuctionHouse();
    return 0;
}

// VERIFY: 2f0e242d manual
// OFFSET: 0x0059F760
static int32_t Script_GetAuctionSellItemInfo(lua_State* L) {
    WOWGUID sellItem = CGAuctionHouse::m_sellItem;
    CGItem_C* item;
    ItemStats_C* stats;

    if (!sellItem || !(item = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(CGAuctionHouse::m_sellItem, TYPE_ITEM, __FILE__, __LINE__))) || !(stats = g_itemDBCache.GetRecord(item->m_obj->m_entryID, sellItem, AuctionSellItemQueryCallback, nullptr, false))) {
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnumber(L, 1.0);
        lua_pushnumber(L, -1.0);
        lua_pushnil(L);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        return CGAuctionHouse::NUM_SELL_ITEM_INFO_RESULTS;
    }

    char name[256];
    item->GetFullItemName(name, sizeof(name));
    lua_pushstring(L, name);

    char texture[260];
    CGItem_C::GetInventoryArtPath(texture, sizeof(texture), stats->m_displayId);
    lua_pushstring(L, texture);

    lua_pushnumber(L, item->m_item->m_itemFieldStackCount);
    lua_pushnumber(L, stats->m_quality);

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();
    int32_t error;

    if (!player || player->CanUseItem(stats, error)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    lua_pushnumber(L, stats->m_sellPrice * item->m_item->m_itemFieldStackCount);
    lua_pushnumber(L, stats->m_sellPrice);
    lua_pushnumber(L, stats->m_stackable);
    lua_pushnumber(L, FindSellableItems(item->m_obj->m_entryID));
    return CGAuctionHouse::NUM_SELL_ITEM_INFO_RESULTS;
}

// VERIFY: 6bd4bdb4 auto
// OFFSET: 0x0059F990
static int32_t Script_StartAuction(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2) || !lua_isnumber(L, 3)) {
        luaL_error(L, "Usage: StartAuction(minBid, buyoutPrice, runTime, count)");
        return 0;
    }

    WOWGUID auctioneer = CGAuctionHouse::m_auctioneer;
    WOWGUID sellItem = CGAuctionHouse::m_sellItem;

    if (!auctioneer || !sellItem) {
        return 0;
    }

    CGItem_C* item = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(CGAuctionHouse::m_sellItem, TYPE_ITEM, __FILE__, __LINE__));

    if (!item) {
        return 0;
    }

    WOWGUID none = WOWGUID();
    ItemStats_C* stats = g_itemDBCache.GetRecord(item->m_obj->m_entryID, none, nullptr, nullptr, false);

    if (!stats) {
        return 0;
    }

    if (item->GetMaxDurability() && item->GetDurability() < item->GetMaxDurability()) {
        CGGameUI::DisplayError(ERR_AUCTION_REPAIR_ITEM);
        return 0;
    }

    if (stats->m_spellId[0] && item->m_item->m_itemFieldSpellCharges[0] != stats->m_spellCharges[0]) {
        CGGameUI::DisplayError(ERR_AUCTION_USED_CHARGES);
        return 0;
    }

    uint32_t minBid = static_cast<uint32_t>(lua_tonumber(L, 1));
    uint32_t buyout = static_cast<uint32_t>(lua_tonumber(L, 2));

    if (buyout && buyout < minBid) {
        buyout = minBid;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 3) - 1.0);
    CGAuctionHouse::RUN_TIME runTime = index >= CGAuctionHouse::RUN_TIME::NUM_RUN_TIMES ? CGAuctionHouse::RUN_TIME::RUN_TIME_DEFAULT : AUCTION_RUN_TIMES[index];
    uint32_t stackSize = 0;

    if (lua_isnumber(L, 4)) {
        stackSize = static_cast<uint32_t>(lua_tonumber(L, 4));
    }

    uint32_t numStacks = 1;

    if (lua_isnumber(L, 5)) {
        numStacks = static_cast<uint32_t>(lua_tonumber(L, 5));
    }

    if (static_cast<uint32_t>(item->m_item->m_itemFieldStackCount) >= stackSize && numStacks <= 1) {
        CDataStore msg;
        msg.Put(static_cast<uint32_t>(CMSG_AUCTION_SELL_ITEM));
        msg.Put(auctioneer.m_guid);
        msg.Put(static_cast<uint32_t>(1));
        msg.Put(sellItem.m_guid);
        msg.Put(stackSize);
        msg.Put(minBid);
        msg.Put(buyout);
        msg.Put(runTime);
        msg.Finalize();
        ClientServices::Send2(&msg);
        CGAuctionHouse::ClearSellItem();
        return 0;
    }

    int32_t numItems = FindItemForAuction(sellItem, stackSize * numStacks);

    if (!numItems) {
        CGGameUI::DisplayError(ERR_AUCTION_ENOUGH_ITEMS);
        CGAuctionHouse::ClearSellItem();
        return 0;
    }

    CGAuctionHouse::m_multisellAuctioneer = auctioneer;
    CGAuctionHouse::m_multisellBid = minBid;
    CGAuctionHouse::m_multisellBuyout = buyout;
    CGAuctionHouse::m_multisellDuration = runTime;
    CGAuctionHouse::m_multisellStackSize = stackSize;
    CGAuctionHouse::m_multisellRemaining = numStacks;
    CGAuctionHouse::m_multisellTotal = numStacks;
    CGAuctionHouse::m_numSellItems = numItems;

    if (numStacks <= 1) {
        CGAuctionHouse::SellNextItem();
        CGAuctionHouse::ClearSellItem();
    } else {
        CGAuctionHouse::m_havePendingSell = 1;
        FrameScript_SignalEvent(SCRIPT_EVENT_AUCTION_MULTISELL_START, "%d", numStacks);
        CGAuctionHouse::LockAllSellItems();
        CGAuctionHouse::SellNextItem();
    }

    return 0;
}

// VERIFY: 2139eff4 manual
// OFFSET: 0x0059FD60
static int32_t Script_GetAuctionItemTimeLeft(lua_State* L) {
    if (!lua_isstring(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: GetAuctionItemTimeLeft(\"type\", index)");
        return 0;
    }

    const char* type = lua_tolstring(L, 1, nullptr);
    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;
    AuctionItemInfo* auction;

    if (!SStrCmpI(type, "owner", STORM_MAX_STR)) {
        auction = index < CGAuctionHouse::m_ownerList.Count() ? &CGAuctionHouse::m_ownerList.m_data[index] : nullptr;
    } else if (!SStrCmpI(type, "bidder", STORM_MAX_STR)) {
        auction = GetBidderAuction(index);
    } else if (!SStrCmpI(type, "list", STORM_MAX_STR)) {
        auction = GetListAuction(index);
    } else {
        auction = nullptr;
    }

    if (!auction) {
        lua_pushnumber(L, 0.0);
        return 1;
    }

    uint32_t now = OsGetAsyncTimeMs();

    if (static_cast<int32_t>(now - auction->m_expireTime) < 0) {
        if (auction->m_sold == AuctionItemInfo::SALE_STATE::UNSOLD) {
            uint32_t timeLeft = auction->m_expireTime - now;

            for (uint32_t i = 0; i < CGAuctionHouse::NUM_TIME_LEFT_THRESHOLDS; i++) {
                if (timeLeft < s_timeLeftThresholds[i]) {
                    CGAuctionHouse::TIME_LEFT_CATEGORY category = static_cast<CGAuctionHouse::TIME_LEFT_CATEGORY>(i + 1);
                    lua_pushnumber(L, category);
                    return 1;
                }
            }

            lua_pushnumber(L, CGAuctionHouse::TIME_LEFT_CATEGORY::TIME_LEFT_VERY_LONG);
        } else if (auction->m_sold == AuctionItemInfo::SALE_STATE::SOLD) {
            lua_pushnumber(L, (auction->m_expireTime - now) / 1000);
        }

        return 1;
    }

    lua_pushnumber(L, 1.0);

    if (auction->m_sold == AuctionItemInfo::SALE_STATE::SOLD || now - auction->m_expireTime > CGAuctionHouse::EXPIRY_GRACE_MS) {
        CGAuctionHouse::AuctionItemExpired(auction->m_auctionID);
    }

    return 1;
}

// STATIC: 0x00ACF638
static FrameScript_Method s_ScriptFunctions[] = {
    { "CloseAuctionHouse", &Script_CloseAuctionHouse },
    { "GetAuctionHouseDepositRate", &Script_GetAuctionHouseDepositRate },
    { "CalculateAuctionDeposit", &Script_CalculateAuctionDeposit },
    { "ClickAuctionSellItemButton", &Script_ClickAuctionSellItemButton },
    { "GetAuctionSellItemInfo", &Script_GetAuctionSellItemInfo },
    { "StartAuction", &Script_StartAuction },
    { "QueryAuctionItems", &Script_QueryAuctionItems },
    { "GetOwnerAuctionItems", &Script_GetOwnerAuctionItems },
    { "GetBidderAuctionItems", &Script_GetBidderAuctionItems },
    { "GetNumAuctionItems", &Script_GetNumAuctionItems },
    { "GetAuctionItemInfo", &Script_GetAuctionItemInfo },
    { "GetAuctionItemLink", &Script_GetAuctionItemLink },
    { "GetAuctionItemTimeLeft", &Script_GetAuctionItemTimeLeft },
    { "PlaceAuctionBid", &Script_PlaceAuctionBid },
    { "GetAuctionItemClasses", &Script_GetAuctionItemClasses },
    { "GetAuctionItemSubClasses", &Script_GetAuctionItemSubClasses },
    { "GetAuctionInvTypes", &Script_GetAuctionInvTypes },
    { "CanSendAuctionQuery", &Script_CanSendAuctionQuery },
    { "SortAuctionItems", &Script_SortAuctionItems },
    { "SetSelectedAuctionItem", &Script_SetSelectedAuctionItem },
    { "GetSelectedAuctionItem", &Script_GetSelectedAuctionItem },
    { "IsAuctionSortReversed", &Script_IsAuctionSortReversed },
    { "CancelAuction", &Script_CancelAuction },
    { "CanCancelAuction", &Script_CanCancelAuction },
    { "GetAuctionSort", &Script_GetAuctionSort },
    { "SortAuctionClearSort", &Script_SortAuctionClearSort },
    { "SortAuctionSetSort", &Script_SortAuctionSetSort },
    { "SortAuctionApplySort", &Script_SortAuctionApplySort },
    { "CancelSell", &Script_CancelSell },
    { "SetAuctionsTabShowing", &Script_SetAuctionsTabShowing },
};

// VERIFY: 1cd28449 auto
// OFFSET: 0x0059B100
void AuctionHouseRegisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_RegisterFunction(s_ScriptFunctions[i].name, s_ScriptFunctions[i].method);
    }
}

// VERIFY: 1534eb2e auto
// OFFSET: 0x0059B130
void AuctionHouseUnregisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_UnregisterFunction(s_ScriptFunctions[i].name);
    }
}
