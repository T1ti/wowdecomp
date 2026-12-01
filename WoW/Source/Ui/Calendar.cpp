#include "Calendar.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/DB/Rec/HolidayNamesRec.h"
#include "WoW/Source/DB/Rec/HolidaysRec.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/ClientServices.h"
#include <cstdlib>
#include <cstring>
#include "Engine/Source/Base/CDataStore.h"
#include "Engine/Source/FrameScript/FrameScript.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Source/DB/Rec/FactionTemplateRec.h"
#include "WoW/Source/DB/Rec/LfgDungeonsRec.h"
#include "WoW/Source/Ui/LFGInfo.h"
#include "WoW/Source/Object/ObjectClient/Unit_C.h"
#include "WoW/Source/Object/Unit.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/Ui/Types.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/FriendList.h"
#include "WoW/Source/Ui/CalendarEvent.h"
#include "WoW/Common/WowTime.h"
#include "Engine/Source/ConsoleBase/ConsoleVar.h"
#include "WoW/Source/Game/GameTime.h"
#include "WoW/Source/DB/Rec/MapRec.h"
#include "WoW/Source/Client.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include "WoW/Source/Ui/GameUI.h"
#include "WoW/Source/Ui/GuildInfo.h"
#include "WoW/Source/Ui/ChatFrame.h"
#include "WoW/Source/Ui/MailInfo.h"
#include "WoW/Source/DB/Rec/HolidayDescriptionsRec.h"
#include "WoW/Source/DB/DBClient/DBCacheInstances.h"
#include "WoW/Source/Object/Object.h"
#include "WoW/Source/Object/Player.h"
#include "Engine/Source/Os/TimeManager.h"
#include <malloc.h>
#include <cstdint>
#include "Engine/Source/FrameScript/FrameScript_Object.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include "Engine/Source/lua-5.1/src/lauxlib.h"
#include "WoW/Source/WowServices/RealmConnection.h"
#include "WoW/Source/Ui/ScriptEvents.h"
#include "Engine/Source/FrameXML/LoadXML.h"
#include "WoW/Source/DB/Rec/ChrClassesRec.h"
#include "WoW/Source/DB/Rec/MapDifficultyRec.h"
#include "WoW/Source/Game/GameClient/NameCache.h"
#include "WoW/Source/Net/Types.h"

// STATIC: 0x00AD0340
static TSList<CalendarPendingInvite, TSGetLink<CalendarPendingInvite> > s_pendingInvites;

// STATIC: 0x00AD0350
CalendarEventData s_eventClipboard;

// STATIC: 0x00AD0328
static TSList<CALENDARHOLIDAYNODE, TSGetLink<CALENDARHOLIDAYNODE> > s_holidays;

// STATIC: 0x00AD0334
static TSList<CALENDARRAIDRESETNODE, TSGetLink<CALENDARRAIDRESETNODE> > s_raidResets;

// STATIC: 0x00C20808
// Previous, current and next month, by day (inferred names).
static const uint32_t CALENDAR_VISIBLE_MONTHS = 3;
static const uint32_t MAX_DAYS_PER_MONTH = 31;

static TSGrowableArray<CalendarDayEvent*> s_days[CALENDAR_VISIBLE_MONTHS][MAX_DAYS_PER_MONTH];

// STATIC: 0x00C20DD8
static CalendarEventTables s_eventTables;

// STATIC: 0x00C20F38
TSHashTable<DYNAMICHOLIDAYHASH, HASHKEY_NONE> s_dynamicHolidays;

// STATIC: 0x00C20F60
TSFixedArray<int32_t> s_eventTextures[2];

// STATIC: 0x00C207EC
CGCalendarEvent* CGCalendar::m_curEvent;

// STATIC: 0x00C207F0
uint8_t CGCalendar::m_initialize;

// STATIC: 0x00C207F1
uint8_t CGCalendar::m_openedCalendar;

// STATIC: 0x00C207F2
uint8_t CGCalendar::m_calendarReceived;

// STATIC: 0x00C207E8
CalendarDayEvent* CGCalendar::m_contextEventInfo;

// STATIC: 0x00C207FC
uint32_t CGCalendar::m_lastEventTime;

// STATIC: 0x00C207F4
int32_t CGCalendar::m_numInitialPending;

// STATIC: 0x00C207F3
uint8_t CGCalendar::m_actionPending;

// VERIFY: 339c2c98 auto
// OFFSET: 0x005C4240
void CGCalendar::InitializeGame() {
    CGCalendar::m_curEvent = nullptr;
    CGCalendar::m_initialize = 1;
    CGCalendar::m_openedCalendar = 0;
    CGCalendar::m_calendarReceived = 0;
    CGCalendar::m_numInitialPending = 0;

    ClientServices::SetMessageHandler(SMSG_CALENDAR_SEND_CALENDAR, PH_CALENDAR_GROUP, nullptr);
    ClientServices::SetMessageHandler(SMSG_CALENDAR_SEND_EVENT, PH_CALENDAR_GROUP, nullptr);
    ClientServices::SetMessageHandler(SMSG_CALENDAR_EVENT_INVITE, PH_CALENDAR_GROUP, nullptr);
    ClientServices::SetMessageHandler(SMSG_CALENDAR_EVENT_INVITE_REMOVED, PH_CALENDAR_GROUP, nullptr);
    ClientServices::SetMessageHandler(SMSG_CALENDAR_EVENT_STATUS, PH_CALENDAR_GROUP, nullptr);
    ClientServices::SetMessageHandler(SMSG_CALENDAR_EVENT_INVITE_NOTES, PH_CALENDAR_GROUP, nullptr);
    ClientServices::SetMessageHandler(SMSG_CALENDAR_FILTER_GUILD, PH_CALENDAR_GROUP, nullptr);
    ClientServices::SetMessageHandler(SMSG_CALENDAR_ARENA_TEAM, PH_CALENDAR_GROUP, nullptr);
    ClientServices::SetMessageHandler(SMSG_CALENDAR_RAID_LOCKOUT_ADDED, PH_CALENDAR_GROUP, nullptr);
    ClientServices::SetMessageHandler(SMSG_CALENDAR_RAID_LOCKOUT_REMOVED, PH_CALENDAR_GROUP, nullptr);
    ClientServices::SetMessageHandler(SMSG_CALENDAR_RAID_LOCKOUT_UPDATED, PH_CALENDAR_GROUP, nullptr);
    ClientServices::SetMessageHandler(SMSG_CALENDAR_EVENT_INVITE_ALERT, PH_CALENDAR_GROUP, nullptr);
    ClientServices::SetMessageHandler(SMSG_CALENDAR_EVENT_INVITE_REMOVED_ALERT, PH_CALENDAR_GROUP, nullptr);
    ClientServices::SetMessageHandler(SMSG_CALENDAR_EVENT_INVITE_STATUS_ALERT, PH_CALENDAR_GROUP, nullptr);
    ClientServices::SetMessageHandler(SMSG_CALENDAR_EVENT_INVITE_NOTES_ALERT, PH_CALENDAR_GROUP, nullptr);
    ClientServices::SetMessageHandler(SMSG_CALENDAR_EVENT_REMOVED_ALERT, PH_CALENDAR_GROUP, nullptr);
    ClientServices::SetMessageHandler(SMSG_CALENDAR_EVENT_UPDATED_ALERT, PH_CALENDAR_GROUP, nullptr);
    ClientServices::SetMessageHandler(SMSG_CALENDAR_EVENT_MODERATOR_STATUS_ALERT, PH_CALENDAR_GROUP, nullptr);
    ClientServices::SetMessageHandler(SMSG_CALENDAR_SEND_NUM_PENDING, PH_CALENDAR_GROUP, nullptr);
    ClientServices::SetMessageHandler(SMSG_CALENDAR_CLEAR_PENDING_ACTION, PH_CALENDAR_GROUP, nullptr);
}

// VERIFY: d8756e5f auto
// OFFSET: 0x005B9430
const char* GetHolidayName(int32_t holidayId) {
    HolidaysRec* holiday = g_holidaysDB.GetRecord(holidayId);

    if (!holiday) {
        return nullptr;
    }

    HolidayNamesRec* name = g_holidayNamesDB.GetRecord(holiday->m_holidayNameID);
    return name ? name->m_name : nullptr;
}

// STATIC: 0x00ACFFE4
static const char* s_fullDateMonthNames[12] = { "FULLDATE_MONTH_JANUARY", "FULLDATE_MONTH_FEBRUARY", "FULLDATE_MONTH_MARCH", "FULLDATE_MONTH_APRIL", "FULLDATE_MONTH_MAY", "FULLDATE_MONTH_JUNE", "FULLDATE_MONTH_JULY", "FULLDATE_MONTH_AUGUST", "FULLDATE_MONTH_SEPTEMBER", "FULLDATE_MONTH_OCTOBER", "FULLDATE_MONTH_NOVEMBER", "FULLDATE_MONTH_DECEMBER" };

// VERIFY: f2885c19 manual
// OFFSET: 0x005B7E50
size_t CGCalendar::GetDateTimeText(char* buf, uint32_t size, uint32_t time) {
    STORM_ASSERT(buf);

    WowTime date;
    WowTime::WowDecodeTime(time, &date);
    char dateText[256] = { 0 };

    if (date.m_year >= 0 && date.m_month >= 0 && date.m_monthDay >= 0 && date.m_weekDay >= 0) {
        SStrPrintf(dateText, sizeof(dateText), FrameScript_GetText("FULLDATE", -1, GENDER_NOT_APPLICABLE), FrameScript_GetText(s_weekdayNames[date.m_weekDay], -1, GENDER_NOT_APPLICABLE), FrameScript_GetText(s_fullDateMonthNames[date.m_month], -1, GENDER_NOT_APPLICABLE), date.m_monthDay + 1, date.m_year + 2000, date.m_month + 1);
    }

    char timeText[64] = { 0 };
    int32_t hour = date.m_hour;

    if (hour >= 0) {
        int32_t minute = date.m_minute;

        if (minute >= 0) {
            if (CVar::Lookup("timeMgrUseMilitaryTime")->m_intValue) {
                SStrPrintf(timeText, sizeof(timeText), FrameScript_GetText("TIME_TWENTYFOURHOURS", -1, GENDER_NOT_APPLICABLE), hour, minute);
            } else {
                const char* token = "TIME_TWELVEHOURAM";

                if (!hour) {
                    hour = 12;
                } else if (hour == 12) {
                    token = "TIME_TWELVEHOURPM";
                } else if (hour > 12) {
                    hour -= 12;
                    token = "TIME_TWELVEHOURPM";
                }

                SStrPrintf(timeText, sizeof(timeText), FrameScript_GetText(token, -1, GENDER_NOT_APPLICABLE), hour, minute);
            }
        }
    }

    return SStrPrintf(buf, size, FrameScript_GetText("FULLDATE_AND_TIME", -1, GENDER_NOT_APPLICABLE), dateText, timeText);
}

// VERIFY: 0d10e0e8 auto
// OFFSET: 0x005B8E50
static int32_t QSortTextures(const void* a, const void* b) {
    const LfgDungeonsRec* rec1 = g_lfgDungeonsDB.GetRecord(*static_cast<const int32_t*>(a));
    const LfgDungeonsRec* rec2 = g_lfgDungeonsDB.GetRecord(*static_cast<const int32_t*>(b));
    STORM_ASSERT(rec1 && rec2);

    int32_t result = rec2->m_expansionLevel - rec1->m_expansionLevel;

    if (!result) {
        return SStrSortUTF8I(rec1->m_name, rec2->m_name, STORM_MAX_STR);
    }

    return result;
}

// VERIFY: 14fb4767 auto
// OFFSET: 0x005B9960
void CGCalendar::CalendarError(const char* error, uintptr_t arg) {
    char buffer[3000];

    if (arg) {
        SStrPrintf(buffer, sizeof(buffer), FrameScript_GetText(error, -1, GENDER_NOT_APPLICABLE), arg);
    } else {
        SStrPrintf(buffer, sizeof(buffer), FrameScript_GetText(error, -1, GENDER_NOT_APPLICABLE));
    }

    FrameScript_SignalEvent(SCRIPT_EVENT_CALENDAR_UPDATE_ERROR, "%s", buffer);
    CGCalendar::m_actionPending = 0;
    FrameScript_SignalEvent(SCRIPT_EVENT_CALENDAR_ACTION_PENDING, "%b", 0);
}

// VERIFY: de197260 manual
// OFFSET: 0x005BBBB0
void CGCalendar::QueryPendingInvites() {
    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_CALENDAR_GET_NUM_PENDING));
    msg.Finalize();
    ClientServices::Send2(&msg);
}

// VERIFY: 9ea81fd7 manual
// OFFSET: 0x005BE2A0
void CGCalendar::EnterWorld() {
    CGCalendar::m_actionPending = 0;
    FrameScript_SignalEvent(SCRIPT_EVENT_CALENDAR_ACTION_PENDING, "%b", 0);

    if (!CGCalendar::m_initialize) {
        return;
    }

    CGUnit_C* player = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        return;
    }

    memset(&s_eventClipboard, 0, sizeof(s_eventClipboard));
    CGCalendar::QueryPendingInvites();

    uint32_t counts[2] = { 0, 0 };
    int32_t numRecords = g_lfgDungeonsDB.GetNumRecords();

    for (int32_t i = 0; i < numRecords; i++) {
        LfgDungeonsRec* rec = g_lfgDungeonsDB.GetRecordByIndex(i);

        if (!rec) {
            continue;
        }

        if (rec->m_faction >= 0) {
            FactionTemplateRec* faction = g_factionTemplateDB.GetRecord(player->m_unit->unitFieldFactiontemplate);
            int32_t group = (faction->m_factionGroup & FACTION_GROUP_MASK_HORDE) ? 0 : ((faction->m_factionGroup & FACTION_GROUP_MASK_ALLIANCE) ? 1 : -1);

            if (group != rec->m_faction) {
                continue;
            }
        }

        if (rec->m_typeID == CGLookingForGroup::DUNGEON_TYPE::LFG_TYPE_DUNGEON) {
            counts[0]++;
        } else if (rec->m_typeID == CGLookingForGroup::DUNGEON_TYPE::LFG_TYPE_RAID) {
            counts[1]++;
        }
    }

    for (uint32_t i = 0; i < 2; i++) {
        s_eventTextures[i].SetCount(counts[i]);
    }

    counts[0] = 0;
    counts[1] = 0;

    for (int32_t i = 0; i < numRecords; i++) {
        LfgDungeonsRec* rec = g_lfgDungeonsDB.GetRecordByIndex(i);

        if (!rec) {
            continue;
        }

        if (rec->m_faction >= 0) {
            FactionTemplateRec* faction = g_factionTemplateDB.GetRecord(player->m_unit->unitFieldFactiontemplate);
            int32_t group = (faction->m_factionGroup & FACTION_GROUP_MASK_HORDE) ? 0 : ((faction->m_factionGroup & FACTION_GROUP_MASK_ALLIANCE) ? 1 : -1);

            if (group != rec->m_faction) {
                continue;
            }
        }

        if (rec->m_typeID == CGLookingForGroup::DUNGEON_TYPE::LFG_TYPE_DUNGEON) {
            s_eventTextures[0].m_data[counts[0]++] = rec->m_id;
        } else if (rec->m_typeID == CGLookingForGroup::DUNGEON_TYPE::LFG_TYPE_RAID) {
            s_eventTextures[1].m_data[counts[1]++] = rec->m_id;
        }
    }

    qsort(s_eventTextures[0].m_data, counts[0], sizeof(int32_t), QSortTextures);
    qsort(s_eventTextures[1].m_data, counts[1], sizeof(int32_t), QSortTextures);
    CGCalendar::m_initialize = 0;
}

// VERIFY: 963a0c94 manual
// OFFSET: 0x005BEC70
uint32_t CGCalendar::CountPendingInvites() {
    uint32_t count = 0;

    for (CalendarPendingInvite* invite = s_pendingInvites.Head(); invite; invite = s_pendingInvites.Next(invite)) {
        if (invite->m_inviterGuid && !FriendList::s_friendList->IsIgnored(invite->m_inviterGuid, false)) {
            count++;
        }
    }

    return count > static_cast<uint32_t>(CGCalendar::m_numInitialPending) ? count : CGCalendar::m_numInitialPending;
}

// VERIFY: 6c9627bd manual
// OFFSET: 0x005C3FE0
int32_t PH_CALENDAR_GROUP(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    uint8_t clearPending = 1;

    switch (msgId) {
        case SMSG_CALENDAR_SEND_CALENDAR:
            PH_SMSG_CALENDAR_SEND_CALENDAR(msg);
            break;

        case SMSG_CALENDAR_SEND_EVENT:
            CGCalendar::ProcessGetEvent(msg);
            break;

        case SMSG_CALENDAR_FILTER_GUILD:
        case SMSG_CALENDAR_ARENA_TEAM:
            CGCalendar::ProcessInitialInviteList(msg);
            break;

        case SMSG_CALENDAR_EVENT_INVITE:
            CGCalendar::ProcessInvite(msg, &clearPending);

            if (!clearPending) {
                return 1;
            }

            break;

        case SMSG_CALENDAR_EVENT_INVITE_REMOVED:
            CGCalendar::ProcessInviteRemoved(msg, &clearPending);

            if (!clearPending) {
                return 1;
            }

            break;

        case SMSG_CALENDAR_EVENT_STATUS:
            CGCalendar::ProcessInviteStatus(msg, &clearPending);

            if (!clearPending) {
                return 1;
            }

            break;

        case SMSG_CALENDAR_RAID_LOCKOUT_ADDED:
            CGCalendar::ProcessLockoutAdded(msg);
            break;

        case SMSG_CALENDAR_RAID_LOCKOUT_REMOVED:
            CGCalendar::ProcessLockoutRemoved(msg);
            break;

        case SMSG_CALENDAR_EVENT_INVITE_ALERT:
            CGCalendar::ProcessInviteAlert(msg);
            return 1;

        case SMSG_CALENDAR_EVENT_INVITE_REMOVED_ALERT:
            CGCalendar::ProcessInviteRemovedAlert(msg);
            return 1;

        case SMSG_CALENDAR_EVENT_INVITE_STATUS_ALERT:
            CGCalendar::ProcessInviteStatusAlert(msg);
            return 1;

        case SMSG_CALENDAR_EVENT_REMOVED_ALERT:
            CGCalendar::ProcessEventRemovedAlert(msg, &clearPending);

            if (!clearPending) {
                return 1;
            }

            break;

        case SMSG_CALENDAR_EVENT_UPDATED_ALERT:
            CGCalendar::ProcessEventUpdatedAlert(msg, &clearPending);

            if (!clearPending) {
                return 1;
            }

            break;

        case SMSG_CALENDAR_EVENT_MODERATOR_STATUS_ALERT:
            CGCalendar::ProcessInviteModeratorStatusAlert(msg, &clearPending);

            if (!clearPending) {
                return 1;
            }

            break;

        case SMSG_CALENDAR_SEND_NUM_PENDING:
            CGCalendar::UpdatePendingInvites(msg);
            break;

        case SMSG_CALENDAR_EVENT_INVITE_NOTES:
            CGCalendar::ProcessInviteNotes(msg, &clearPending);

            if (!clearPending) {
                return 1;
            }

            break;

        case SMSG_CALENDAR_EVENT_INVITE_NOTES_ALERT:
            CGCalendar::ProcessInviteNotesAlert(msg);
            return 1;

        case SMSG_CALENDAR_RAID_LOCKOUT_UPDATED:
            CGCalendar::ProcessLockoutUpdated(msg);
            break;
    }

    CGCalendar::m_actionPending = 0;
    FrameScript_SignalEvent(SCRIPT_EVENT_CALENDAR_ACTION_PENDING, "%b", 0);
    return 1;
}

// VERIFY: 11872a05 manual
// OFFSET: 0x005C1E40
CalendarEventTables::CalendarEventTables() {
    for (int32_t i = 0; i < NUM_CALENDAR_EVENT_TABLES; i++) {
        this->m_counts[i] = 0;
    }
}

// VERIFY: d895f606 manual
// OFFSET: 0x005BE220
void CalendarEventTables::Clear() {
    for (uint32_t i = 0; i < NUM_CALENDAR_EVENT_TABLES; i++) {
        this->m_counts[i] = 0;
        this->m_tables[i].InternalClear(0);
    }
}

// VERIFY: 27b54cc9 manual
// OFFSET: 0x005BEAD0
void CGCalendar::ShutdownGame() {
    if (CGCalendar::m_curEvent) {
        delete CGCalendar::m_curEvent;
    }

    memset(&s_eventClipboard, 0, sizeof(s_eventClipboard));
    s_eventTables.Clear();
    s_holidays.Clear();
    s_raidResets.Clear();
    s_pendingInvites.Clear();
    s_dynamicHolidays.InternalClear(0);

    for (uint32_t month = 0; month < CALENDAR_VISIBLE_MONTHS; month++) {
        for (uint32_t day = 0; day < MAX_DAYS_PER_MONTH; day++) {
            s_days[month][day].m_count = 0;
        }
    }

    for (uint32_t i = 0; i < 2; i++) {
        if (s_eventTextures[i].m_count) {
            s_eventTextures[i].Clear();
        }
    }

    ClientServices::ClearMessageHandler(SMSG_CALENDAR_SEND_CALENDAR);
    ClientServices::ClearMessageHandler(SMSG_CALENDAR_SEND_EVENT);
    ClientServices::ClearMessageHandler(SMSG_CALENDAR_EVENT_INVITE);
    ClientServices::ClearMessageHandler(SMSG_CALENDAR_EVENT_INVITE_REMOVED);
    ClientServices::ClearMessageHandler(SMSG_CALENDAR_EVENT_STATUS);
    ClientServices::ClearMessageHandler(SMSG_CALENDAR_EVENT_INVITE_NOTES);
    ClientServices::ClearMessageHandler(SMSG_CALENDAR_FILTER_GUILD);
    ClientServices::ClearMessageHandler(SMSG_CALENDAR_ARENA_TEAM);
    ClientServices::ClearMessageHandler(SMSG_CALENDAR_RAID_LOCKOUT_REMOVED);
    ClientServices::ClearMessageHandler(SMSG_CALENDAR_RAID_LOCKOUT_ADDED);
    ClientServices::ClearMessageHandler(SMSG_CALENDAR_RAID_LOCKOUT_UPDATED);
    ClientServices::ClearMessageHandler(SMSG_CALENDAR_EVENT_INVITE_ALERT);
    ClientServices::ClearMessageHandler(SMSG_CALENDAR_EVENT_INVITE_REMOVED_ALERT);
    ClientServices::ClearMessageHandler(SMSG_CALENDAR_EVENT_INVITE_STATUS_ALERT);
    ClientServices::ClearMessageHandler(SMSG_CALENDAR_EVENT_INVITE_NOTES_ALERT);
    ClientServices::ClearMessageHandler(SMSG_CALENDAR_EVENT_REMOVED_ALERT);
    ClientServices::ClearMessageHandler(SMSG_CALENDAR_EVENT_UPDATED_ALERT);
    ClientServices::ClearMessageHandler(SMSG_CALENDAR_EVENT_MODERATOR_STATUS_ALERT);
    ClientServices::ClearMessageHandler(SMSG_CALENDAR_SEND_NUM_PENDING);
    ClientServices::ClearMessageHandler(SMSG_CALENDAR_CLEAR_PENDING_ACTION);
}

// VERIFY: 24ff9070 auto
// OFFSET: 0x005B7CE0
void CGCalendar::UpdatePendingInvites(CDataStore* msg) {
    int32_t previous = CGCalendar::m_numInitialPending;
    msg->Get(reinterpret_cast<uint32_t&>(CGCalendar::m_numInitialPending));

    if (CGCalendar::m_numInitialPending != previous) {
        FrameScript_SignalEvent(SCRIPT_EVENT_CALENDAR_UPDATE_PENDING_INVITES, nullptr);
    }
}

// STATIC: 0x00ACFF8C
int32_t CGCalendar::m_absMonth = -1;

// STATIC: 0x00ACFF90
int32_t CGCalendar::m_absYear = 4;

// STATIC: 0x00C20800
int32_t CGCalendar::m_absMonthDays;

// STATIC: 0x00C20F78
CalendarEventSelection CGCalendar::m_selectedEvent;

// STATIC: 0x00C20F90
CalendarEventSelection CGCalendar::m_contextEvent;

// VERIFY: e086b5b0 auto
// OFFSET: 0x005B7A10
int32_t CGCalendar::GetDaysInMonth(int32_t month, int32_t year, int32_t* days, int32_t* weekDay) {
    WowTime date;
    date.m_month = month;
    date.m_monthDay = 0;
    date.m_year = year;
    date.AddDays(0, false);
    *weekDay = date.m_weekDay;
    date.m_month = month + 1;

    if (month == 12) {
        year++;
        date.m_month = 0;
    }

    date.m_year = year;
    date.AddDays(-1, false);
    *days = date.m_monthDay + 1;
    return date.m_monthDay + 1;
}

// VERIFY: a29063fa manual
// OFFSET: 0x005B8EC0
int32_t CGCalendar::GetMonth(int32_t offset, int32_t* month, int32_t* year, int32_t* days, int32_t* weekDay) {
    if (CGCalendar::m_absMonthDays) {
        *month = CGCalendar::m_absMonth;
        *year = CGCalendar::m_absYear;
    } else {
        *month = g_clientGameTime.m_month;
        *year = g_clientGameTime.m_year;
    }

    if (offset) {
        *year += offset / 12;
        *month += offset % 12;

        if (*month >= 12) {
            ++*year;
            *month -= 12;
        } else if (*month < 0) {
            --*year;
            *month += 12;
        }
    }

    int32_t clampedYear = *year;

    if (clampedYear >= 30) {
        clampedYear = 30;
    }

    *year = clampedYear;

    if (clampedYear <= 4) {
        *year = 4;
        int32_t clampedMonth = *month;

        if (clampedMonth <= 10) {
            clampedMonth = 10;
        }

        *month = clampedMonth;
    }

    return CGCalendar::GetDaysInMonth(*month, *year, days, weekDay);
}

// VERIFY: 897b7493 manual
// OFFSET: 0x005B8F70
int32_t CGCalendar::ClampAbsMonthDay(int32_t month, int32_t year, int32_t* outMonth, int32_t* outYear, int32_t* days, int32_t* weekDay) {
    int32_t minYear = g_clientGameTime.m_year - 5;
    int32_t maxYear = minYear + 10;

    if (year < minYear) {
        *outYear = minYear;
    } else if (year <= maxYear) {
        *outYear = year;
    } else {
        *outYear = maxYear;
    }

    int32_t clampedYear = *outYear;

    if (clampedYear >= 30) {
        clampedYear = 30;
    }

    *outYear = clampedYear;

    if (clampedYear < 4) {
        *outYear = 4;
    }

    *outMonth = abs(month % 12);
    return CGCalendar::GetDaysInMonth(*outMonth, *outYear, days, weekDay);
}

// VERIFY: e9369a93 manual
// OFFSET: 0x005B9000
bool CGCalendar::ComputeEventIndex(const CalendarEventSelection* selection, int32_t* monthOffset, int32_t* day, int32_t* index) {
    *monthOffset = 0;
    *day = 0;
    *index = 0;

    if (!selection->m_eventID && !selection->m_holidayID && !selection->m_startTime) {
        return false;
    }

    WowTime date;
    WowTime::WowDecodeTime(selection->m_startTime, &date);
    uint32_t month = 12 * (date.m_year - CGCalendar::m_absYear) - CGCalendar::m_absMonth + date.m_month + 1;

    if (month > 2) {
        return false;
    }

    TSGrowableArray<CalendarDayEvent*>* info = &s_days[month][date.m_monthDay];

    for (uint32_t i = 0; i < info->Count(); i++) {
        CalendarDayEvent* event = info->m_data[i];

        if (!event) {
            continue;
        }

        bool match = false;

        if (selection->m_eventID) {
            match = selection->m_eventID == event->m_eventID;
        }

        if (selection->m_holidayID) {
            match = selection->m_holidayID == event->m_holidayID;

            if (!match) {
                continue;
            }

            if (selection->m_eventType < 0) {
                match = selection->m_endTime == event->m_endTime;
            }
        }

        if (!match) {
            continue;
        }

        *monthOffset = month - 1;
        *day = date.m_monthDay;
        *index = i;
        return true;
    }

    return false;
}

// STATIC: 0x00C207F8
uint32_t CGCalendar::m_lastInviteTime;

// VERIFY: adfc66bf manual
// OFFSET: 0x005B7A80
bool GameCalendarGetMaxCreateDate(WowTime* date) {
    int32_t years = (g_clientGameTime.m_month + 13) / 12;
    date->m_month = (g_clientGameTime.m_month + 13) % 12;
    date->m_year = years + g_clientGameTime.m_year;
    date->m_monthDay = 0;
    date->AddDays(-1, false);
    int32_t year = date->m_year;

    if (year >= 31) {
        year = 31;
    }

    date->m_year = year;
    return date->SetHourAndMinutes(23u, 59u);
}

// STATIC: 0x00ACFF94
static CVar** s_eventFilters[NUM_CALENDAR_EVENT_TABLES] = { nullptr, nullptr, &s_cvCalendarShowLockouts, &s_cvCalendarShowResets, nullptr, &s_cvCalendarShowWeeklyHolidays, &s_cvCalendarShowDarkmoon, &s_cvCalendarShowBattlegrounds };

// VERIFY: f0f4c3be auto
// OFFSET: 0x005B7820
CalendarDayEvent::CalendarDayEvent() {
    this->m_eventID = 0;
    this->m_startTime = 0;
    this->m_alarmTime = 0;
    this->m_endTime = 0;
    this->m_holidayID = 0;
    this->m_type = CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_NONE;
    this->m_flags = CALENDAR_DAY_EVENT_FLAGS::CALENDAR_DAY_FLAG_NONE;
    this->m_eventType = -1;
    this->m_textureID = 0;
    this->m_inviteStatus = CALENDAR_STATUS::CALENDAR_STATUS_INVITED;
    this->m_inviteID = 0;
    this->m_creatorGUID = WOWGUID();
    this->m_alarmCallback = nullptr;
    this->m_sequenceIndex = 0;
    this->m_sequenceLength = 0;
}

// VERIFY: 5c4f6f0e manual
// OFFSET: 0x005B7890
int32_t CalendarDayEvent::GetSequenceType() const {
    if (this->m_sequenceLength <= 1) {
        return 4;
    }

    if (!this->m_sequenceIndex) {
        return 1;
    }

    return (this->m_sequenceIndex != this->m_sequenceLength - 1) + 2;
}

// VERIFY: a55134c1 manual
// OFFSET: 0x005BFAB0
static bool ComputeEventOccurrence(const WowTime* now, const WowTime* rangeStart, const WowTime* rangeEnd, WowTime* outEnd, HolidaysRec* holiday, int32_t index, bool* weekly, int32_t interval, WowTime* outStart) {
    *weekly = false;
    DYNAMICHOLIDAYHASH* dynamic = CalendarGetHolidayInfo(holiday->m_id);
    const int32_t* durations;
    const int32_t* holidayDate;
    int32_t looping;

    if (dynamic) {
        durations = dynamic->m_duration;
        holidayDate = dynamic->m_date;
        looping = dynamic->m_looping;
    } else {
        looping = holiday->m_looping;
        durations = holiday->m_duration;
        holidayDate = holiday->m_date;
    }

    if (index > 0 && !durations[index]) {
        return false;
    }

    int32_t duration = durations[index];

    if (!duration) {
        duration = 24;
    }

    int32_t durationMinutes = 60 * duration;

    for (uint32_t i = 0; i < MAX_HOLIDAY_DATES; i++) {
        if (!holidayDate[i]) {
            continue;
        }

        WowTime::WowDecodeTime(holidayDate[i], outStart);
        const WowTime* reference = now;

        if (holiday->m_flags & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_PLAYER) {
            outStart->m_tzHours = g_clientGameTime.m_tzHours;
            outStart->ConvertToLocal(*outStart);
        }

        int32_t days = 0;

        if (outStart->m_weekDay >= 0 && outStart->m_month < 0 && outStart->m_monthDay < 0 && outStart->m_year < 0) {
            reference = rangeStart;
            *weekly = true;
            int32_t diff = outStart->m_weekDay - rangeStart->m_weekDay;
            days = diff + (diff < 0 ? 7 : 0);
        }

        if (outStart->m_minute < 0) {
            outStart->m_minute = reference->m_minute;
        }

        if (outStart->m_hour < 0) {
            outStart->m_hour = reference->m_hour;
        }

        if (outStart->m_monthDay < 0) {
            outStart->m_monthDay = reference->m_monthDay;
        }

        if (outStart->m_month < 0) {
            outStart->m_month = reference->m_month;
        }

        if (outStart->m_year < 0) {
            int32_t year = CGCalendar::m_absYear;

            if (CGCalendar::m_absYear < 0) {
                year = g_clientGameTime.m_year;
                CGCalendar::m_absYear = year;

                if (year < 0) {
                    year = 4;
                    CGCalendar::m_absYear = 4;
                }
            }

            outStart->m_year = year;

            if (!CGCalendar::m_absMonth && outStart->m_month == 11) {
                outStart->m_year--;
            }
        }

        if (days) {
            outStart->AddDays(days, false);
        }

        for (int32_t j = 0; j < index; j++) {
            int32_t previous = durations[j];

            if (!previous) {
                previous = 24;
            }

            outStart->AddHolidayDuration(60 * previous);
        }

        bool after = *rangeEnd < *outStart;

        if (looping) {
            STORM_ASSERT(holidayDate[1] == 0);

            if (after) {
                return false;
            }

            while (true) {
                *outEnd = *outStart;
                outEnd->AddHolidayDuration(durationMinutes);

                if (!(*rangeStart >= *outEnd)) {
                    break;
                }

                outStart->AddHolidayDuration(interval);

                if (*rangeEnd < *outStart) {
                    return false;
                }
            }

            goto found;
        }

        if (!after) {
            *outEnd = *outStart;
            outEnd->AddHolidayDuration(durationMinutes);

            if (!(*outEnd < *rangeStart)) {
                goto found;
            }
        }
    }

    return false;

found:
    if (!outStart->m_hour && !outStart->m_minute) {
        outStart->AddMinutes(1);
    }

    if (!outEnd->m_hour && !outEnd->m_minute) {
        outEnd->AddMinutes(-1);
    }

    return true;
}

// VERIFY: 649c97da manual
// OFFSET: 0x005BFD20
static int QSortEvents(const void* a, const void* b) {
    const CalendarDayEvent* left = *static_cast<CalendarDayEvent* const*>(a);
    const CalendarDayEvent* right = *static_cast<CalendarDayEvent* const*>(b);

    if ((left->m_flags & CALENDAR_DAY_EVENT_FLAGS::CALENDAR_DAY_FLAG_PENDING_INVITE) && !(right->m_flags & CALENDAR_DAY_EVENT_FLAGS::CALENDAR_DAY_FLAG_PENDING_INVITE)) {
        return -1;
    }

    if (!(left->m_flags & CALENDAR_DAY_EVENT_FLAGS::CALENDAR_DAY_FLAG_PENDING_INVITE) && (right->m_flags & CALENDAR_DAY_EVENT_FLAGS::CALENDAR_DAY_FLAG_PENDING_INVITE)) {
        return 1;
    }

    if ((left->m_type & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_SORT_PRIORITY_MASK) && !(right->m_type & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_SORT_PRIORITY_MASK)) {
        return -1;
    }

    if (!(left->m_type & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_SORT_PRIORITY_MASK) && (right->m_type & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_SORT_PRIORITY_MASK)) {
        return 1;
    }

    uint32_t leftHoliday = left->m_type & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_HOLIDAY;

    if (leftHoliday && !(right->m_type & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_HOLIDAY)) {
        return -1;
    }

    if (!leftHoliday && (right->m_type & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_HOLIDAY)) {
        return 1;
    }

    int32_t rightPriority = -1;
    int32_t leftPriority = -1;
    HolidaysRec* leftRec = nullptr;

    if (leftHoliday) {
        DYNAMICHOLIDAYHASH* dynamic = s_dynamicHolidays.Ptr(static_cast<uint32_t>(left->m_eventID), HASHKEY_NONE());

        if (dynamic) {
            leftPriority = dynamic->m_priority;
        } else {
            leftRec = g_holidaysDB.GetRecord(static_cast<int32_t>(left->m_eventID));

            if (leftRec) {
                leftPriority = leftRec->m_priority;
            }
        }
    }

    HolidaysRec* rightRec = nullptr;

    if (right->m_type & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_HOLIDAY) {
        DYNAMICHOLIDAYHASH* dynamic = s_dynamicHolidays.Ptr(static_cast<uint32_t>(right->m_eventID), HASHKEY_NONE());

        if (dynamic) {
            rightPriority = dynamic->m_priority;
        } else {
            rightRec = g_holidaysDB.GetRecord(static_cast<int32_t>(right->m_eventID));

            if (rightRec) {
                rightPriority = rightRec->m_priority;
            }
        }
    }

    int32_t result = rightPriority - leftPriority;

    if (result) {
        return result;
    }

    result = left->GetSequenceType() - right->GetSequenceType();

    if (result) {
        return result;
    }

    result = left->m_startTime - right->m_startTime;

    if (result) {
        return result;
    }

    const char* leftName = left->m_title;
    const char* rightName = right->m_title;

    if (leftRec) {
        HolidayNamesRec* name = g_holidayNamesDB.GetRecord(leftRec->m_holidayNameID);

        if (name) {
            leftName = name->m_name;
        }
    } else if (left->m_type & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_RAID_MASK) {
        MapRec* map = g_mapDB.GetRecord(left->m_holidayID);

        if (map) {
            leftName = map->m_MapName_lang;
        }
    }

    if (rightRec) {
        HolidayNamesRec* name = g_holidayNamesDB.GetRecord(rightRec->m_holidayNameID);

        if (name) {
            rightName = name->m_name;
        }
    } else if (right->m_type & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_RAID_MASK) {
        MapRec* map = g_mapDB.GetRecord(right->m_holidayID);

        if (map) {
            rightName = map->m_MapName_lang;
        }
    }

    return SStrCmpUTF8I(leftName, rightName, STORM_MAX_STR);
}

// VERIFY: e79c8713 manual
// OFFSET: 0x005BFF30
void CGCalendar::UpdateDisplayList(bool signal) {
    if (!CGCalendar::m_absMonthDays) {
        int32_t year = g_clientGameTime.m_year;
        int32_t month = g_clientGameTime.m_month;
        CGCalendar::m_absMonth = month;
        CGCalendar::m_absYear = year;

        if (year < 30) {
            if (year <= 4) {
                year = 4;
                CGCalendar::m_absYear = 4;

                if (g_clientGameTime.m_month <= 10) {
                    month = 10;
                    CGCalendar::m_absMonth = 10;
                }
            }
        } else {
            year = 30;
            CGCalendar::m_absYear = 30;
        }

        int32_t weekDay;
        CGCalendar::GetDaysInMonth(month, year, &CGCalendar::m_absMonthDays, &weekDay);
        CGCalendar::CalculateEvents(true);
        return;
    }

    int32_t month = (CGCalendar::m_absMonth + 11) % 12;
    int32_t year = month == 11 ? CGCalendar::m_absYear - 1 : CGCalendar::m_absYear;

    for (uint32_t m = 0; m < CALENDAR_VISIBLE_MONTHS; m++) {
        for (uint32_t d = 0; d < MAX_DAYS_PER_MONTH; d++) {
            TSGrowableArray<CalendarDayEvent*>& list = s_days[m][d];
            uint32_t count = 0;
            list.m_count = 0;

            WowTime date;
            date.m_month = month;
            date.m_monthDay = d;
            date.m_year = year;
            uint32_t hash;
            WowTime::WowEncodeTime(hash, &date);

            for (uint32_t t = 0; t < NUM_CALENDAR_EVENT_TABLES; t++) {
                CVar** filter = s_eventFilters[t];

                if (filter && !(*filter && (*filter)->m_intValue)) {
                    continue;
                }

                CALENDAREVENTHASH* entry = s_eventTables.m_tables[t].Ptr(hash, HASHKEY_NONE());

                if (!entry) {
                    continue;
                }

                uint32_t numEvents = entry->m_events.Count();
                list.SetCount(count + numEvents);

                for (uint32_t k = 0; k < numEvents; k++) {
                    CalendarDayEvent* event = entry->m_events.m_data[k];

                    if (!FriendList::s_friendList->IsIgnored(event->m_creatorGUID, false)) {
                        list.m_data[count++] = event;
                    }
                }
            }

            list.SetCount(count);
        }

        for (uint32_t d = 0; d < MAX_DAYS_PER_MONTH; d++) {
            qsort(s_days[m][d].m_data, s_days[m][d].Count(), sizeof(CalendarDayEvent*), QSortEvents);
        }

        month = (month + 1) % 12;

        if (!month && ++year >= 31) {
            break;
        }
    }

    if (signal) {
        FrameScript_SignalEvent(SCRIPT_EVENT_CALENDAR_UPDATE_EVENT_LIST, nullptr);
    }
}

// VERIFY: c7d9d86f manual
// OFFSET: 0x005C0240
void CGCalendar::SetFilter(CVar* var, int32_t value) {
    if (!var || !CGCalendar::m_absMonthDays) {
        return;
    }

    int32_t month = (CGCalendar::m_absMonth + 11) % 12;
    int32_t year = month == 11 ? CGCalendar::m_absYear - 1 : CGCalendar::m_absYear;

    for (uint32_t m = 0; m < CALENDAR_VISIBLE_MONTHS; m++) {
        for (uint32_t d = 0; d < MAX_DAYS_PER_MONTH; d++) {
            TSGrowableArray<CalendarDayEvent*>& list = s_days[m][d];
            uint32_t count = 0;
            list.m_count = 0;

            WowTime date;
            date.m_month = month;
            date.m_monthDay = d;
            date.m_year = year;
            uint32_t hash;
            WowTime::WowEncodeTime(hash, &date);

            for (uint32_t t = 0; t < NUM_CALENDAR_EVENT_TABLES; t++) {
                CVar** filter = s_eventFilters[t];

                if (filter && *filter && !(*filter == var ? value : (*filter)->m_intValue)) {
                    continue;
                }

                CALENDAREVENTHASH* entry = s_eventTables.m_tables[t].Ptr(hash, HASHKEY_NONE());

                if (!entry) {
                    continue;
                }

                uint32_t numEvents = entry->m_events.Count();
                list.SetCount(count + numEvents);

                for (uint32_t k = 0; k < numEvents; k++) {
                    CalendarDayEvent* event = entry->m_events.m_data[k];

                    if (!FriendList::s_friendList->IsIgnored(event->m_creatorGUID, false)) {
                        list.m_data[count++] = event;
                    }
                }
            }

            list.SetCount(count);
        }

        for (uint32_t d = 0; d < MAX_DAYS_PER_MONTH; d++) {
            qsort(s_days[m][d].m_data, s_days[m][d].Count(), sizeof(CalendarDayEvent*), QSortEvents);
        }

        month = (month + 1) % 12;

        if (!month && ++year >= 31) {
            break;
        }
    }
}

// VERIFY: 6146a69c manual
// OFFSET: 0x005C04F0
void CGCalendar::InitHolidays() {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return;
    }

    int32_t factionMask = 0;
    int32_t faction = player->GetPVPFactionIndex();

    if (faction == 1) {
        factionMask = 1;
    } else if (faction == 0) {
        factionMask = 2;
    }

    if (!(factionMask & 3)) {
        return;
    }

    int8_t region = static_cast<int8_t>(s_region);

    for (int32_t i = 0; i < g_holidaysDB.GetNumRecords(); i++) {
        HolidaysRec* holiday = i < 0 || i >= g_holidaysDB.GetNumRecords() ? nullptr : &g_holidaysDB.m_records[i];
        DYNAMICHOLIDAYHASH* dynamic = CalendarGetHolidayInfo(holiday->m_id);
        int32_t regionMask = dynamic ? dynamic->m_region : holiday->m_region;

        if (regionMask && !((1 << (region - 1)) & regionMask)) {
            continue;
        }

        int32_t looping;
        int32_t filterType;
        int32_t* flags;
        int32_t* durations;

        if (dynamic) {
            looping = dynamic->m_looping;
            flags = dynamic->m_calendarFlags;
            durations = dynamic->m_duration;
            filterType = dynamic->m_calendarFilterType;
        } else {
            looping = holiday->m_looping;
            filterType = holiday->m_calendarFilterType;
            flags = holiday->m_calendarFlags;
            durations = holiday->m_duration;
        }

        for (int32_t j = 0; j < MAX_HOLIDAY_DURATIONS; j++) {
            if (!(factionMask & flags[j])) {
                continue;
            }

            CALENDARHOLIDAYNODE* node = s_holidays.NewNode(TSLIST_LINK_BEFORE, 0, 0);

            if (!node) {
                continue;
            }

            node->m_holiday = holiday;
            node->m_index = j;

            if (looping) {
                int32_t total = durations[j];

                if (!total) {
                    total = 24;
                }

                node->m_duration = total;

                for (int32_t k = 0; k < MAX_HOLIDAY_DURATIONS; k++) {
                    if (k != j) {
                        node->m_duration += durations[k];
                    }

                    if (!k && !durations[0]) {
                        node->m_duration += 3;
                    }
                }

                node->m_duration *= 60;
            }

            if (filterType == HOLIDAY_CALENDAR_FILTER_WEEKLY_HOLIDAYS) {
                node->m_type = CALENDAR_EVENT_TABLE_WEEKLY_HOLIDAY;
            } else if (filterType == HOLIDAY_CALENDAR_FILTER_DARKMOON) {
                node->m_type = CALENDAR_EVENT_TABLE_DARKMOON;
            } else if (filterType == HOLIDAY_CALENDAR_FILTER_BATTLEGROUNDS) {
                node->m_type = CALENDAR_EVENT_TABLE_BATTLEGROUND;
            }
        }
    }
}

// VERIFY: 0650d640 manual
// OFFSET: 0x005C2030
void CGCalendar::InsertEvent(CalendarDayEvent* eventInfo, int32_t table) {
    STORM_ASSERT(eventInfo);

    uint32_t originalEnd = eventInfo->m_endTime;
    WowTime start;
    WowTime end;
    WowTime::WowDecodeTime(eventInfo->m_startTime, &start);

    if (eventInfo->m_endTime) {
        WowTime::WowDecodeTime(eventInfo->m_endTime, &end);

        if (end.m_year == -1) {
            end.m_year = 31;
        }
    } else {
        end = start;
    }

    WowTime day = start;
    uint32_t numDays = 0;

    while (day <= end) {
        numDays++;
        day.AddDays(1, false);
    }

    int32_t month = start.m_month;
    uint32_t sequence = 0;
    bool first = true;
    TSHashTable<CALENDAREVENTHASH, HASHKEY_NONE>* events = &s_eventTables.m_tables[table];

    do {
        WowTime key;
        key.m_month = month;
        key.m_monthDay = start.m_monthDay;
        key.m_year = start.m_year;
        uint32_t hash;
        WowTime::WowEncodeTime(hash, &key);
        CALENDAREVENTHASH* entry = events->Ptr(hash, HASHKEY_NONE());

        if (!entry) {
            s_eventTables.m_counts[table]++;
            entry = events->New(hash, HASHKEY_NONE(), 0, 0);
        }

        if (!first) {
            void* mem = SMemAlloc(sizeof(CalendarDayEvent), __FILE__, __LINE__, 0);

            if (mem) {
                memcpy(mem, eventInfo, sizeof(CalendarDayEvent));
                eventInfo = static_cast<CalendarDayEvent*>(mem);
            } else {
                eventInfo = nullptr;
            }
        }

        eventInfo->m_sequenceIndex = sequence;
        eventInfo->m_sequenceLength = numDays;
        sequence++;

        CalendarDayEvent** slot = entry->m_events.New();

        if (slot) {
            *slot = eventInfo;
        }

        if (first) {
            memset(&start, 0xFF, 12);
            first = false;
        }

        start.AddDays(1, false);

        if (start > end) {
            break;
        }

        month = start.m_month;
    } while (start.m_month != end.m_month || start.m_monthDay != end.m_monthDay || end.m_hour || end.m_minute);

    if (numDays > 1) {
        eventInfo->m_startTime = originalEnd;
    }
}

// VERIFY: 1cd1e699 manual
// OFFSET: 0x005C23C0
void CGCalendar::CalculateEvents(bool signal) {
    s_eventTables.m_counts[CALENDAR_EVENT_TABLE_HOLIDAY] = 0;
    s_eventTables.m_tables[CALENDAR_EVENT_TABLE_HOLIDAY].InternalClear(0);
    s_eventTables.m_counts[CALENDAR_EVENT_TABLE_WEEKLY_HOLIDAY] = 0;
    s_eventTables.m_tables[CALENDAR_EVENT_TABLE_WEEKLY_HOLIDAY].InternalClear(0);
    s_eventTables.m_counts[CALENDAR_EVENT_TABLE_DARKMOON] = 0;
    s_eventTables.m_tables[CALENDAR_EVENT_TABLE_DARKMOON].InternalClear(0);
    s_eventTables.m_counts[CALENDAR_EVENT_TABLE_BATTLEGROUND] = 0;
    s_eventTables.m_tables[CALENDAR_EVENT_TABLE_BATTLEGROUND].InternalClear(0);
    s_eventTables.m_counts[CALENDAR_EVENT_TABLE_RAID_RESET] = 0;
    s_eventTables.m_tables[CALENDAR_EVENT_TABLE_RAID_RESET].InternalClear(0);

    WowTime start;
    WowTime end;
    WowTime rangeStart;
    WowTime rangeEnd;
    rangeStart.m_year = CGCalendar::m_absYear;
    rangeStart.m_month = CGCalendar::m_absMonth;
    rangeStart.m_monthDay = 0;
    rangeStart.SetHourAndMinutes(0u, 0u);
    rangeStart.AddDays(-6, false);
    rangeEnd.m_month = CGCalendar::m_absMonth;
    rangeEnd.m_monthDay = 0;
    rangeEnd.m_year = CGCalendar::m_absYear;
    rangeEnd.SetHourAndMinutes(0u, 0u);
    rangeEnd.AddDays(42, false);

    if (!s_holidays.Head()) {
        CGCalendar::InitHolidays();
    }

    for (CALENDARHOLIDAYNODE* node = s_holidays.Head(); node; node = s_holidays.Next(node)) {
        bool weekly = false;

        if (ComputeEventOccurrence(&g_clientGameTime, &rangeStart, &rangeEnd, &end, node->m_holiday, node->m_index, &weekly, node->m_duration, &start)) {
            if (weekly) {
                node->m_duration = 10080;
            } else {
                start.AddDays(0, false);
                end.AddDays(0, false);
            }

            WowTime::WowEncodeTime(node->m_startTime, &start);
            WowTime::WowEncodeTime(node->m_endTime, &end);
        } else {
            node->m_startTime = 0;
            node->m_endTime = 0;
        }
    }

    for (CALENDARHOLIDAYNODE* node = s_holidays.Head(); node; node = s_holidays.Next(node)) {
        if (!node->m_startTime) {
            continue;
        }

        HolidaysRec* holiday = g_holidaysDB.GetRecord(node->m_holiday->m_id);

        if (!holiday) {
            continue;
        }

        HolidayNamesRec* name = g_holidayNamesDB.GetRecord(holiday->m_holidayNameID);

        if (!name || !name->m_name) {
            continue;
        }

        if (node->m_duration) {
            WowTime::WowDecodeTime(node->m_startTime, &start);
            WowTime::WowDecodeTime(node->m_endTime, &end);

            if (end.m_year == -1) {
                end.m_year = 31;
            }

            if (!(start < rangeEnd)) {
                continue;
            }

            while (start.m_year < 31) {
                uint32_t startTime;
                uint32_t endTime;
                WowTime::WowEncodeTime(startTime, &start);
                WowTime::WowEncodeTime(endTime, &end);

                void* mem = SMemAlloc(sizeof(CalendarDayEvent), __FILE__, __LINE__, 0);
                CalendarDayEvent* event = mem ? new (mem) CalendarDayEvent() : nullptr;
                event->m_eventID = node->m_holiday->m_id;
                event->m_title[0] = '\0';
                event->m_startTime = startTime;
                event->m_endTime = endTime;
                event->m_type = CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_HOLIDAY;
                CGCalendar::InsertEvent(event, node->m_type);
                start.AddHolidayDuration(node->m_duration);
                end.AddHolidayDuration(node->m_duration);

                if (!(start < rangeEnd)) {
                    break;
                }
            }
        } else {
            void* mem = SMemAlloc(sizeof(CalendarDayEvent), __FILE__, __LINE__, 0);
            CalendarDayEvent* event = mem ? new (mem) CalendarDayEvent() : nullptr;
            event->m_eventID = node->m_holiday->m_id;
            event->m_title[0] = '\0';
            event->m_startTime = node->m_startTime;
            event->m_endTime = node->m_endTime;
            event->m_type = CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_HOLIDAY;
            CGCalendar::InsertEvent(event, node->m_type);
        }
    }

    WowTime reset;

    for (CALENDARRAIDRESETNODE* node = s_raidResets.Head(); node; node = s_raidResets.Next(node)) {
        if (!node->m_startTime || !node->m_interval) {
            continue;
        }

        WowTime::WowDecodeTime(node->m_startTime, &reset);
        reset.AddHolidayDuration(node->m_interval);

        while (reset < rangeEnd && reset.m_year < 31) {
            if (reset > rangeStart) {
                void* mem = SMemAlloc(sizeof(CalendarDayEvent), __FILE__, __LINE__, 0);
                CalendarDayEvent* event = mem ? new (mem) CalendarDayEvent() : nullptr;
                event->m_holidayID = node->m_mapID;
                event->m_title[0] = '\0';
                event->m_type = CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_RAID_RESET;
                WowTime::WowEncodeTime(event->m_startTime, &reset);
                CGCalendar::InsertEvent(event, CALENDAR_EVENT_TABLE_RAID_RESET);
            }

            reset.AddHolidayDuration(node->m_interval);
        }
    }

    CGCalendar::UpdateDisplayList(signal);
}

// VERIFY: 0e8aff06 manual
// OFFSET: 0x005B7B30
bool CGCalendar::ValidateDate(const WowTime* date) {
    WowTime check = *date;
    check.m_tzHours = date->m_tzHours;

    WowTime limit;
    limit.m_month = 10;
    limit.m_monthDay = 23;
    limit.m_year = 4;
    limit.AddDays(0, false);
    limit.SetHourAndMinutes(0u, 0u);
    check.SetHourAndMinutes(limit.m_hour, limit.m_minute);

    if (check < limit) {
        return false;
    }

    limit.m_month = 0;
    limit.m_monthDay = 0;
    limit.m_year = 31;
    limit.AddDays(-1, false);
    limit.SetHourAndMinutes(23u, 59u);
    check.SetHourAndMinutes(limit.m_hour, limit.m_minute);
    return !(check > limit);
}

// VERIFY: 06530d5a auto
// OFFSET: 0x005B91A0
bool CGCalendar::GetDayEvent(uint32_t offset, uint32_t day) {
    if (offset + 1 > 2 || day >= 31) {
        return false;
    }

    WowTime date;
    int32_t month = 0;
    int32_t year = 0;
    int32_t days;
    int32_t weekDay;
    CGCalendar::GetMonth(offset, &month, &year, &days, &weekDay);
    date.SetDate(month, day, year);
    return CGCalendar::ValidateDate(&date);
}

// VERIFY: b060f4e8 auto
// OFFSET: 0x005B9220
int32_t CGCalendar::GetNumDayEvents(uint32_t offset, uint32_t day) {
    if (!CGCalendar::GetDayEvent(offset, day)) {
        return 0;
    }

    return s_days[offset + 1][day].Count();
}

// VERIFY: 28aef737 auto
// OFFSET: 0x005B92B0
int32_t CGCalendar::GetFirstPendingInviteIndex(uint32_t offset, uint32_t day) {
    if (!CGCalendar::GetDayEvent(offset, day)) {
        return -1;
    }

    TSGrowableArray<CalendarDayEvent*>& list = s_days[offset + 1][day];

    for (uint32_t i = 0; i < list.Count(); i++) {
        if (list.m_data[i] && (list.m_data[i]->m_flags & CALENDAR_DAY_EVENT_FLAGS::CALENDAR_DAY_FLAG_PENDING_INVITE)) {
            return i;
        }
    }

    return -1;
}

// VERIFY: b580c245 auto
// OFFSET: 0x005B7910
static void __stdcall FireEventAlarm(CGameTime* time, void* param) {
    CalendarDayEvent* event = static_cast<CalendarDayEvent*>(param);
    WowTime alarm;
    WowTime::WowDecodeTime(event->m_alarmTime, &alarm);
    alarm.m_tzHours = 0;

    if (*time == alarm && (event->m_inviteStatus == CALENDAR_STATUS::CALENDAR_STATUS_CONFIRMED || event->m_inviteStatus == CALENDAR_STATUS::CALENDAR_STATUS_ACCEPTED)) {
        WowTime start;
        WowTime::WowDecodeTime(event->m_startTime, &start);
        FrameScript_SignalEvent(SCRIPT_EVENT_CALENDAR_EVENT_ALARM, "%s%d%d", event->m_title, start.m_hour, start.m_minute);
        CGameTime::GameTimeUnregisterCallback(event->m_alarmCallback);
        event->m_alarmCallback = nullptr;
    }
}

// VERIFY: fecc7261 auto
// OFFSET: 0x005B79B0
void CalendarDayEvent::ScheduleAlarm() {
    WowTime alarm;
    WowTime::WowDecodeTime(this->m_startTime, &alarm);
    alarm.m_tzHours = 0;
    alarm.AddMinutes(-15);
    WowTime::WowEncodeTime(this->m_alarmTime, &alarm);
    this->m_alarmCallback = g_clientGameTime.GameTimeRegisterCallback(&alarm, FireEventAlarm, this);
}

// VERIFY: 4db791b6 manual
// OFFSET: 0x005B8D10
CalendarDayEvent::~CalendarDayEvent() {
    if (this->m_alarmCallback) {
        CGameTime::GameTimeUnregisterCallback(this->m_alarmCallback);
        this->m_alarmCallback = nullptr;
    }
}

// VERIFY: f6c769b5 auto
// OFFSET: 0x005B7AF0
static uint32_t EncodeDate(int32_t month, int32_t monthDay, int32_t year) {
    WowTime date;
    date.m_month = month;
    date.m_monthDay = monthDay;
    date.m_year = year;
    uint32_t value;
    WowTime::WowEncodeTime(value, &date);
    return value;
}

// VERIFY: 5341ec83 manual
// OFFSET: 0x005B7C00
bool CGCalendar::ValidateCreateDate(const WowTime* date) {
    if (!CGCalendar::ValidateDate(date)) {
        return false;
    }

    WowTime check = *date;
    check.m_tzHours = date->m_tzHours;
    WowTime limit;
    limit = g_clientGameTime;
    check.SetHourAndMinutes(limit.m_hour, limit.m_minute);

    if (check < limit) {
        return false;
    }

    GameCalendarGetMaxCreateDate(&limit);
    check.SetHourAndMinutes(limit.m_hour, limit.m_minute);
    return !(check > limit);
}

// VERIFY: 5f5b9bac auto
// OFFSET: 0x005B7CC0
void CGCalendar::ProcessInitialInviteList(CDataStore* msg) {
    CGCalendar::m_curEvent->ProcessInitialInviteList(msg);
}

// VERIFY: ce5df57d manual
// OFFSET: 0x005B7D20
bool CGCalendar::CanEditCurrentEvent() {
    if (!CGCalendar::m_curEvent) {
        return false;
    }

    if (CGCalendar::m_curEvent->m_flags & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_GUILD_ANNOUNCEMENT) {
        return CGGuildInfo::CanEditGuildEvent();
    }

    return CGCalendar::m_curEvent->IsModerator();
}

// VERIFY: 784b0912 manual
// OFFSET: 0x005B7D60
void CGCalendar::SetInviteStatus(uint32_t index, uint32_t status) {
    if (!CGCalendar::CanEditCurrentEvent()) {
        return;
    }

    if (CGCalendar::m_curEvent->m_new || !CGCalendar::m_actionPending) {
        CGCalendar::m_curEvent->SetInviteStatus(index, status);
    }
}

// VERIFY: 60d9ba2b manual
// OFFSET: 0x005B7DC0
void CGCalendar::SetModeratorStatus(uint32_t index, uint32_t status) {
    if (!CGCalendar::CanEditCurrentEvent()) {
        return;
    }

    if (CGCalendar::m_curEvent->m_new || !CGCalendar::m_actionPending) {
        CGCalendar::m_curEvent->SetModeratorStatus(index, status);
    }
}

// VERIFY: 4354a74f auto
// OFFSET: 0x005B7E20
void CGCalendar::SetActionPending(uint8_t pending) {
    CGCalendar::m_actionPending = pending;
    FrameScript_SignalEvent(SCRIPT_EVENT_CALENDAR_ACTION_PENDING, "%b", pending);
}

// VERIFY: 7820a65b auto
// OFFSET: 0x005B7FD0
const char* CGCalendar::GetCalendarTypeString(uint32_t flags) {
    if (flags & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_PLAYER) {
        return "PLAYER";
    }

    if (flags & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_GUILD_ANNOUNCEMENT) {
        return "GUILD_ANNOUNCEMENT";
    }

    if (flags & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_GUILD_EVENT) {
        return "GUILD_EVENT";
    }

    if (flags & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_SYSTEM) {
        return "SYSTEM";
    }

    if (flags & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_HOLIDAY) {
        return "HOLIDAY";
    }

    if (flags & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_RAID_LOCKOUT) {
        return "RAID_LOCKOUT";
    }

    if (flags & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_RAID_RESET) {
        return "RAID_RESET";
    }

    if (flags & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_UNKNOWN_0002) {
        return "PLAYER";
    }

    if (flags & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_UNKNOWN_0100) {
        return "PLAYER";
    }

    return "";
}

// VERIFY: ab94a6ff auto
// OFFSET: 0x005B9140
uint32_t CGCalendar::GetDateKey(uint32_t time) {
    WowTime date;
    WowTime::WowDecodeTime(time, &date);
    WowTime key;
    key.m_month = date.m_month;
    key.m_monthDay = date.m_monthDay;
    key.m_year = date.m_year;
    uint32_t value;
    WowTime::WowEncodeTime(value, &key);
    return value;
}

// VERIFY: 9cf4e561 auto
// OFFSET: 0x005B9260
CalendarDayEvent* CGCalendar::GetDayEvent(uint32_t offset, uint32_t day, uint32_t index) {
    if (CGCalendar::GetDayEvent(offset, day) && index < s_days[offset + 1][day].Count()) {
        return s_days[offset + 1][day].m_data[index];
    }

    return nullptr;
}

// VERIFY: 9bc3f579 auto
// OFFSET: 0x005B9310
void CGCalendar::GetEvent(uint32_t offset, uint32_t day, uint32_t index) {
    if (CGCalendar::m_actionPending || offset + 1 > 2 || day >= 31 || index >= s_days[offset + 1][day].Count()) {
        return;
    }

    CalendarDayEvent* event = CGCalendar::GetDayEvent(offset, day, index);

    if (event && (event->m_type & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_SORT_PRIORITY_MASK)) {
        CDataStore msg;
        msg.Put(static_cast<uint32_t>(CMSG_CALENDAR_GET_EVENT));
        msg.Put(event->m_eventID);
        msg.Finalize();
        ClientServices::Send2(&msg);
        CGCalendar::SetActionPending(1);
        return;
    }

    CGCalendar::m_selectedEvent.m_eventID = event->m_eventID;
    CGCalendar::m_selectedEvent.m_startTime = event->m_startTime;
    CGCalendar::m_selectedEvent.m_endTime = event->m_endTime;
    CGCalendar::m_selectedEvent.m_holidayID = event->m_holidayID;
    CGCalendar::m_selectedEvent.m_eventType = event->m_type;
    FrameScript_SignalEvent(SCRIPT_EVENT_CALENDAR_OPEN_EVENT, "%s", CGCalendar::GetCalendarTypeString(event->m_type));
}

// VERIFY: b3fb02e5 auto
// OFFSET: 0x005B9490
const char* GetHolidayDescription(int32_t holidayId) {
    HolidaysRec* holiday = g_holidaysDB.GetRecord(holidayId);

    if (!holiday) {
        return nullptr;
    }

    HolidayDescriptionsRec* description = g_holidayDescriptionsDB.GetRecord(holiday->m_holidayDescriptionID);
    return description ? description->m_description : nullptr;
}

// VERIFY: 820bfaa2 manual
// OFFSET: 0x005B94F0
bool CGCalendar::SetEventDate(uint32_t month, uint32_t monthDay, uint32_t year) {
    if (!CGCalendar::m_curEvent) {
        return false;
    }

    bool canEdit = (CGCalendar::m_curEvent->m_flags & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_GUILD_ANNOUNCEMENT) ? CGGuildInfo::CanEditGuildEvent() : CGCalendar::m_curEvent->IsModerator();

    if (!canEdit) {
        return false;
    }

    return CGCalendar::m_curEvent->SetDate(month, monthDay, year);
}

// VERIFY: 613d12ff manual
// OFFSET: 0x005B9540
bool CGCalendar::SetEventTime(uint32_t hour, uint32_t minute) {
    if (!CGCalendar::m_curEvent) {
        return false;
    }

    bool canEdit = (CGCalendar::m_curEvent->m_flags & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_GUILD_ANNOUNCEMENT) ? CGGuildInfo::CanEditGuildEvent() : CGCalendar::m_curEvent->IsModerator();

    if (!canEdit) {
        return false;
    }

    return CGCalendar::m_curEvent->SetTime(hour, minute);
}

// VERIFY: 8d81e954 manual
// OFFSET: 0x005B9590
bool CGCalendar::SetEventLockoutDate(uint32_t month, uint32_t monthDay, uint32_t year) {
    if (!CGCalendar::m_curEvent) {
        return false;
    }

    bool canEdit = (CGCalendar::m_curEvent->m_flags & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_GUILD_ANNOUNCEMENT) ? CGGuildInfo::CanEditGuildEvent() : CGCalendar::m_curEvent->IsModerator();

    if (!canEdit) {
        return false;
    }

    return CGCalendar::m_curEvent->SetLockoutDate(month, monthDay, year);
}

// VERIFY: 0685eff6 manual
// OFFSET: 0x005B95E0
bool CGCalendar::SetEventLockoutTime(uint32_t hour, uint32_t minute) {
    if (!CGCalendar::m_curEvent) {
        return false;
    }

    bool canEdit = (CGCalendar::m_curEvent->m_flags & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_GUILD_ANNOUNCEMENT) ? CGGuildInfo::CanEditGuildEvent() : CGCalendar::m_curEvent->IsModerator();

    if (!canEdit) {
        return false;
    }

    return CGCalendar::m_curEvent->SetLockoutTime(hour, minute);
}

// VERIFY: a4ee2027 manual
// OFFSET: 0x005B9630
void CGCalendar::SetEventTextureID(uint32_t index) {
    if (!CGCalendar::CanEditCurrentEvent()) {
        return;
    }

    uint32_t list;

    if (CGCalendar::m_curEvent->m_type == CALENDAR_TYPE::CALENDAR_TYPE_DUNGEON) {
        list = 0;
    } else if (CGCalendar::m_curEvent->m_type == CALENDAR_TYPE::CALENDAR_TYPE_RAID) {
        list = 1;
    } else {
        return;
    }

    if (index < s_eventTextures[list].Count()) {
        CGCalendar::m_curEvent->SetTextureID(s_eventTextures[list].m_data[index]);
    }
}

// VERIFY: 51286ab1 auto
// OFFSET: 0x005B96A0
void CGCalendar::RemoveEvent() {
    if (CGCalendar::m_actionPending || !CGCalendar::m_curEvent || CGCalendar::m_curEvent->m_new) {
        return;
    }

    if (CGCalendar::CanEditCurrentEvent()) {
        if (!CGCalendar::m_curEvent->RemoveEvent()) {
            return;
        }
    } else if (!CGCalendar::m_curEvent->RemoveInviteByGUID(ClntObjMgrGetActivePlayer())) {
        return;
    }

    CGCalendar::SetActionPending(1);
}

// VERIFY: efc33489 auto
// OFFSET: 0x005B9700
int32_t CGCalendar::GetTextureIndex(uint32_t type, int32_t textureID) {
    uint32_t list;

    if (type == CALENDAR_TYPE_DUNGEON) {
        list = 0;
    } else if (type == CALENDAR_TYPE_RAID) {
        list = 1;
    } else {
        return -1;
    }

    for (uint32_t i = 0; i < s_eventTextures[list].Count(); i++) {
        if (s_eventTextures[list].m_data[i] == textureID) {
            return i;
        }
    }

    return -1;
}

// VERIFY: eee7ac59 manual
// OFFSET: 0x005B9760
EventInviteInfo* CGCalendar::GetCurrentEventInvite(WOWGUID guid) {
    return CGCalendar::m_curEvent ? CGCalendar::m_curEvent->GetInvite(guid) : nullptr;
}

// VERIFY: 2ca20a00 auto
// OFFSET: 0x005B9780
void CGCalendar::RemoveInvite(uint32_t index) {
    if (CGCalendar::m_actionPending || !CGCalendar::m_curEvent || !CGCalendar::m_curEvent->RemoveInvite(index)) {
        return;
    }

    if (CGCalendar::m_curEvent->m_new) {
        FrameScript_SignalEvent(SCRIPT_EVENT_CALENDAR_UPDATE_INVITE_LIST, nullptr);
    } else {
        CGCalendar::SetActionPending(1);
    }
}

// VERIFY: 783bd655 auto
// OFFSET: 0x005B97D0
void CGCalendar::SelectContextEvent(uint32_t offset, uint32_t day, uint32_t index) {
    if (!CGCalendar::GetDayEvent(offset, day) || index >= s_days[offset + 1][day].Count()) {
        return;
    }

    CalendarDayEvent* event = s_days[offset + 1][day].m_data[index];

    if (!event) {
        return;
    }

    CGCalendar::m_contextEvent.m_eventID = event->m_eventID;
    CGCalendar::m_contextEvent.m_startTime = event->m_startTime;
    CGCalendar::m_contextEvent.m_endTime = event->m_endTime;
    CGCalendar::m_contextEvent.m_holidayID = event->m_holidayID;
    CGCalendar::m_contextEvent.m_eventType = event->m_type;
    CGCalendar::m_contextEventInfo = event;
}

// VERIFY: 11d7b720 manual
// OFFSET: 0x005B9860
void CGCalendar::ContextMenuInviteRSVP(CalendarDayEvent* event, uint32_t status) {
    if (!event || CGCalendar::m_actionPending) {
        return;
    }

    if ((event->m_type & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_GUILD_EVENT) && (event->m_flags & CALENDAR_DAY_EVENT_FLAGS::CALENDAR_DAY_FLAG_GUILD_INVITE)) {
        return;
    }

    if (status != CALENDAR_STATUS::CALENDAR_STATUS_ACCEPTED && status != CALENDAR_STATUS::CALENDAR_STATUS_DECLINED && status != CALENDAR_STATUS::CALENDAR_STATUS_TENTATIVE) {
        return;
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_CALENDAR_EVENT_RSVP));
    msg.Put(event->m_eventID);
    msg.Put(event->m_inviteID);
    msg.Put(status);
    msg.Finalize();
    ClientServices::Send2(&msg);
    CGCalendar::m_actionPending = 1;
    FrameScript_SignalEvent(SCRIPT_EVENT_CALENDAR_ACTION_PENDING, "%b", 1);
}

// VERIFY: 148806d4 manual
// OFFSET: 0x005BBB40
void CGCalendar::GetCalendar() {
    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_CALENDAR_GET_CALENDAR));
    msg.Finalize();
    ClientServices::Send2(&msg);
    CGCalendar::m_openedCalendar = 1;
}

// VERIFY: 18bd4700 manual
// OFFSET: 0x005BBC20
void CGCalendar::ProcessInviteNotes(CDataStore* msg, uint8_t* clearPending) {
    if (!ClntObjMgrGetActivePlayerObj()) {
        msg->m_read = msg->m_size;
        return;
    }

    SmartGUID guid;
    *msg >> guid;
    uint64_t eventID;
    msg->Get(eventID);
    char notes[128];
    msg->GetString(notes, STORM_MAX_STR);
    uint8_t clear;
    msg->Get(clear);

    if (!clear) {
        *clearPending = 0;
    }

    if (CGCalendar::m_curEvent && eventID == CGCalendar::m_curEvent->m_eventID) {
        CGCalendar::m_curEvent->UpdateInviteNotes(guid, notes);
    }
}

// VERIFY: 6d3709b0 manual
// OFFSET: 0x005BBCD0
void CGCalendar::ProcessInviteNotesAlert(CDataStore* msg) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        msg->m_read = msg->m_size;
        return;
    }

    uint64_t eventID;
    msg->Get(eventID);
    char notes[128];
    msg->GetString(notes, STORM_MAX_STR);

    if (CGCalendar::m_curEvent && eventID == CGCalendar::m_curEvent->m_eventID) {
        CGCalendar::m_curEvent->UpdateInviteNotes(player->m_obj->m_guid, notes);
    }
}

// VERIFY: eae011c1 auto
// OFFSET: 0x005BBD60
void CGCalendar::AddEvent() {
    if (CGCalendar::m_actionPending) {
        return;
    }

    if (!CGCalendar::m_curEvent) {
        CGCalendar::CalendarError("CALENDAR_ERROR_INTERNAL", 0);
        return;
    }

    uint32_t now;

    if ((unk_BD09AC && unk_BD09AC->m_intValue) || (now = OsGetAsyncTimeMs(), !CGCalendar::m_lastEventTime) || now - CGCalendar::m_lastEventTime >= 5000) {
        if (CGCalendar::ValidateCreateDate(&CGCalendar::m_curEvent->m_date) && CGCalendar::m_curEvent->AddEvent()) {
            CGCalendar::m_lastEventTime = OsGetAsyncTimeMs();
            CGCalendar::SetActionPending(1);
        }
    } else {
        CGCalendar::CalendarError("CALENDAR_ERROR_EVENT_THROTTLED", 0);
    }
}

// VERIFY: e5b81e7f manual
// OFFSET: 0x005BBE50
void CGCalendar::CreatePlayerEvent() {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return;
    }

    if (CGCalendar::m_curEvent) {
        delete CGCalendar::m_curEvent;
    }

    void* mem = SMemAlloc(sizeof(CGCalendarEvent), __FILE__, __LINE__, 0);
    CGCalendar::m_curEvent = mem ? new (mem) CGCalendarEvent(player->m_obj->m_guid, player->m_unit->unitFieldLevel, 0) : nullptr;
    CGCalendar::m_selectedEvent.m_eventID = 0;
    CGCalendar::m_selectedEvent.m_startTime = 0;
    CGCalendar::m_selectedEvent.m_endTime = 0;
    CGCalendar::m_selectedEvent.m_holidayID = 0;
    CGCalendar::m_selectedEvent.m_eventType = 0;

    if (CGCalendar::m_curEvent) {
        FrameScript_SignalEvent(SCRIPT_EVENT_CALENDAR_UPDATE_INVITE_LIST, "%b", 1);
    }
}

// VERIFY: 4fb18508 manual
// OFFSET: 0x005BBF20
void CGCalendar::CreateGuildAnnouncement() {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return;
    }

    if (!player->m_player->playerGuildid) {
        CGCalendar::CalendarError("ERR_GUILD_PLAYER_NOT_IN_GUILD", 0);
        return;
    }

    if (CGCalendar::m_curEvent) {
        delete CGCalendar::m_curEvent;
    }

    void* mem = SMemAlloc(sizeof(CGCalendarEvent), __FILE__, __LINE__, 0);
    CGCalendar::m_curEvent = mem ? new (mem) CGCalendarEvent(WOWGUID(), 0, 1) : nullptr;
    CGCalendar::m_selectedEvent.m_eventID = 0;
    CGCalendar::m_selectedEvent.m_startTime = 0;
    CGCalendar::m_selectedEvent.m_endTime = 0;
    CGCalendar::m_selectedEvent.m_holidayID = 0;
    CGCalendar::m_selectedEvent.m_eventType = 0;
}

// VERIFY: 8c223278 manual
// OFFSET: 0x005BC030
void CGCalendar::CreateGuildEvent() {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return;
    }

    if (!player->m_player->playerGuildid) {
        CGCalendar::CalendarError("ERR_GUILD_PLAYER_NOT_IN_GUILD", 0);
        return;
    }

    if (CGCalendar::m_curEvent) {
        delete CGCalendar::m_curEvent;
    }

    void* mem = SMemAlloc(sizeof(CGCalendarEvent), __FILE__, __LINE__, 0);
    CGCalendar::m_curEvent = mem ? new (mem) CGCalendarEvent(player->m_obj->m_guid, player->m_unit->unitFieldLevel, 2) : nullptr;
    CGCalendar::m_selectedEvent.m_eventID = 0;
    CGCalendar::m_selectedEvent.m_startTime = 0;
    CGCalendar::m_selectedEvent.m_endTime = 0;
    CGCalendar::m_selectedEvent.m_holidayID = 0;
    CGCalendar::m_selectedEvent.m_eventType = 0;
}

// VERIFY: f0dee297 manual
// OFFSET: 0x005BC160
void CGCalendar::GuildFilter(uint32_t minLevel, uint32_t maxLevel, uint32_t minRank) {
    if (CGCalendar::m_actionPending) {
        return;
    }

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return;
    }

    if (!player->m_player->playerGuildid) {
        CGCalendar::CalendarError("ERR_GUILD_PLAYER_NOT_IN_GUILD", 0);
        return;
    }

    if (!CGCalendar::m_curEvent || !CGCalendar::m_curEvent->m_new || (CGCalendar::m_curEvent->m_flags & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_GUILD_MASK)) {
        return;
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_CALENDAR_GUILD_FILTER));
    msg.Put(minLevel);
    msg.Put(maxLevel);
    msg.Put(minRank);
    msg.Finalize();
    ClientServices::Send2(&msg);
    CGCalendar::SetActionPending(1);
}

// VERIFY: bb90e389 manual
// OFFSET: 0x005BC240
void CGCalendar::ArenaTeam(uint32_t index) {
    if (CGCalendar::m_actionPending) {
        return;
    }

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player || index >= MAX_ARENA_TEAMS) {
        return;
    }

    uint32_t* info = &player->m_player->m_playerFieldArenaTeamInfo11[index * NUM_ARENA_TEAM_INFO_FIELDS];

    if (!info || !*info || !CGCalendar::m_curEvent || !CGCalendar::m_curEvent->m_new || (CGCalendar::m_curEvent->m_flags & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_GUILD_MASK)) {
        return;
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_CALENDAR_ARENA_TEAM));
    msg.Put(*info);
    msg.Finalize();
    ClientServices::Send2(&msg);
    CGCalendar::SetActionPending(1);
}

// VERIFY: acb138ea auto
// OFFSET: 0x005BC310
void CGCalendar::UpdateEvent() {
    if (CGCalendar::m_actionPending || !CGCalendar::m_curEvent || CGCalendar::m_curEvent->m_new) {
        return;
    }

    if (!CGCalendar::CanEditCurrentEvent()) {
        CGCalendar::CalendarError("CALENDAR_ERROR_PERMISSIONS", 0);
        return;
    }

    if (CGCalendar::m_curEvent->Update()) {
        CGCalendar::SetActionPending(1);
    }
}

// VERIFY: 0cd94ee0 auto
// OFFSET: 0x005BC360
void CGCalendar::Invite(const char* name) {
    if (CGCalendar::m_actionPending || !CGCalendar::m_curEvent || !CGCalendar::m_curEvent->IsModerator()) {
        return;
    }

    uint32_t now;

    if ((unk_BD09AC && unk_BD09AC->m_intValue) || (now = OsGetAsyncTimeMs(), !CGCalendar::m_lastInviteTime) || now - CGCalendar::m_lastInviteTime >= 2000) {
        if (CGCalendar::m_curEvent->Invite(name)) {
            CGCalendar::m_lastInviteTime = OsGetAsyncTimeMs();
            CGCalendar::SetActionPending(1);
        }
    } else {
        CGCalendar::CalendarError("CALENDAR_ERROR_INVITE_THROTTLED", 0);
    }
}

// VERIFY: 535dc77b manual
// OFFSET: 0x005BC3E0
void CGCalendar::InviteRSVP(uint32_t status) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player || CGCalendar::m_actionPending || !CGCalendar::m_curEvent) {
        return;
    }

    bool sent;

    if ((CGCalendar::m_curEvent->m_flags & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_GUILD_EVENT) && CGCalendar::m_curEvent->m_guildID == player->m_player->playerGuildid) {
        if (status != CALENDAR_STATUS::CALENDAR_STATUS_TENTATIVE) {
            return;
        }

        sent = CGCalendar::m_curEvent->SignUp(1);
    } else {
        sent = CGCalendar::m_curEvent->InviteRSVP(status);
    }

    if (sent) {
        CGCalendar::SetActionPending(1);
    }
}

// VERIFY: 22c17537 manual
// OFFSET: 0x005BC460
void CGCalendar::EventSignUp() {
    if (CGCalendar::m_actionPending || !CGCalendar::m_curEvent || !(CGCalendar::m_curEvent->m_flags & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_GUILD_EVENT)) {
        return;
    }

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if ((!player || !CGCalendar::GetCurrentEventInvite(player->m_obj->m_guid)) && CGCalendar::m_curEvent->SignUp(0)) {
        CGCalendar::SetActionPending(1);
    }
}

// VERIFY: be3b8c9d manual
// OFFSET: 0x005BC4D0
void CGCalendar::ContextMenuInviteRemove(CalendarDayEvent* event) {
    if (!event || CGCalendar::m_actionPending) {
        return;
    }

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return;
    }

    SmartGUID guid;
    guid.m_guid = player->m_obj->m_guid.m_guid;
    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_CALENDAR_EVENT_REMOVE_INVITE));
    msg << guid;
    msg.Put(event->m_inviteID);
    msg.Put(static_cast<uint64_t>(0));
    msg.Put(event->m_eventID);
    msg.Finalize();
    ClientServices::Send2(&msg);
    CGCalendar::m_actionPending = 1;
    FrameScript_SignalEvent(SCRIPT_EVENT_CALENDAR_ACTION_PENDING, "%b", 1);
}

// VERIFY: 3bea9afb manual
// OFFSET: 0x005BC5E0
void CGCalendar::ContextMenuEventSignUp(CalendarDayEvent* event, uint8_t tentative) {
    if (!event || CGCalendar::m_actionPending || ((event->m_type & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_GUILD_EVENT) && event->m_inviteStatus != CALENDAR_STATUS::CALENDAR_STATUS_NOT_SIGNEDUP)) {
        return;
    }

    if (!ClntObjMgrGetActivePlayerObj()) {
        return;
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_CALENDAR_EVENT_SIGN_UP));
    msg.Put(event->m_eventID);
    msg.Put(tentative);
    msg.Finalize();
    ClientServices::Send2(&msg);
    CGCalendar::m_actionPending = 1;
    FrameScript_SignalEvent(SCRIPT_EVENT_CALENDAR_ACTION_PENDING, "%b", 1);
}

// VERIFY: 4ead8e12 manual
// OFFSET: 0x005BC6D0
void CGCalendar::ContextMenuEventRemove(CalendarDayEvent* event) {
    if (!event || CGCalendar::m_actionPending) {
        return;
    }

    if (!ClntObjMgrGetActivePlayerObj()) {
        return;
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_CALENDAR_REMOVE_EVENT));
    msg.Put(event->m_eventID);
    msg.Put(event->m_inviteID);
    msg.Put(event->m_type);
    msg.Finalize();
    ClientServices::Send2(&msg);
    CGCalendar::m_actionPending = 1;
    FrameScript_SignalEvent(SCRIPT_EVENT_CALENDAR_ACTION_PENDING, "%b", 1);
}

// VERIFY: aab52edd auto
// OFFSET: 0x005BC7C0
void CGCalendar::ContextMenuEventCopy(CalendarDayEvent* event) {
    if (!event) {
        return;
    }

    bool allowed = (event->m_type & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_GUILD_MASK) ? CGGuildInfo::CanEditGuildEvent() : (event->m_flags & (CALENDAR_DAY_EVENT_FLAGS::CALENDAR_DAY_FLAG_MODERATOR | CALENDAR_DAY_EVENT_FLAGS::CALENDAR_DAY_FLAG_CREATOR)) != 0;

    if (!allowed) {
        memset(&s_eventClipboard, 0, sizeof(s_eventClipboard));
        CGCalendar::CalendarError("CALENDAR_ERROR_PERMISSIONS", 0);
        return;
    }

    s_eventClipboard = *event;
}

// VERIFY: 5a5ef0de auto
// OFFSET: 0x005BC870
void CGCalendar::ContextMenuEventPaste(int32_t offset, uint32_t day) {
    if (CGCalendar::m_actionPending || !s_eventClipboard.m_eventID) {
        return;
    }

    int32_t month = 0;
    int32_t year = 0;
    int32_t days = 0;
    uint32_t now;

    if ((unk_BD09AC && unk_BD09AC->m_intValue) || (now = OsGetAsyncTimeMs(), !CGCalendar::m_lastEventTime) || now - CGCalendar::m_lastEventTime >= 5000) {
        int32_t weekDay;
        CGCalendar::GetMonth(offset, &month, &year, &days, &weekDay);

        if (day >= static_cast<uint32_t>(days)) {
            return;
        }

        WowTime date;
        WowTime::WowDecodeTime(s_eventClipboard.m_startTime, &date);
        date.m_tzHours = 0;
        date.m_month = month;
        date.m_monthDay = day;
        date.m_year = year;
        date.AddDays(0, false);

        if (!CGCalendar::ValidateCreateDate(&date)) {
            return;
        }

        uint32_t time;
        WowTime::WowEncodeTime(time, &date);
        CDataStore msg;
        msg.Put(static_cast<uint32_t>(CMSG_CALENDAR_COPY_EVENT));
        msg.Put(s_eventClipboard.m_eventID);
        msg.Put(s_eventClipboard.m_inviteID);
        msg.Put(time);
        msg.Finalize();
        ClientServices::Send2(&msg);
        CGCalendar::m_lastEventTime = OsGetAsyncTimeMs();
        CGCalendar::SetActionPending(1);
    } else {
        CGCalendar::CalendarError("CALENDAR_ERROR_EVENT_THROTTLED", 0);
    }
}

// VERIFY: 38ca5713 manual
// OFFSET: 0x005BC9D0
bool CGCalendar::CanComplainAboutEvent(CalendarDayEvent* event) {
    if (!event) {
        return false;
    }

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    return player && CGChat::m_complaintsSystemStatus && !(event->m_type & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_COMPLAINT_RESTRICTED_MASK) && event->m_creatorGUID != player->m_obj->m_guid && !FriendList::s_friendList->IsFriend(event->m_creatorGUID);
}

// VERIFY: 9cab6517 manual
// OFFSET: 0x005BCA50
void CGCalendar::Complain(CalendarDayEvent* event) {
    if (CGCalendar::m_actionPending || !CGCalendar::CanComplainAboutEvent(event)) {
        return;
    }

    {
        CDataStore msg;

        if (FriendList::s_friendList->IsComplained(event->m_creatorGUID)) {
            CGCalendar::CalendarError("COMPLAINT_ADDED", 0);
            SmartGUID guid;
            guid.m_guid = ClntObjMgrGetActivePlayerObj()->m_obj->m_guid.m_guid;
            msg.Put(static_cast<uint32_t>(CMSG_CALENDAR_EVENT_REMOVE_INVITE));
            msg << guid;
            msg.Put(event->m_inviteID);
            msg.Put(static_cast<uint64_t>(0));
            msg.Put(event->m_eventID);
        } else {
            FriendList::s_friendList->AddComplained(event->m_creatorGUID);
            msg.Put(static_cast<uint32_t>(CMSG_CALENDAR_COMPLAIN));
            msg.Put(event->m_creatorGUID.m_guid);
            msg.Put(event->m_eventID);
            msg.Put(event->m_inviteID);
        }

        msg.Finalize();
        ClientServices::Send2(&msg);
    }

    CGCalendar::m_actionPending = 1;
    FrameScript_SignalEvent(SCRIPT_EVENT_CALENDAR_ACTION_PENDING, "%b", 1);
}

// VERIFY: 46672b96 manual
// OFFSET: 0x005BD850
bool CGCalendar::HasPendingInvite(uint64_t eventID) {
    for (CalendarPendingInvite* invite = s_pendingInvites.Head(); invite; invite = s_pendingInvites.Next(invite)) {
        if (invite->m_eventID == eventID) {
            return true;
        }
    }

    return false;
}

// VERIFY: 5f0f7f59 manual
// OFFSET: 0x005BDDE0
CALENDAREVENTHASH::~CALENDAREVENTHASH() {
    uint32_t count = this->m_events.Count();

    for (uint32_t i = 0; i < count; i++) {
        delete this->m_events.m_data[i];
    }
}

// VERIFY: ec6c6961 manual
// OFFSET: 0x005BDE60
void CGCalendar::InvalidatePlayer(WOWGUID guid) {
    if (!ClntObjMgrGetActivePlayerObj()) {
        return;
    }

    for (CALENDAREVENTHASH* entry = s_eventTables.m_tables[CALENDAR_EVENT_TABLE_PLAYER].m_fulllist.Head(); entry; entry = s_eventTables.m_tables[CALENDAR_EVENT_TABLE_PLAYER].Next(entry)) {
        for (uint32_t i = 0; i < entry->m_events.Count(); i++) {
            if (entry->m_events.m_data[i]->m_creatorGUID == guid) {
                CGCalendar::GetCalendar();
                return;
            }
        }
    }
}

// VERIFY: eded04a1 manual
// OFFSET: 0x005BE590
void CGCalendar::AddPendingInvite(CalendarDayEvent* event) {
    CalendarPendingInvite* invite = s_pendingInvites.NewNode(TSLIST_LINK_BEFORE, 0, 0);

    if (!invite) {
        return;
    }

    event->m_flags |= CALENDAR_DAY_EVENT_FLAGS::CALENDAR_DAY_FLAG_PENDING_INVITE;
    invite->m_eventID = event->m_eventID;
    invite->m_inviteID = event->m_inviteID;
    invite->m_inviterGuid = event->m_creatorGUID;
    FrameScript_SignalEvent(SCRIPT_EVENT_CALENDAR_UPDATE_PENDING_INVITES, nullptr);
}

// VERIFY: 2878db21 manual
// OFFSET: 0x005BE950
bool CalendarEventTables::Delete(int32_t table, uint32_t date, uint64_t eventID) {
    CALENDAREVENTHASH* entry = this->m_tables[table].Ptr(date, HASHKEY_NONE());

    if (!entry) {
        return false;
    }

    uint32_t count = entry->m_events.Count();

    if (!count) {
        return false;
    }

    uint32_t index = 0;

    while (entry->m_events.m_data[index]->m_eventID != eventID) {
        if (++index >= count) {
            return false;
        }
    }

    delete entry->m_events.m_data[index];

    for (uint32_t i = index; i < count - 1; i++) {
        entry->m_events.m_data[i] = entry->m_events.m_data[i + 1];
    }

    entry->m_events.SetCount(count - 1);
    return true;
}

// VERIFY: 7034ef82 manual
// OFFSET: 0x005BEA50
CalendarDayEvent* CalendarEventTables::GetEvent(int32_t table, uint32_t date, uint64_t eventID) {
    CALENDAREVENTHASH* entry = this->m_tables[table].Ptr(date, HASHKEY_NONE());

    if (!entry) {
        return nullptr;
    }

    for (uint32_t i = 0; i < entry->m_events.Count(); i++) {
        if (entry->m_events.m_data[i]->m_eventID == eventID) {
            return entry->m_events.m_data[i];
        }
    }

    return nullptr;
}

// VERIFY: c611b0b3 manual
// OFFSET: 0x005BECD0
bool CGCalendar::DeletePendingInvite(uint64_t eventID) {
    for (CalendarPendingInvite* invite = s_pendingInvites.Head(); invite; invite = s_pendingInvites.Next(invite)) {
        if (invite->m_eventID == eventID) {
            s_pendingInvites.DeleteNode(invite);
            return true;
        }
    }

    return false;
}

// VERIFY: daa3164f manual
// OFFSET: 0x005BED20
void CGCalendar::ProcessGetEvent(CDataStore* msg) {
    if (!ClntObjMgrGetActivePlayerObj()) {
        return;
    }

    if (CGCalendar::m_curEvent) {
        delete CGCalendar::m_curEvent;
    }

    void* mem = SMemAlloc(sizeof(CGCalendarEvent), __FILE__, __LINE__, 0);
    CGCalendar::m_curEvent = mem ? new (mem) CGCalendarEvent() : nullptr;

    if (!CGCalendar::m_curEvent) {
        return;
    }

    uint8_t sendType; // Packet values1/2 mean new/copy; deferred invite-signal IDs are2/3.
    msg->Get(sendType);
    int32_t status = -1;

    if (!CGCalendar::m_curEvent->ProcessGetEvent(msg, &status)) {
        return;
    }

    uint64_t eventID = CGCalendar::m_curEvent->m_eventID;

    if (!status && CGCalendar::m_curEvent->m_date > g_clientGameTime && !CGCalendar::HasPendingInvite(eventID)) {
        CalendarPendingInvite* invite = s_pendingInvites.NewNode(TSLIST_LINK_BEFORE, 0, 0);

        if (invite) {
            invite->m_eventID = eventID;
            CalendarDayEvent* event = s_eventTables.GetEvent((CGCalendar::m_curEvent->m_flags & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_GUILD_MASK) != 0, EncodeDate(CGCalendar::m_curEvent->m_date.m_month, CGCalendar::m_curEvent->m_date.m_monthDay, CGCalendar::m_curEvent->m_date.m_year), eventID);

            if (event) {
                event->m_flags |= CALENDAR_DAY_EVENT_FLAGS::CALENDAR_DAY_FLAG_PENDING_INVITE;
                invite->m_inviterGuid = event->m_creatorGUID;
            }

            FrameScript_SignalEvent(SCRIPT_EVENT_CALENDAR_UPDATE_PENDING_INVITES, nullptr);
        }
    }

    if (sendType == 1 || sendType == 2) {
        if (CGCalendar::m_curEvent->m_pendingNames) {
            CGCalendar::m_curEvent->SetSignalType(sendType == 1 ? CGCalendarEvent::INVITE_SIGNAL_TYPE::INVITE_SIGNAL_NEW_EVENT : CGCalendarEvent::INVITE_SIGNAL_TYPE::INVITE_SIGNAL_NEW_EVENT_COPY);
        } else {
            FrameScript_SignalEvent(SCRIPT_EVENT_CALENDAR_NEW_EVENT, "%b", sendType == 2);
        }

        return;
    }

    CGCalendar::m_selectedEvent.m_startTime = 0;
    CGCalendar::m_selectedEvent.m_endTime = 0;
    CGCalendar::m_selectedEvent.m_holidayID = 0;
    CGCalendar::m_selectedEvent.m_eventType = 0;
    CGCalendar::m_selectedEvent.m_eventID = eventID;
    WowTime::WowEncodeTime(CGCalendar::m_selectedEvent.m_startTime, &CGCalendar::m_curEvent->m_date);

    if (CGCalendar::m_curEvent->m_pendingNames) {
        CGCalendar::m_curEvent->SetSignalType(CGCalendarEvent::INVITE_SIGNAL_TYPE::INVITE_SIGNAL_OPEN_EVENT);
    } else {
        FrameScript_SignalEvent(SCRIPT_EVENT_CALENDAR_OPEN_EVENT, "%s", CGCalendar::GetCalendarTypeString(CGCalendar::m_curEvent->m_flags));
    }
}

// VERIFY: aa310072 manual
// OFFSET: 0x005BF030
void CGCalendar::ProcessInvite(CDataStore* msg, uint8_t* clearPending) {
    uint32_t responseTime = 0;
    SmartGUID guid;
    *msg >> guid;
    uint64_t eventID;
    msg->Get(eventID);
    uint64_t inviteID;
    msg->Get(inviteID);
    uint8_t level;
    msg->Get(level);
    uint8_t status;
    msg->Get(status);
    uint8_t inviteType;
    msg->Get(inviteType);

    if (inviteType == 1) {
        msg->Get(responseTime);
    }

    uint8_t clear;
    msg->Get(clear);

    if (!clear) {
        *clearPending = 0;
    }

    if (inviteType == 1) {
        if (CGCalendar::m_curEvent && eventID == CGCalendar::m_curEvent->m_eventID) {
            CalendarDayEvent* event = s_eventTables.GetEvent((CGCalendar::m_curEvent->m_flags & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_GUILD_MASK) != 0, EncodeDate(CGCalendar::m_curEvent->m_date.m_month, CGCalendar::m_curEvent->m_date.m_monthDay, CGCalendar::m_curEvent->m_date.m_year), eventID);

            if (event) {
                event->m_inviteID = inviteID;
                event->m_inviteStatus = status;
                FrameScript_SignalEvent(SCRIPT_EVENT_CALENDAR_UPDATE_EVENT_LIST, nullptr);
            }
        } else {
            for (CALENDAREVENTHASH* entry = s_eventTables.m_tables[CALENDAR_EVENT_TABLE_GUILD].m_fulllist.Head(); entry; entry = s_eventTables.m_tables[CALENDAR_EVENT_TABLE_GUILD].Next(entry)) {
                for (uint32_t i = 0; i < entry->m_events.Count(); i++) {
                    if (entry->m_events.m_data[i]->m_eventID == eventID) {
                        entry->m_events.m_data[i]->m_inviteID = inviteID;
                        entry->m_events.m_data[i]->m_inviteStatus = status;
                        FrameScript_SignalEvent(SCRIPT_EVENT_CALENDAR_UPDATE_EVENT_LIST, nullptr);
                        return;
                    }
                }
            }
        }
    }

    if (CGCalendar::m_curEvent && eventID == CGCalendar::m_curEvent->m_eventID) {
        CGCalendar::m_curEvent->AddInvite(inviteID, guid, level, status, inviteType, responseTime);
    }
}

// VERIFY: fd09c36e manual
// OFFSET: 0x005BF250
void CGCalendar::ProcessInviteRemoved(CDataStore* msg, uint8_t* clearPending) {
    SmartGUID guid;
    *msg >> guid;
    uint64_t eventID;
    msg->Get(eventID);
    uint32_t flags;
    msg->Get(flags);
    uint8_t clear;
    msg->Get(clear);

    if (!clear) {
        *clearPending = 0;
    }

    if (flags & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_GUILD_EVENT) {
        if (CGCalendar::m_curEvent && eventID == CGCalendar::m_curEvent->m_eventID) {
            CalendarDayEvent* event = s_eventTables.GetEvent((CGCalendar::m_curEvent->m_flags & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_GUILD_MASK) != 0, EncodeDate(CGCalendar::m_curEvent->m_date.m_month, CGCalendar::m_curEvent->m_date.m_monthDay, CGCalendar::m_curEvent->m_date.m_year), eventID);

            if (event) {
                event->m_inviteID = 0;
                event->m_inviteStatus = CALENDAR_STATUS::CALENDAR_STATUS_NOT_SIGNEDUP;
                FrameScript_SignalEvent(SCRIPT_EVENT_CALENDAR_UPDATE_EVENT_LIST, nullptr);
            }
        } else {
            for (CALENDAREVENTHASH* entry = s_eventTables.m_tables[CALENDAR_EVENT_TABLE_GUILD].m_fulllist.Head(); entry; entry = s_eventTables.m_tables[CALENDAR_EVENT_TABLE_GUILD].Next(entry)) {
                for (uint32_t i = 0; i < entry->m_events.Count(); i++) {
                    if (entry->m_events.m_data[i]->m_eventID == eventID) {
                        entry->m_events.m_data[i]->m_inviteID = 0;
                        entry->m_events.m_data[i]->m_inviteStatus = CALENDAR_STATUS::CALENDAR_STATUS_NOT_SIGNEDUP;
                        FrameScript_SignalEvent(SCRIPT_EVENT_CALENDAR_UPDATE_EVENT_LIST, nullptr);
                        return;
                    }
                }
            }
        }
    }

    if (CGCalendar::m_curEvent && CGCalendar::m_curEvent->m_eventID == eventID) {
        CGCalendar::m_curEvent->InviteRemoved(guid);
        FrameScript_SignalEvent(SCRIPT_EVENT_CALENDAR_UPDATE_INVITE_LIST, nullptr);
    }
}

// VERIFY: d7b01422 manual
// OFFSET: 0x005BF420
void CGCalendar::ProcessInviteStatus(CDataStore* msg, uint8_t* clearPending) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        msg->m_read = msg->m_size;
        return;
    }

    SmartGUID guid;
    *msg >> guid;
    uint64_t eventID;
    msg->Get(eventID);
    uint32_t date;
    msg->Get(date);
    uint32_t flags;
    msg->Get(flags);
    uint8_t status;
    msg->Get(status);
    uint8_t clear;
    msg->Get(clear);
    uint32_t responseTime;
    msg->Get(responseTime);

    if (!clear) {
        *clearPending = 0;
    }

    CalendarDayEvent* event = s_eventTables.GetEvent((flags & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_GUILD_MASK) != 0, CGCalendar::GetDateKey(date), eventID);

    if (!event) {
        return;
    }

    if (guid == player->m_obj->m_guid) {
        event->m_inviteStatus = status;

        if (status) {
            if (CGCalendar::DeletePendingInvite(eventID)) {
                event->m_flags &= ~CALENDAR_DAY_EVENT_FLAGS::CALENDAR_DAY_FLAG_PENDING_INVITE;
                FrameScript_SignalEvent(SCRIPT_EVENT_CALENDAR_UPDATE_PENDING_INVITES, nullptr);
            }
        } else {
            CGCalendar::AddPendingInvite(event);
        }

        FrameScript_SignalEvent(SCRIPT_EVENT_CALENDAR_UPDATE_EVENT_LIST, nullptr);
    }

    if (CGCalendar::m_curEvent && eventID == CGCalendar::m_curEvent->m_eventID) {
        CGCalendar::m_curEvent->UpdateInviteStatus(guid, status, responseTime);
    }
}

// VERIFY: dd6e1abd manual
// OFFSET: 0x005BF590
void CGCalendar::ProcessInviteStatusAlert(CDataStore* msg) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        msg->m_read = msg->m_size;
        return;
    }

    uint64_t eventID;
    msg->Get(eventID);
    uint32_t date;
    msg->Get(date);
    uint32_t flags;
    msg->Get(flags);
    uint8_t status;
    msg->Get(status);

    CalendarDayEvent* event = s_eventTables.GetEvent((flags & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_GUILD_MASK) != 0, CGCalendar::GetDateKey(date), eventID);

    if (!event) {
        if (!CGCalendar::m_calendarReceived) {
            CGCalendar::QueryPendingInvites();
        }

        return;
    }

    event->m_inviteStatus = status;

    if (!(event->m_type & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_INVITES_LOCKED)) {
        if (status) {
            if (CGCalendar::DeletePendingInvite(eventID)) {
                event->m_flags &= ~CALENDAR_DAY_EVENT_FLAGS::CALENDAR_DAY_FLAG_PENDING_INVITE;
                FrameScript_SignalEvent(SCRIPT_EVENT_CALENDAR_UPDATE_PENDING_INVITES, nullptr);
            }
        } else if (s_pendingInvites.NewNode(TSLIST_LINK_BEFORE, 0, 0)) {
            CGCalendar::AddPendingInvite(event);
        }
    }

    if (CGCalendar::m_curEvent && CGCalendar::m_curEvent->m_eventID == eventID) {
        CGCalendar::m_curEvent->UpdateInviteStatus(player->m_obj->m_guid, status, 0);
    }

    FrameScript_SignalEvent(SCRIPT_EVENT_CALENDAR_UPDATE_EVENT_LIST, nullptr);
}

// VERIFY: 10b40153 manual
// OFFSET: 0x005BF6F0
void CGCalendar::SetInviteFlag(uint64_t eventID, uint32_t flag, bool set) {
    CalendarDayEvent* event = nullptr;

    if (CGCalendar::m_curEvent && eventID == CGCalendar::m_curEvent->m_eventID) {
        uint32_t flags = CGCalendar::m_curEvent->m_flags;
        WowTime date;
        date.m_month = CGCalendar::m_curEvent->m_date.m_month;
        date.m_monthDay = CGCalendar::m_curEvent->m_date.m_monthDay;
        date.m_year = CGCalendar::m_curEvent->m_date.m_year;
        uint32_t key;
        WowTime::WowEncodeTime(key, &date);
        event = s_eventTables.GetEvent((flags & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_GUILD_MASK) != 0, key, eventID);
    } else {
        for (CALENDAREVENTHASH* entry = s_eventTables.m_tables[CALENDAR_EVENT_TABLE_PLAYER].m_fulllist.Head(); entry && !event; entry = s_eventTables.m_tables[CALENDAR_EVENT_TABLE_PLAYER].Next(entry)) {
            for (uint32_t i = 0; i < entry->m_events.Count(); i++) {
                if (entry->m_events.m_data[i]->m_eventID == eventID) {
                    event = entry->m_events.m_data[i];
                    break;
                }
            }
        }
    }

    if (!event) {
        return;
    }

    if (set) {
        event->m_flags |= flag;
    } else {
        event->m_flags &= ~flag;
    }
}

// VERIFY: f9d8441a auto
// OFFSET: 0x005BFA90
DYNAMICHOLIDAYHASH* CalendarGetHolidayInfo(int32_t holidayId) {
    return s_dynamicHolidays.Ptr(holidayId, HASHKEY_NONE());
}

// VERIFY: ebd51fc1 manual
// OFFSET: 0x005C07E0
void CGCalendar::ProcessLockoutRemoved(CDataStore* msg) {
    int32_t mapID = -1;
    int32_t difficulty = 0;
    int32_t resetTime = 0;
    uint64_t instanceID = 0;
    msg->Get(reinterpret_cast<uint32_t&>(mapID));

    if (mapID < 0) {
        for (CALENDAREVENTHASH* entry = s_eventTables.m_tables[CALENDAR_EVENT_TABLE_RAID_LOCKOUT].m_fulllist.Head(); entry; entry = s_eventTables.m_tables[CALENDAR_EVENT_TABLE_RAID_LOCKOUT].Next(entry)) {
            uint32_t count = entry->m_events.Count();

            if (!count) {
                continue;
            }

            CalendarDayEvent** keep = static_cast<CalendarDayEvent**>(alloca(count * sizeof(CalendarDayEvent*)));
            uint32_t kept = 0;

            for (uint32_t i = 0; i < count; i++) {
                CalendarDayEvent* event = entry->m_events.m_data[i];

                if (event->m_type & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_RAID_LOCKOUT) {
                    delete event;
                } else {
                    keep[kept++] = event;
                }
            }

            if (kept < count) {
                for (uint32_t i = 0; i < kept; i++) {
                    entry->m_events.m_data[i] = keep[i];
                }

                entry->m_events.SetCount(kept);
            }
        }
    } else {
        msg->Get(reinterpret_cast<uint32_t&>(difficulty));
        msg->Get(reinterpret_cast<uint32_t&>(resetTime));
        msg->Get(instanceID);
        WowTime reset = g_clientGameTime;
        reset.m_tzHours = g_clientGameTime.m_tzHours;
        reset.AddMinutes(resetTime / 60);
        WowTime key;
        key.m_month = reset.m_month;
        key.m_monthDay = reset.m_monthDay;
        key.m_year = reset.m_year;
        uint32_t hash;
        WowTime::WowEncodeTime(hash, &key);
        CALENDAREVENTHASH* entry = s_eventTables.m_tables[CALENDAR_EVENT_TABLE_RAID_LOCKOUT].Ptr(hash, HASHKEY_NONE());

        if (entry) {
            uint32_t count = entry->m_events.Count();

            if (count) {
                CalendarDayEvent** keep = static_cast<CalendarDayEvent**>(alloca(count * sizeof(CalendarDayEvent*)));
                uint32_t kept = 0;

                for (uint32_t i = 0; i < count; i++) {
                    CalendarDayEvent* event = entry->m_events.m_data[i];

                    if ((event->m_type & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_RAID_LOCKOUT) && event->m_holidayID == static_cast<uint32_t>(mapID) && (difficulty == -1 || event->m_endTime == static_cast<uint32_t>(difficulty)) && (instanceID == ~0ull || event->m_eventID == instanceID)) {
                        delete event;
                    } else {
                        keep[kept++] = event;
                    }
                }

                if (kept < count) {
                    for (uint32_t i = 0; i < kept; i++) {
                        entry->m_events.m_data[i] = keep[i];
                    }

                    entry->m_events.SetCount(kept);
                }
            }
        }
    }

    CGCalendar::UpdateDisplayList(true);
}

// VERIFY: 5cf06944 manual
// OFFSET: 0x005C0AE0
void CGCalendar::ProcessInviteRemovedAlert(CDataStore* msg) {
    uint64_t eventID;
    msg->Get(eventID);
    uint32_t date;
    msg->Get(date);
    uint32_t flags;
    msg->Get(flags);
    uint8_t status;
    msg->Get(status);

    bool remove = true;
    uint32_t key = CGCalendar::GetDateKey(date);
    CalendarDayEvent* event = s_eventTables.GetEvent((flags & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_GUILD_MASK) != 0, key, eventID);

    if (event && (event->m_type & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_GUILD_EVENT) && (event->m_flags & CALENDAR_DAY_EVENT_FLAGS::CALENDAR_DAY_FLAG_GUILD_INVITE)) {
        event->m_inviteStatus = CALENDAR_STATUS::CALENDAR_STATUS_NOT_SIGNEDUP;

        if (CGCalendar::m_curEvent && CGCalendar::m_curEvent->m_eventID == eventID) {
            CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

            if (player) {
                CGCalendar::m_curEvent->InviteRemoved(player->m_obj->m_guid);
                FrameScript_SignalEvent(SCRIPT_EVENT_CALENDAR_UPDATE_INVITE_LIST, nullptr);
            }
        }

        FrameScript_SignalEvent(SCRIPT_EVENT_CALENDAR_UPDATE_EVENT_LIST, nullptr);
        remove = false;
    } else {
        if (CGCalendar::m_selectedEvent.m_eventID == eventID) {
            CGCalendar::m_selectedEvent.m_eventID = 0;
            CGCalendar::m_selectedEvent.m_startTime = 0;
            CGCalendar::m_selectedEvent.m_endTime = 0;
            CGCalendar::m_selectedEvent.m_holidayID = 0;
            CGCalendar::m_selectedEvent.m_eventType = 0;
        }

        if (CGCalendar::m_curEvent && CGCalendar::m_curEvent->m_eventID == eventID) {
            delete CGCalendar::m_curEvent;
            CGCalendar::m_curEvent = nullptr;
            FrameScript_SignalEvent(SCRIPT_EVENT_CALENDAR_CLOSE_EVENT, nullptr);
        }

        if (CGCalendar::m_contextEvent.m_eventID == eventID) {
            CGCalendar::m_contextEvent.m_eventID = 0;
            CGCalendar::m_contextEvent.m_startTime = 0;
            CGCalendar::m_contextEvent.m_endTime = 0;
            CGCalendar::m_contextEvent.m_holidayID = 0;
            CGCalendar::m_contextEvent.m_eventType = 0;
            CGCalendar::m_contextEventInfo = nullptr;
        }
    }

    if (status && status != CALENDAR_STATUS::CALENDAR_STATUS_REMOVED) {
        CGMailInfo::ReceivedMail(0.0f);
    }

    CGCalendar::DeletePendingInvite(eventID);
    FrameScript_SignalEvent(SCRIPT_EVENT_CALENDAR_UPDATE_PENDING_INVITES, nullptr);

    if (remove && s_eventTables.Delete((flags & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_GUILD_MASK) != 0, key, eventID)) {
        CGCalendar::UpdateDisplayList(true);
    }
}

// VERIFY: 6eb2e64f manual
// OFFSET: 0x005C0CF0
void CGCalendar::ProcessEventRemovedAlert(CDataStore* msg, uint8_t* clearPending) {
    uint8_t clear;
    msg->Get(clear);

    if (!clear) {
        *clearPending = 0;
    }

    uint64_t eventID;
    msg->Get(eventID);
    uint32_t date;
    msg->Get(date);

    if (CGCalendar::m_selectedEvent.m_eventID == eventID) {
        CGCalendar::m_selectedEvent.m_eventID = 0;
        CGCalendar::m_selectedEvent.m_startTime = 0;
        CGCalendar::m_selectedEvent.m_endTime = 0;
        CGCalendar::m_selectedEvent.m_holidayID = 0;
        CGCalendar::m_selectedEvent.m_eventType = 0;
    }

    if (CGCalendar::m_curEvent && eventID == CGCalendar::m_curEvent->m_eventID) {
        delete CGCalendar::m_curEvent;
        CGCalendar::m_curEvent = nullptr;
        FrameScript_SignalEvent(SCRIPT_EVENT_CALENDAR_CLOSE_EVENT, nullptr);
    }

    if (CGCalendar::m_contextEvent.m_eventID == eventID) {
        CGCalendar::m_contextEvent.m_eventID = 0;
        CGCalendar::m_contextEvent.m_startTime = 0;
        CGCalendar::m_contextEvent.m_endTime = 0;
        CGCalendar::m_contextEvent.m_holidayID = 0;
        CGCalendar::m_contextEvent.m_eventType = 0;
        CGCalendar::m_contextEventInfo = nullptr;
    }

    if (s_eventClipboard.m_eventID == eventID) {
        memset(&s_eventClipboard, 0, sizeof(s_eventClipboard));
    }

    uint32_t key = CGCalendar::GetDateKey(date);
    int32_t table = 0;

    while (!s_eventTables.Delete(table, key, eventID)) {
        if (++table > CALENDAR_EVENT_TABLE_GUILD) {
            return;
        }
    }

    CGCalendar::DeletePendingInvite(eventID);
    FrameScript_SignalEvent(SCRIPT_EVENT_CALENDAR_UPDATE_PENDING_INVITES, nullptr);
    CGCalendar::UpdateDisplayList(true);
}

// VERIFY: 4f00ed9f manual
// OFFSET: 0x005C0E70
void CGCalendar::ProcessInviteModeratorStatusAlert(CDataStore* msg, uint8_t* clearPending) {
    SmartGUID guid;
    *msg >> guid;
    uint64_t eventID;
    msg->Get(eventID);
    uint8_t status;
    msg->Get(status);
    uint8_t clear;
    msg->Get(clear);

    if (!clear) {
        *clearPending = 0;
    }

    if (CGCalendar::m_curEvent && eventID == CGCalendar::m_curEvent->m_eventID) {
        CGCalendar::m_curEvent->UpdateInviteModeratorStatus(guid, status);
    }

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (player && player->m_obj->m_guid == guid) {
        CGCalendar::SetInviteFlag(eventID, CALENDAR_DAY_EVENT_FLAGS::CALENDAR_DAY_FLAG_MODERATOR, status == 1);
        FrameScript_SignalEvent(SCRIPT_EVENT_CALENDAR_UPDATE_EVENT_LIST, nullptr);
    }
}

// VERIFY: b5246e45 manual
// OFFSET: 0x005C0F40
void CGCalendar::GuildChanged() {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return;
    }

    if (player->m_player->playerGuildid) {
        CGCalendar::GetCalendar();
        return;
    }

    s_eventTables.m_counts[CALENDAR_EVENT_TABLE_GUILD] = 0;
    s_eventTables.m_tables[CALENDAR_EVENT_TABLE_GUILD].InternalClear(0);

    if (s_eventClipboard.m_type & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_GUILD_MASK) {
        memset(&s_eventClipboard, 0, sizeof(s_eventClipboard));
    }

    CGCalendar::UpdateDisplayList(true);
}

// VERIFY: cdc89b97 manual
// OFFSET: 0x005C2350
void CGCalendar::InsertLockoutEvent(int32_t mapID, int32_t difficulty, uint64_t instanceID, uint32_t time) {
    void* mem = SMemAlloc(sizeof(CalendarDayEvent), __FILE__, __LINE__, 0);
    CalendarDayEvent* event = mem ? new (mem) CalendarDayEvent() : nullptr;
    event->m_holidayID = mapID;
    event->m_endTime = difficulty;
    event->m_eventID = instanceID;
    event->m_title[0] = '\0';
    event->m_startTime = time;
    event->m_type = CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_RAID_LOCKOUT;
    CGCalendar::InsertEvent(event, CALENDAR_EVENT_TABLE_RAID_LOCKOUT);
}

// VERIFY: c522fef8 manual
// OFFSET: 0x005C29C0
void PH_SMSG_CALENDAR_SEND_CALENDAR(CDataStore* msg) {
    CGCalendar::m_numInitialPending = 0;
    s_pendingInvites.Clear();

    uint32_t numInvites;
    msg->Get(numInvites);

    for (uint32_t i = 0; i < numInvites; i++) {
        uint64_t eventID;
        msg->Get(eventID);
        uint64_t inviteID;
        msg->Get(inviteID);
        uint8_t status;
        msg->Get(status);
        uint8_t rank;
        msg->Get(rank);
        uint8_t inviteType;
        msg->Get(inviteType);
        SmartGUID inviter;
        *msg >> inviter;

        CalendarPendingInvite* invite = s_pendingInvites.NewNode(TSLIST_LINK_BEFORE, 0, 0);

        if (invite) {
            invite->m_eventID = eventID;
            invite->m_inviteID = inviteID;
            invite->m_inviterGuid = inviter;
            invite->m_status = status;
            invite->m_rank = rank;
            invite->m_inviteType = inviteType;
            invite->m_valid = 0;
        }
    }

    s_eventTables.m_counts[CALENDAR_EVENT_TABLE_PLAYER] = 0;
    s_eventTables.m_tables[CALENDAR_EVENT_TABLE_PLAYER].InternalClear(0);
    s_eventTables.m_counts[CALENDAR_EVENT_TABLE_GUILD] = 0;
    s_eventTables.m_tables[CALENDAR_EVENT_TABLE_GUILD].InternalClear(0);

    WOWGUID activePlayer = ClntObjMgrGetActivePlayer();
    uint32_t numEvents;
    msg->Get(numEvents);

    for (uint32_t i = 0; i < numEvents; i++) {
        CalendarDayEvent event;
        msg->Get(event.m_eventID);
        msg->GetString(event.m_title, sizeof(event.m_title));
        msg->Get(reinterpret_cast<uint32_t&>(event.m_eventType));
        msg->Get(event.m_startTime);
        event.m_endTime = 0;
        msg->Get(event.m_type);
        msg->Get(reinterpret_cast<uint32_t&>(event.m_textureID));
        SmartGUID creator;
        *msg >> creator;
        event.m_flags = (activePlayer && creator == activePlayer) ? CALENDAR_DAY_EVENT_FLAGS::CALENDAR_DAY_FLAG_CREATOR : CALENDAR_DAY_EVENT_FLAGS::CALENDAR_DAY_FLAG_NONE;
        event.m_inviteID = 0;
        event.m_creatorGUID = WOWGUID();

        if (event.m_type & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_GUILD_ANNOUNCEMENT) {
            void* mem = SMemAlloc(sizeof(CalendarDayEvent), __FILE__, __LINE__, 0);
            CalendarDayEvent* copy = mem ? new (mem) CalendarDayEvent() : nullptr;
            static_cast<CalendarEventData&>(*copy) = event;
            WowTime alarm;
            WowTime::WowDecodeTime(copy->m_startTime, &alarm);
            alarm.m_tzHours = 0;
            alarm.AddMinutes(-15);
            WowTime::WowEncodeTime(copy->m_alarmTime, &alarm);
            copy->m_alarmCallback = g_clientGameTime.GameTimeRegisterCallback(&alarm, FireEventAlarm, copy);
            copy->m_creatorGUID = creator;
            CGCalendar::InsertEvent(copy, (event.m_type & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_GUILD_MASK) != 0);
            continue;
        }

        CalendarPendingInvite* invite = s_pendingInvites.Head();

        while (invite && invite->m_eventID != event.m_eventID) {
            invite = s_pendingInvites.Next(invite);
        }

        if (invite) {
            event.m_inviteStatus = invite->m_status;
            event.m_inviteID = invite->m_inviteID;

            if (invite->m_rank != CALENDAR_MODERATOR_STATUS_NONE) {
                event.m_flags |= CALENDAR_DAY_EVENT_FLAGS::CALENDAR_DAY_FLAG_MODERATOR;

                if (invite->m_rank == CALENDAR_MODERATOR_STATUS_CREATOR) {
                    event.m_flags |= CALENDAR_DAY_EVENT_FLAGS::CALENDAR_DAY_FLAG_CREATOR;
                }
            }

            if (invite->m_inviteType == CALENDAR_INVITE_TYPE_GUILD) {
                event.m_flags |= CALENDAR_DAY_EVENT_FLAGS::CALENDAR_DAY_FLAG_GUILD_INVITE;
                event.m_creatorGUID = creator;
            } else {
                event.m_creatorGUID = invite->m_inviterGuid;
            }

            WowTime start;
            WowTime::WowDecodeTime(event.m_startTime, &start);
            start.m_tzHours = 0;

            if (!invite->m_status && start > g_clientGameTime && !(event.m_type & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_INVITES_LOCKED)) {
                event.m_flags |= CALENDAR_DAY_EVENT_FLAGS::CALENDAR_DAY_FLAG_PENDING_INVITE;
                invite->m_valid = 1;
            } else {
                s_pendingInvites.DeleteNode(invite);
                numInvites--;
            }
        } else {
            if (!(event.m_type & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_GUILD_EVENT)) {
                continue;
            }

            event.m_flags |= CALENDAR_DAY_EVENT_FLAGS::CALENDAR_DAY_FLAG_GUILD_INVITE;
            event.m_creatorGUID = creator;
            event.m_inviteStatus = CALENDAR_STATUS::CALENDAR_STATUS_NOT_SIGNEDUP;
        }

        void* mem = SMemAlloc(sizeof(CalendarDayEvent), __FILE__, __LINE__, 0);
        CalendarDayEvent* copy = mem ? new (mem) CalendarDayEvent() : nullptr;
        static_cast<CalendarEventData&>(*copy) = event;
        WowTime alarm;
        WowTime::WowDecodeTime(copy->m_startTime, &alarm);
        alarm.m_tzHours = 0;
        alarm.AddMinutes(-15);
        WowTime::WowEncodeTime(copy->m_alarmTime, &alarm);
        copy->m_alarmCallback = g_clientGameTime.GameTimeRegisterCallback(&alarm, FireEventAlarm, copy);
        CGCalendar::InsertEvent(copy, (event.m_type & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_GUILD_MASK) != 0);
        WOWGUID none = WOWGUID();
        g_nameDBCache.GetRecord(event.m_creatorGUID.m_guid, none, nullptr, nullptr, false);
    }

    CalendarPendingInvite* invite = s_pendingInvites.Head();

    while (invite) {
        CalendarPendingInvite* next = s_pendingInvites.Next(invite);

        if (!invite->m_valid || !invite->m_inviterGuid) {
            s_pendingInvites.DeleteNode(invite);
            numInvites--;
        } else if (FriendList::s_friendList->IsIgnored(invite->m_inviterGuid, false)) {
            numInvites--;
        }

        invite = next;
    }

    WowTime serverTime;
    uint32_t serverNow = 0;
    msg->Get(serverNow);
    uint32_t serverDate;
    msg->Get(serverDate);
    WowTime::WowDecodeTime(serverDate, &serverTime);

    s_eventTables.m_counts[CALENDAR_EVENT_TABLE_RAID_LOCKOUT] = 0;
    s_eventTables.m_tables[CALENDAR_EVENT_TABLE_RAID_LOCKOUT].InternalClear(0);

    uint32_t numLockouts;
    msg->Get(numLockouts);

    for (uint32_t i = 0; i < numLockouts; i++) {
        int32_t mapID;
        msg->Get(reinterpret_cast<uint32_t&>(mapID));
        int32_t difficulty;
        msg->Get(reinterpret_cast<uint32_t&>(difficulty));
        int32_t resetTime;
        msg->Get(reinterpret_cast<uint32_t&>(resetTime));
        uint64_t instanceID;
        msg->Get(instanceID);
        WowTime reset = serverTime;
        reset.m_tzHours = serverTime.m_tzHours;
        reset.AddMinutes(resetTime / 60);
        uint32_t time;
        WowTime::WowEncodeTime(time, &reset);
        CGCalendar::InsertLockoutEvent(mapID, difficulty, instanceID, time);
    }

    uint32_t baseTime = 0;
    msg->Get(baseTime);
    s_raidResets.Clear();
    uint32_t numResets;
    msg->Get(numResets);

    for (uint32_t i = 0; i < numResets; i++) {
        int32_t mapID;
        msg->Get(reinterpret_cast<uint32_t&>(mapID));
        uint32_t period;
        msg->Get(period);
        uint32_t offset;
        msg->Get(offset);

        CALENDARRAIDRESETNODE* node = s_raidResets.NewNode(TSLIST_LINK_BEFORE, 0, 0);

        if (node) {
            WowTime reset = serverTime;
            reset.m_tzHours = serverTime.m_tzHours;
            uint32_t start = baseTime + offset;
            uint32_t periods = static_cast<uint32_t>(static_cast<float>(serverNow - start) / static_cast<float>(period));
            reset.AddMinutes(static_cast<int32_t>(start + periods * period - serverNow) / 60);
            uint32_t time;
            WowTime::WowEncodeTime(time, &reset);
            node->m_mapID = mapID;
            node->m_interval = period / 60;
            node->m_startTime = time;
        }
    }

    uint32_t numHolidays;
    msg->Get(numHolidays);

    if (numHolidays) {
        s_dynamicHolidays.InternalClear(0);
        s_holidays.Clear();

        for (uint32_t i = 0; i < numHolidays; i++) {
            uint32_t id;
            msg->Get(id);
            int32_t region;
            msg->Get(reinterpret_cast<uint32_t&>(region));
            int32_t looping;
            msg->Get(reinterpret_cast<uint32_t&>(looping));
            int32_t priority;
            msg->Get(reinterpret_cast<uint32_t&>(priority));
            HOLIDAY_CALENDAR_FILTER_TYPE filterType;
            msg->Get(reinterpret_cast<uint32_t&>(filterType));

            int32_t dates[MAX_HOLIDAY_DATES];

            for (uint32_t j = 0; j < MAX_HOLIDAY_DATES; j++) {
                msg->Get(reinterpret_cast<uint32_t&>(dates[j]));
            }

            int32_t durations[MAX_HOLIDAY_DURATIONS];

            for (uint32_t j = 0; j < MAX_HOLIDAY_DURATIONS; j++) {
                msg->Get(reinterpret_cast<uint32_t&>(durations[j]));
            }

            int32_t flags[MAX_HOLIDAY_DURATIONS];

            for (uint32_t j = 0; j < MAX_HOLIDAY_DURATIONS; j++) {
                msg->Get(reinterpret_cast<uint32_t&>(flags[j]));
            }

            char textureFileName[64];
            msg->GetString(textureFileName, sizeof(textureFileName));

            DYNAMICHOLIDAYHASH* holiday = s_dynamicHolidays.New(id, HASHKEY_NONE(), 0, 0);
            holiday->m_region = region;
            holiday->m_looping = looping;
            holiday->m_priority = priority;
            holiday->m_calendarFilterType = filterType;

            for (uint32_t j = 0; j < MAX_HOLIDAY_DATES; j++) {
                holiday->m_date[j] = dates[j];
            }

            for (uint32_t j = 0; j < MAX_HOLIDAY_DURATIONS; j++) {
                holiday->m_duration[j] = durations[j];
            }

            for (uint32_t j = 0; j < MAX_HOLIDAY_DURATIONS; j++) {
                holiday->m_calendarFlags[j] = flags[j];
            }

            SStrCopy(holiday->m_textureFileName, textureFileName, sizeof(holiday->m_textureFileName));
        }
    }

    CGCalendar::CalculateEvents(true);

    if (numInvites) {
        FrameScript_SignalEvent(SCRIPT_EVENT_CALENDAR_UPDATE_PENDING_INVITES, nullptr);
    }

    CGCalendar::m_calendarReceived = 1;
}

// VERIFY: b0bed908 auto
// OFFSET: 0x005C37D0
void CGCalendar::ProcessLockoutAdded(CDataStore* msg) {
    WowTime date;
    uint32_t time;
    msg->Get(time);
    WowTime::WowDecodeTime(time, &date);
    int32_t mapID;
    msg->Get(reinterpret_cast<uint32_t&>(mapID));
    int32_t difficulty;
    msg->Get(reinterpret_cast<uint32_t&>(difficulty));
    int32_t resetTime;
    msg->Get(reinterpret_cast<uint32_t&>(resetTime));
    uint64_t instanceID;
    msg->Get(instanceID);
    date.AddMinutes(resetTime / 60);
    WowTime::WowEncodeTime(time, &date);
    CGCalendar::InsertLockoutEvent(mapID, difficulty, instanceID, time);
    CGCalendar::UpdateDisplayList(true);
}

// VERIFY: fa479f46 manual
// OFFSET: 0x005C3880
void CGCalendar::ProcessLockoutUpdated(CDataStore* msg) {
    int32_t mapID = -1;
    int32_t difficulty = 0;
    int32_t oldReset = 0;
    int32_t newReset = 0;
    WowTime oldDate;
    uint32_t time;
    msg->Get(time);
    WowTime::WowDecodeTime(time, &oldDate);
    WowTime newDate = oldDate;
    newDate.m_tzHours = oldDate.m_tzHours;
    msg->Get(reinterpret_cast<uint32_t&>(mapID));
    msg->Get(reinterpret_cast<uint32_t&>(difficulty));
    msg->Get(reinterpret_cast<uint32_t&>(oldReset));
    msg->Get(reinterpret_cast<uint32_t&>(newReset));
    oldDate.AddMinutes(oldReset / 60);
    newDate.AddMinutes(newReset / 60);

    WowTime key;
    key.m_month = oldDate.m_month;
    key.m_monthDay = oldDate.m_monthDay;
    key.m_year = oldDate.m_year;
    uint32_t hash;
    WowTime::WowEncodeTime(hash, &key);
    CALENDAREVENTHASH* entry = s_eventTables.m_tables[CALENDAR_EVENT_TABLE_RAID_LOCKOUT].Ptr(hash, HASHKEY_NONE());

    if (entry) {
        uint32_t count = entry->m_events.Count();

        if (count) {
            CalendarDayEvent** keep = static_cast<CalendarDayEvent**>(alloca(count * sizeof(CalendarDayEvent*)));
            uint32_t kept = 0;

            for (uint32_t i = 0; i < count; i++) {
                CalendarDayEvent* event = entry->m_events.m_data[i];

                if ((event->m_type & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_RAID_LOCKOUT) && event->m_holidayID == static_cast<uint32_t>(mapID) && event->m_endTime == static_cast<uint32_t>(difficulty) && EncodeDate(newDate.m_month, newDate.m_monthDay, newDate.m_year) != hash) {
                    WowTime::WowEncodeTime(time, &newDate);
                    event->m_startTime = time;
                    CGCalendar::InsertEvent(event, CALENDAR_EVENT_TABLE_RAID_LOCKOUT);
                } else {
                    keep[kept++] = event;
                }
            }

            if (kept < count) {
                for (uint32_t i = 0; i < kept; i++) {
                    entry->m_events.m_data[i] = keep[i];
                }

                entry->m_events.SetCount(kept);
            }
        }
    }

    CGCalendar::UpdateDisplayList(true);
}

// VERIFY: 266adeae manual
// OFFSET: 0x005C3AB0
void CGCalendar::ProcessInviteAlert(CDataStore* msg) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return;
    }

    void* mem = SMemAlloc(sizeof(CalendarDayEvent), __FILE__, __LINE__, 0);
    CalendarDayEvent* event = mem ? new (mem) CalendarDayEvent() : nullptr;
    event->m_flags = CALENDAR_DAY_EVENT_FLAGS::CALENDAR_DAY_FLAG_NONE;
    msg->Get(event->m_eventID);
    msg->GetString(event->m_title, sizeof(event->m_title));
    msg->Get(event->m_startTime);
    event->m_endTime = 0;
    msg->Get(event->m_type);
    msg->Get(reinterpret_cast<uint32_t&>(event->m_eventType));
    msg->Get(reinterpret_cast<uint32_t&>(event->m_textureID));
    msg->Get(event->m_inviteID);
    msg->Get(event->m_inviteStatus);
    uint8_t rank;
    msg->Get(rank);
    SmartGUID creator;
    *msg >> creator;
    SmartGUID inviter;
    *msg >> inviter;
    event->ScheduleAlarm();

    bool pending = false;

    if (event->m_inviteStatus == CALENDAR_STATUS::CALENDAR_STATUS_NOT_SIGNEDUP || event->m_inviteStatus == CALENDAR_STATUS::CALENDAR_STATUS_SIGNEDUP) {
        event->m_creatorGUID = creator;
        event->m_flags = CALENDAR_DAY_EVENT_FLAGS::CALENDAR_DAY_FLAG_GUILD_INVITE;
    } else {
        event->m_creatorGUID = inviter;

        if (!event->m_inviteStatus && !(event->m_type & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_GUILD_ANNOUNCEMENT)) {
            pending = true;
            event->m_flags = CALENDAR_DAY_EVENT_FLAGS::CALENDAR_DAY_FLAG_PENDING_INVITE;
        }
    }

    if (rank) {
        event->m_flags |= CALENDAR_DAY_EVENT_FLAGS::CALENDAR_DAY_FLAG_MODERATOR;
    }

    if (creator == player->m_obj->m_guid || rank == 2) {
        event->m_flags |= CALENDAR_DAY_EVENT_FLAGS::CALENDAR_DAY_FLAG_CREATOR;
    }

    CGCalendar::InsertEvent(event, (event->m_type & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_GUILD_MASK) != 0);

    if (pending) {
        CalendarPendingInvite* invite = s_pendingInvites.NewNode(TSLIST_LINK_BEFORE, 0, 0);

        if (invite) {
            invite->m_eventID = event->m_eventID;
            invite->m_inviterGuid = event->m_creatorGUID;

            if (!FriendList::s_friendList->IsIgnored(event->m_creatorGUID, false)) {
                FrameScript_SignalEvent(SCRIPT_EVENT_CALENDAR_UPDATE_PENDING_INVITES, nullptr);
            }
        }
    }

    CGCalendar::UpdateDisplayList(true);
}

// VERIFY: 00a05b2b manual
// OFFSET: 0x005C3D30
void CGCalendar::ProcessEventUpdatedAlert(CDataStore* msg, uint8_t* clearPending) {
    uint8_t clear;
    msg->Get(clear);

    if (!clear) {
        *clearPending = 0;
    }

    uint64_t eventID;
    msg->Get(eventID);
    uint32_t oldDate;
    msg->Get(oldDate);
    uint32_t read = msg->m_read;
    uint32_t flags;
    msg->Get(flags);
    uint32_t newDate;
    msg->Get(newDate);
    uint8_t eventType;
    msg->Get(eventType);
    uint32_t textureID;
    msg->Get(textureID);
    char title[128];
    msg->GetString(title, sizeof(title));

    int32_t table = (flags & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_GUILD_MASK) != 0;
    uint32_t key = CGCalendar::GetDateKey(oldDate);
    CalendarDayEvent* event = s_eventTables.GetEvent(table, key, eventID);

    if (event) {
        bool locked = (event->m_type & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_INVITES_LOCKED) != 0;

        if (oldDate != newDate) {
            void* mem = SMemAlloc(sizeof(CalendarDayEvent), __FILE__, __LINE__, 0);
            CalendarDayEvent* moved = mem ? new (mem) CalendarDayEvent() : nullptr;
            moved->m_eventID = eventID;
            moved->m_startTime = newDate;
            moved->m_endTime = 0;
            moved->m_flags = event->m_flags;
            moved->m_inviteStatus = event->m_inviteStatus;
            moved->m_inviteID = event->m_inviteID;
            moved->m_creatorGUID = event->m_creatorGUID;
            moved->m_sequenceIndex = event->m_sequenceIndex;
            moved->m_sequenceLength = event->m_sequenceLength;
            moved->ScheduleAlarm();
            CGCalendar::InsertEvent(moved, table);
            s_eventTables.Delete(table, key, eventID);

            if (CGCalendar::m_contextEventInfo == event) {
                CGCalendar::m_contextEventInfo = moved;
            }

            event = moved;
        }

        SStrCopy(event->m_title, title, sizeof(event->m_title));
        event->m_type = flags;
        event->m_eventType = eventType;
        event->m_textureID = textureID;

        if (locked != ((flags & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_INVITES_LOCKED) != 0) && !event->m_inviteStatus) {
            if (flags & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_INVITES_LOCKED) {
                if (CGCalendar::DeletePendingInvite(eventID)) {
                    event->m_flags &= ~CALENDAR_DAY_EVENT_FLAGS::CALENDAR_DAY_FLAG_PENDING_INVITE;
                    FrameScript_SignalEvent(SCRIPT_EVENT_CALENDAR_UPDATE_PENDING_INVITES, nullptr);
                }
            } else {
                CGCalendar::AddPendingInvite(event);
            }
        }

        CGCalendar::UpdateDisplayList(true);
    } else if (!CGCalendar::m_calendarReceived) {
        CGCalendar::QueryPendingInvites();
    }

    if (CGCalendar::m_curEvent && eventID == CGCalendar::m_curEvent->m_eventID) {
        msg->m_read = read;

        if (CGCalendar::m_curEvent->ProcessUpdateEvent(msg)) {
            FrameScript_SignalEvent(SCRIPT_EVENT_CALENDAR_UPDATE_EVENT, nullptr);
        }
    } else {
        msg->m_read = msg->m_size;
    }
}

// VERIFY: 8e83d321 auto
// OFFSET: 0x005EEB70
void CGCalendar::LeaveWorld() {
}

// STATIC: 0x00ACFFB4
static const char* s_monthNames[12] = { "MONTH_JANUARY", "MONTH_FEBRUARY", "MONTH_MARCH", "MONTH_APRIL", "MONTH_MAY", "MONTH_JUNE", "MONTH_JULY", "MONTH_AUGUST", "MONTH_SEPTEMBER", "MONTH_OCTOBER", "MONTH_NOVEMBER", "MONTH_DECEMBER" };

// STATIC: 0x00AD0014
const char* s_weekdayNames[7] = { "WEEKDAY_SUNDAY", "WEEKDAY_MONDAY", "WEEKDAY_TUESDAY", "WEEKDAY_WEDNESDAY", "WEEKDAY_THURSDAY", "WEEKDAY_FRIDAY", "WEEKDAY_SATURDAY" };

// VERIFY: 98948d66 auto
// OFFSET: 0x005B8C10
static int32_t Script_CalendarIsActionPending(lua_State* L) {
    lua_pushboolean(L, CGCalendar::m_actionPending);
    return 1;
}

// VERIFY: 9224a39b auto
// OFFSET: 0x005B80E0
static int32_t Script_CalendarGetMonthNames(lua_State* L) {
    lua_checkstack(L, 12);

    for (uint32_t i = 0; i < 12; i++) {
        lua_pushstring(L, FrameScript_GetText(s_monthNames[i], -1, GENDER_NOT_APPLICABLE));
    }

    return 12;
}

// VERIFY: 735dbaf4 auto
// OFFSET: 0x005B8120
static int32_t Script_CalendarGetWeekdayNames(lua_State* L) {
    lua_checkstack(L, 7);

    for (uint32_t i = 0; i < 7; i++) {
        lua_pushstring(L, FrameScript_GetText(s_weekdayNames[i], -1, GENDER_NOT_APPLICABLE));
    }

    return 7;
}

// VERIFY: 5afc3ec9 auto
// OFFSET: 0x005B8160
static int32_t Script_CalendarGetDate(lua_State* L) {
    lua_pushnumber(L, g_clientGameTime.m_weekDay + 1);
    lua_pushnumber(L, g_clientGameTime.m_month + 1);
    lua_pushnumber(L, g_clientGameTime.m_monthDay + 1);
    lua_pushnumber(L, g_clientGameTime.m_year + 2000);
    return 4;
}

// VERIFY: 095feebb manual
// OFFSET: 0x005BF830
static int32_t Script_CalendarGetNumPendingInvites(lua_State* L) {
    lua_pushnumber(L, CGCalendar::CountPendingInvites());
    return 1;
}

// STATIC: 0x00A18684
static const int32_t s_expansionMaxLevels[NUM_EXPANSIONS] = { 60, 70, 80 };

// VERIFY: 93df37f7 auto
// OFFSET: 0x005B81F0
static int32_t Script_CalendarGetMinDate(lua_State* L) {
    WowTime date;
    date.m_month = 10;
    date.m_monthDay = 23;
    date.m_year = 4;
    date.AddDays(0, false);
    date.SetHourAndMinutes(0u, 0u);
    lua_pushnumber(L, date.m_weekDay + 1);
    lua_pushnumber(L, date.m_month + 1);
    lua_pushnumber(L, date.m_monthDay + 1);
    lua_pushnumber(L, date.m_year + 2000);
    return 4;
}

// VERIFY: 7d9608cb auto
// OFFSET: 0x005B84A0
static int32_t Script_CalendarCloseEvent(lua_State* L) {
    CGCalendar::m_selectedEvent.m_eventID = 0;
    CGCalendar::m_selectedEvent.m_startTime = 0;
    CGCalendar::m_selectedEvent.m_endTime = 0;
    CGCalendar::m_selectedEvent.m_holidayID = 0;
    CGCalendar::m_selectedEvent.m_eventType = 0;
    return 0;
}

// VERIFY: e71b5505 auto
// OFFSET: 0x005B8970
static int32_t Script_CalendarEventGetTypes(lua_State* L) {
    lua_checkstack(L, 5);

    for (uint32_t i = 0; i < CALENDAR_TYPE::NUM_CALENDAR_TYPES; i++) {
        lua_pushstring(L, FrameScript_GetText(GetEventTypeString(i), -1, GENDER_NOT_APPLICABLE));
    }

    return 5;
}

// VERIFY: a996e5a9 auto
// OFFSET: 0x005B89C0
static int32_t Script_CalendarEventGetRepeatOptions(lua_State* L) {
    lua_checkstack(L, 4);

    for (uint32_t i = 0; i < CALENDAR_REPEAT::NUM_CALENDAR_REPEATS; i++) {
        lua_pushstring(L, FrameScript_GetText(GetEventRepeatString(i), -1, GENDER_NOT_APPLICABLE));
    }

    return 4;
}

// VERIFY: 772e0e5f manual
// OFFSET: 0x005B99F0
static int32_t Script_CalendarGetMonth(lua_State* L) {
    int32_t offset = 0;

    if (lua_isnumber(L, 1)) {
        offset = static_cast<int32_t>(lua_tonumber(L, 1));
    }

    int32_t month = 0;
    int32_t year = 0;
    int32_t days = 0;
    int32_t weekDay = 0;
    CGCalendar::GetMonth(offset, &month, &year, &days, &weekDay);
    lua_pushnumber(L, ++month);
    year += 2000;
    lua_pushnumber(L, year);
    lua_pushnumber(L, static_cast<uint32_t>(days));
    lua_pushnumber(L, weekDay + 1);
    return 4;
}

// VERIFY: 52664e31 auto
// OFFSET: 0x005B9F80
static int32_t Script_CalendarGetEventIndex(lua_State* L) {
    int32_t monthOffset;
    int32_t day;
    int32_t index;

    if (CGCalendar::ComputeEventIndex(&CGCalendar::m_selectedEvent, &monthOffset, &day, &index)) {
        lua_pushinteger(L, monthOffset);
        lua_pushinteger(L, day + 1);
        lua_pushinteger(L, index + 1);
    } else {
        lua_pushinteger(L, 0);
        lua_pushinteger(L, 0);
        lua_pushinteger(L, 0);
    }

    return 3;
}

// VERIFY: c93d6dde auto
// OFFSET: 0x005BA680
static int32_t Script_CalendarContextGetEventIndex(lua_State* L) {
    int32_t monthOffset;
    int32_t day;
    int32_t index;

    if (CGCalendar::ComputeEventIndex(&CGCalendar::m_contextEvent, &monthOffset, &day, &index)) {
        lua_pushinteger(L, monthOffset);
        lua_pushinteger(L, day + 1);
        lua_pushinteger(L, index + 1);
    } else {
        lua_pushinteger(L, 0);
        lua_pushinteger(L, 0);
        lua_pushinteger(L, 0);
    }

    return 3;
}

// VERIFY: 2581947b manual
// OFFSET: 0x005BCDA0
static int32_t Script_CalendarDefaultGuildFilter(lua_State* L) {
    if (ClntObjMgrGetActivePlayerObj()) {
        const uint32_t playerExpansionLevel = ClientServices::Connection()->m_accountExpansion;
        STORM_ASSERT(playerExpansionLevel<NUM_EXPANSIONS);
        double level = s_expansionMaxLevels[playerExpansionLevel];
        lua_pushnumber(L, level);
        lua_pushnumber(L, level);
        lua_pushnumber(L, CGGuildInfo::m_numRanks);
    } else {
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
    }

    return 3;
}

// VERIFY: b5cb7930 manual
// OFFSET: 0x005C43B0
static int32_t Script_CalendarSetAbsMonth(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: CalendarSetAbsMonth(month[, year])");
        return 0;
    }

    int32_t month = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
    int32_t year = CGCalendar::m_absYear;

    if (CGCalendar::m_absYear < 0) {
        year = g_clientGameTime.m_year;
        CGCalendar::m_absYear = year;

        if (year < 0) {
            year = 4;
            CGCalendar::m_absYear = 4;
        }
    }

    if (lua_isnumber(L, 2)) {
        year = static_cast<int32_t>(lua_tonumber(L, 2)) - 2000;
    }

    int32_t weekDay;
    CGCalendar::ClampAbsMonthDay(month, year, &CGCalendar::m_absMonth, &CGCalendar::m_absYear, &CGCalendar::m_absMonthDays, &weekDay);
    CGCalendar::CalculateEvents(true);
    return 0;
}

// VERIFY: 90f38e2c auto
// OFFSET: 0x005B8410
static int32_t Script_CalendarGetMaxCreateDate(lua_State* L) {
    WowTime date;
    GameCalendarGetMaxCreateDate(&date);
    lua_pushnumber(L, date.m_weekDay + 1);
    lua_pushnumber(L, date.m_month + 1);
    lua_pushnumber(L, date.m_monthDay + 1);
    lua_pushnumber(L, date.m_year + 2000);
    return 4;
}

// VERIFY: 6bc9ca17 auto
// OFFSET: 0x005B8B30
static int32_t Script_CalendarCanSendInvite(lua_State* L) {
    uint32_t now;

    if (CGCalendar::m_actionPending || ((!unk_BD09AC || !unk_BD09AC->m_intValue) && (now = OsGetAsyncTimeMs(), CGCalendar::m_lastInviteTime) && now - CGCalendar::m_lastInviteTime < 2000)) {
        lua_pushboolean(L, 0);
    } else {
        lua_pushboolean(L, 1);
    }

    return 1;
}

// VERIFY: 76d1ef9d auto
// OFFSET: 0x005BCC00
static int32_t Script_CalendarSetMonth(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: CalendarSetMonth(offsetMonths)");
        return 0;
    }

    int32_t weekDay;
    CGCalendar::GetMonth(static_cast<int32_t>(lua_tonumber(L, 1)), &CGCalendar::m_absMonth, &CGCalendar::m_absYear, &CGCalendar::m_absMonthDays, &weekDay);
    CGCalendar::CalculateEvents(true);
    return 0;
}

// VERIFY: 5443ddcb manual
// OFFSET: 0x005B9BF0
static int32_t Script_CalendarGetNumDayEvents(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: CalendarGetNumDayEvents([-1,0,1], monthDay)");
        return 0;
    }

    uint32_t offset = static_cast<int32_t>(lua_tonumber(L, 1));
    uint32_t day = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;
    lua_pushnumber(L, CGCalendar::GetNumDayEvents(offset, day));
    return 1;
}

// VERIFY: 52f86bfc auto
// OFFSET: 0x005B9E10
static int32_t Script_CalendarGetFirstPendingInvite(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: CalendarGetDay([-1,0,1], monthDay)");
        return 0;
    }

    uint32_t offset = static_cast<int32_t>(lua_tonumber(L, 1));
    uint32_t day = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;
    lua_pushinteger(L, CGCalendar::GetFirstPendingInviteIndex(offset, day) + 1);
    return 1;
}

// VERIFY: 6931d0c9 auto
// OFFSET: 0x005B78D0
static void NameCacheCallback(int32_t id, const WOWGUID& guid, void* param, bool success) {
    WOWGUID key = WOWGUID();

    if (g_nameDBCache.GetRecord(guid.m_guid, key, nullptr, nullptr, false)) {
        Script_SendUniqueSignal(SCRIPT_EVENT_CALENDAR_UPDATE_EVENT_LIST);
    }
}

// VERIFY: 38875a8f auto
// OFFSET: 0x005B8040
static const char* GetSequenceLabel(uint32_t type, uint32_t index, uint32_t length) {
    if (!(type & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_HOLIDAY) || length <= 1) {
        return "";
    }

    if (!index) {
        return "START";
    }

    if (index == length - 1) {
        return "END";
    }

    return "ONGOING";
}

// VERIFY: 876fe382 auto
// OFFSET: 0x005B8080
static const char* GetInviteRoleLabel(uint32_t flags) {
    if (flags & CALENDAR_DAY_EVENT_FLAGS::CALENDAR_DAY_FLAG_CREATOR) {
        return "CREATOR";
    }

    if (flags & CALENDAR_DAY_EVENT_FLAGS::CALENDAR_DAY_FLAG_MODERATOR) {
        return "MODERATOR";
    }

    return "";
}

// VERIFY: 38d50b7e auto
// OFFSET: 0x005B80B0
static bool IsSignUpInvite(const CalendarDayEvent* event) {
    return (event->m_type & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_GUILD_EVENT) && (event->m_flags & CALENDAR_DAY_EVENT_FLAGS::CALENDAR_DAY_FLAG_GUILD_INVITE);
}

// VERIFY: cba45807 auto
// OFFSET: 0x005B82A0
static int32_t Script_CalendarGetMaxDate(lua_State* L) {
    WowTime date;
    date.m_month = 0;
    date.m_monthDay = 0;
    date.m_year = 31;
    date.AddDays(-1, false);
    date.SetHourAndMinutes(23u, 59u);
    lua_pushnumber(L, date.m_weekDay + 1);
    lua_pushnumber(L, date.m_month + 1);
    lua_pushnumber(L, date.m_monthDay + 1);
    lua_pushnumber(L, date.m_year + 2000);
    return 4;
}

// VERIFY: da43e929 auto
// OFFSET: 0x005B8350
static int32_t Script_CalendarGetMinHistoryDate(lua_State* L) {
    WowTime date;
    date.m_weekDay = g_clientGameTime.m_weekDay;
    date.m_month = g_clientGameTime.m_month;
    date.m_monthDay = g_clientGameTime.m_monthDay;
    date.m_year = g_clientGameTime.m_year;
    date.AddDays(-14, false);
    date.SetHourAndMinutes(0u, 0u);
    lua_pushnumber(L, date.m_weekDay + 1);
    lua_pushnumber(L, date.m_month + 1);
    lua_pushnumber(L, date.m_monthDay + 1);
    lua_pushnumber(L, date.m_year + 2000);
    return 4;
}

// VERIFY: e9039fb7 manual
// OFFSET: 0x005B84D0
static int32_t Script_CalendarEventGetNumInvites(lua_State* L) {
    lua_pushnumber(L, CGCalendar::m_curEvent ? CGCalendar::m_curEvent->m_numInvites : 0);
    return 1;
}

// VERIFY: ebc8d474 auto
// OFFSET: 0x005B8510
static int32_t Script_CalendarContextDeselectEvent(lua_State* L) {
    CGCalendar::m_contextEvent.m_eventID = 0;
    CGCalendar::m_contextEvent.m_startTime = 0;
    CGCalendar::m_contextEvent.m_endTime = 0;
    CGCalendar::m_contextEvent.m_holidayID = 0;
    CGCalendar::m_contextEvent.m_eventType = 0;
    CGCalendar::m_contextEventInfo = nullptr;
    return 0;
}

// VERIFY: 7a8c4b46 manual
// OFFSET: 0x005B8540
static int32_t Script_CalendarContextEventClipboard(lua_State* L) {
    lua_pushboolean(L, s_eventClipboard.m_eventID != 0);
    return 1;
}

// VERIFY: ff6674b8 auto
// OFFSET: 0x005B8570
static int32_t Script_CalendarEventSortInvites(lua_State* L) {
    if (!lua_isstring(L, 1)) {
        luaL_error(L, "Usage: CalendarEventSortInvites(\"criteria\", reverse)");
        return 0;
    }

    uint32_t criterion = INVITE_SORT_STATUS;
    const char* name = lua_tolstring(L, 1, nullptr);

    if (!SStrCmpI(name, "name", STORM_MAX_STR)) {
        criterion = INVITE_SORT_NAME;
    } else if (!SStrCmpI(name, "level", STORM_MAX_STR)) {
        criterion = INVITE_SORT_LEVEL;
    } else if (!SStrCmpI(name, "class", STORM_MAX_STR)) {
        criterion = INVITE_SORT_CLASS;
    } else if (!SStrCmpI(name, "status", STORM_MAX_STR)) {
        criterion = INVITE_SORT_STATUS;
    } else if (!SStrCmpI(name, "party", STORM_MAX_STR)) {
        criterion = INVITE_SORT_PARTY;
    } else if (!SStrCmpI(name, "notes", STORM_MAX_STR)) {
        criterion = INVITE_SORT_NOTES;
    }

    int32_t reverse = StringToBOOL(L, 2, 1);

    if (CGCalendar::m_curEvent && CGCalendar::m_curEvent->SortInvites(criterion, reverse != 0)) {
        FrameScript_SignalEvent(SCRIPT_EVENT_CALENDAR_UPDATE_INVITE_LIST, nullptr);
    }

    return 0;
}

// VERIFY: d50e8704 auto
// OFFSET: 0x005B8690
static int32_t Script_CalendarEventGetInviteSortCriterion(lua_State* L) {
    InviteSortCriterion* criterion = CGCalendar::m_curEvent ? &CGCalendar::m_curEvent->m_sortCriteria[CGCalendar::m_curEvent->m_sortType] : nullptr;
    uint8_t reverse = 0;
    const char* name = "";

    if (criterion) {
        switch (criterion->m_criterion) {
            case INVITE_SORT_NAME:
                name = "name";
                break;

            case INVITE_SORT_LEVEL:
                name = "level";
                break;

            case INVITE_SORT_CLASS:
                name = "class";
                break;

            case INVITE_SORT_STATUS:
                name = "status";
                break;

            case INVITE_SORT_PARTY:
                name = "party";
                break;

            case INVITE_SORT_NOTES:
                name = "notes";
                break;
        }

        reverse = criterion->m_reverse;
    }

    lua_pushstring(L, name);
    lua_pushboolean(L, reverse);
    return 2;
}

// VERIFY: 302e38ba manual
// OFFSET: 0x005B8730
static int32_t Script_CalendarEventSetStatus(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: CalendarEventSetStatus(index, status)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    uint32_t status = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;
    CGCalendar::SetInviteStatus(index, status);
    return 0;
}

// VERIFY: 38509d1b auto
// OFFSET: 0x005B87D0
static int32_t Script_CalendarEventSetModerator(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: CalendarEventSetModerator(index)");
        return 0;
    }

    CGCalendar::SetModeratorStatus(static_cast<uint32_t>(lua_tonumber(L, 1)) - 1, CALENDAR_MODERATOR_STATUS_MODERATOR);
    return 0;
}

// VERIFY: 7005f67e auto
// OFFSET: 0x005B8840
static int32_t Script_CalendarEventClearModerator(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: CalendarEventClearModerator(index)");
        return 0;
    }

    CGCalendar::SetModeratorStatus(static_cast<uint32_t>(lua_tonumber(L, 1)) - 1, CALENDAR_MODERATOR_STATUS_NONE);
    return 0;
}

// VERIFY: bbba4c0e auto
// OFFSET: 0x005B88B0
static int32_t Script_CalendarEventIsModerator(lua_State* L) {
    lua_pushboolean(L, CGCalendar::m_curEvent ? CGCalendar::m_curEvent->IsModerator() : false);
    return 1;
}

// VERIFY: bbcdba11 auto
// OFFSET: 0x005B88E0
static int32_t Script_CalendarEventCanModerate(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: CalendarEventCanModerate(index)");
        return 0;
    }

    double index = lua_tonumber(L, 1);
    lua_pushboolean(L, CGCalendar::m_curEvent ? CGCalendar::m_curEvent->CanModerate(static_cast<uint32_t>(index - 1)) : false);
    return 1;
}

// VERIFY: af140e99 auto
// OFFSET: 0x005B8A10
static int32_t Script_CalendarEventHaveSettingsChanged(lua_State* L) {
    if (CGCalendar::m_curEvent) {
        lua_pushboolean(L, CGCalendar::m_curEvent->m_changed);
    } else {
        lua_pushboolean(L, 0);
    }

    return 1;
}

// VERIFY: d3312f5c manual
// OFFSET: 0x005B8A50
static int32_t Script_CalendarEventCanEdit(lua_State* L) {
    bool canEdit = false;

    if (CGCalendar::m_curEvent) {
        canEdit = (CGCalendar::m_curEvent->m_flags & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_GUILD_ANNOUNCEMENT) ? CGGuildInfo::CanEditGuildEvent() : CGCalendar::m_curEvent->IsModerator();
    }

    lua_pushboolean(L, canEdit);
    return 1;
}

// VERIFY: c6dc5211 auto
// OFFSET: 0x005B8AA0
static int32_t Script_CalendarEventGetCalendarType(lua_State* L) {
    if (CGCalendar::m_curEvent) {
        lua_pushstring(L, CGCalendar::GetCalendarTypeString(CGCalendar::m_curEvent->m_flags));
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: 60d41a94 auto
// OFFSET: 0x005B8AE0
static int32_t Script_CalendarEventSelectInvite(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: CalendarEventSelectInvite(index)");
        return 0;
    }

    uint32_t index = lua_tointeger(L, 1) - 1;

    if (CGCalendar::m_curEvent) {
        CGCalendar::m_curEvent->SelectInvite(index);
    }

    return 0;
}

// VERIFY: ce471ee3 auto
// OFFSET: 0x005B8BA0
static int32_t Script_CalendarCanAddEvent(lua_State* L) {
    uint32_t now;

    if (CGCalendar::m_actionPending || ((!unk_BD09AC || !unk_BD09AC->m_intValue) && (now = OsGetAsyncTimeMs(), CGCalendar::m_lastEventTime) && now - CGCalendar::m_lastEventTime < 5000)) {
        lua_pushboolean(L, 0);
    } else {
        lua_pushboolean(L, 1);
    }

    return 1;
}

// VERIFY: 30c19b24 manual
// OFFSET: 0x005B9AC0
static int32_t Script_CalendarGetAbsMonth(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: CalendarGetAbsMonth(month[, year])");
        return 0;
    }

    int32_t month = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
    int32_t year = CGCalendar::m_absYear;

    if (CGCalendar::m_absYear < 0) {
        year = g_clientGameTime.m_year;
        CGCalendar::m_absYear = year;

        if (year < 0) {
            year = 4;
            CGCalendar::m_absYear = 4;
        }
    }

    if (lua_isnumber(L, 2)) {
        year = static_cast<int32_t>(lua_tonumber(L, 2)) - 2000;
    }

    int32_t outMonth = 0;
    int32_t outYear = 0;
    int32_t days = 0;
    int32_t weekDay = 0;
    CGCalendar::ClampAbsMonthDay(month, year, &outMonth, &outYear, &days, &weekDay);
    lua_pushnumber(L, ++outMonth);
    outYear += 2000;
    lua_pushnumber(L, outYear);
    lua_pushnumber(L, static_cast<uint32_t>(days));
    lua_pushnumber(L, weekDay + 1);
    return 4;
}

// VERIFY: a59c3800 manual
// OFFSET: 0x005B9CA0
static int32_t Script_CalendarGetDayEventSequenceInfo(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2) || !lua_isnumber(L, 3)) {
        luaL_error(L, "Usage: CalendarGetDayEventSequenceInfo([-1.0.1], monthDay, index)");
        return 0;
    }

    uint32_t offset = static_cast<int32_t>(lua_tonumber(L, 1));
    uint32_t day = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;
    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 3)) - 1;
    CalendarDayEvent* event = CGCalendar::GetDayEvent(offset, day, index);

    if (event) {
        lua_pushnumber(L, event->m_sequenceIndex);
        lua_pushnumber(L, event->m_sequenceLength);
        lua_pushstring(L, GetSequenceLabel(event->m_type, event->m_sequenceIndex, event->m_sequenceLength));
    } else {
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        lua_pushstring(L, "");
    }

    return 3;
}

// VERIFY: cea63837 manual
// OFFSET: 0x005B9EB0
static int32_t Script_CalendarOpenEvent(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2) || !lua_isnumber(L, 3)) {
        luaL_error(L, "Usage: CalendarOpenEvent([-1,0,1], monthDay, index)");
        return 0;
    }

    uint32_t offset = static_cast<int32_t>(lua_tonumber(L, 1));
    uint32_t day = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;
    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 3)) - 1;
    CGCalendar::GetEvent(offset, day, index);
    return 0;
}

// VERIFY: 6fc906ba manual
// OFFSET: 0x005BA000
static int32_t Script_CalendarGetRaidInfo(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2) || !lua_isnumber(L, 3)) {
        luaL_error(L, "Usage: CalendarGetRaidInfo([-1,0,1], monthDay, index)");
        return 0;
    }

    uint32_t offset = static_cast<int32_t>(lua_tonumber(L, 1));
    uint32_t day = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;
    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 3)) - 1;
    CalendarDayEvent* event = CGCalendar::GetDayEvent(offset, day, index);

    if (!event) {
        lua_pushnil(L);
        lua_pushstring(L, "");
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        lua_pushstring(L, "");
        return 7;
    }

    MapRec* map = g_mapDB.GetRecord(event->m_holidayID);
    lua_pushstring(L, map ? map->m_MapName_lang : "");
    lua_pushstring(L, CGCalendar::GetCalendarTypeString(event->m_type));
    lua_pushnumber(L, static_cast<int32_t>(event->m_eventID));
    WowTime date;
    WowTime::WowDecodeTime(event->m_startTime, &date);
    lua_pushnumber(L, date.m_hour);
    lua_pushnumber(L, date.m_minute);
    lua_pushnumber(L, static_cast<int32_t>(event->m_endTime + 1));
    MapDifficultyRec* difficulty = GetMapDifficultyEntryByMapIdAndDifficulty(event->m_holidayID, event->m_endTime, nullptr);

    if (!difficulty) {
        lua_pushstring(L, "");
        return 7;
    }

    lua_pushstring(L, FrameScript_GetText(difficulty->m_difficultystring, -1, GENDER_NOT_APPLICABLE));
    return 7;
}

// VERIFY: 04f3797b manual
// OFFSET: 0x005BA220
static int32_t Script_CalendarEventGetInvite(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: CalendarEventGetInvite(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    CGCalendarEvent* event = CGCalendar::m_curEvent;
    EventInviteInfo* invite;

    if (!event || index >= event->m_numInvites || !(invite = event->m_invites.m_data[index])) {
        lua_pushnil(L);
        lua_pushnumber(L, 0.0);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushboolean(L, 0);
        lua_pushinteger(L, 0);
        lua_pushnil(L);
        return 9;
    }

    WOWGUID key = WOWGUID();
    NameCache* name = g_nameDBCache.GetRecord(invite->m_guid.m_guid, key, nullptr, nullptr, false);
    lua_pushstring(L, name ? name->m_name : "");
    lua_pushnumber(L, invite->m_level);
    ChrClassesRec* classRec = name ? g_chrClassesDB.GetRecord(name->m_class) : nullptr;

    if (classRec) {
        lua_pushstring(L, classRec->m_name_lang);
        lua_pushstring(L, classRec->m_filename);
    } else {
        lua_pushstring(L, "");
        lua_pushstring(L, "");
    }

    if (event) {
        lua_pushinteger(L, invite->m_status + 1);
    } else {
        lua_pushinteger(L, 0);
    }

    if (invite->m_moderatorStatus == CALENDAR_MODERATOR_STATUS_MODERATOR) {
        lua_pushstring(L, "MODERATOR");
    } else if (invite->m_moderatorStatus == CALENDAR_MODERATOR_STATUS_CREATOR) {
        lua_pushstring(L, "CREATOR");
    } else {
        lua_pushstring(L, "");
    }

    lua_pushboolean(L, ClntObjMgrGetActivePlayer() == invite->m_guid);
    lua_pushinteger(L, invite->m_inviteType + 1);
    lua_pushstring(L, invite->m_notes);
    return 9;
}

// VERIFY: aa48e091 manual
// OFFSET: 0x005BA420
static int32_t Script_CalendarEventGetInviteResponseTime(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: CalendarEventGetInviteResponseTime(index)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    EventInviteInfo* invite;

    if (CGCalendar::m_curEvent && index < CGCalendar::m_curEvent->m_numInvites && (invite = CGCalendar::m_curEvent->m_invites.m_data[index]) && invite->m_responseTime) {
        WowTime date;
        WowTime::WowDecodeTime(invite->m_responseTime, &date);
        lua_pushnumber(L, date.m_weekDay + 1);
        lua_pushnumber(L, date.m_month + 1);
        lua_pushnumber(L, date.m_monthDay + 1);
        lua_pushnumber(L, date.m_year + 2000);
        lua_pushnumber(L, date.m_hour);
        lua_pushnumber(L, date.m_minute);
    } else {
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
    }

    return 6;
}

// VERIFY: 7b0245c7 auto
// OFFSET: 0x005BA5A0
static int32_t Script_CalendarRemoveEvent(lua_State* L) {
    CGCalendar::RemoveEvent();
    return 0;
}

// VERIFY: 5a1f2874 manual
// OFFSET: 0x005BA5B0
static int32_t Script_CalendarContextSelectEvent(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2) || !lua_isnumber(L, 3)) {
        luaL_error(L, "Usage: CalendarContextSelectEvent([-1.0.1], monthDay, index)");
        return 0;
    }

    uint32_t offset = static_cast<int32_t>(lua_tonumber(L, 1));
    uint32_t day = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;
    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 3)) - 1;
    CGCalendar::SelectContextEvent(offset, day, index);
    return 0;
}

// VERIFY: b16e6979 manual
// OFFSET: 0x005BA700
static int32_t Script_CalendarContextInviteIsPending(lua_State* L) {
    uint8_t pending = 0;

    if (lua_isnumber(L, 1) && lua_isnumber(L, 2) && lua_isnumber(L, 3)) {
        uint32_t offset = static_cast<int32_t>(lua_tonumber(L, 1));
        uint32_t day = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;
        uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 3)) - 1;
        CalendarDayEvent* event = CGCalendar::GetDayEvent(offset, day, index);

        if (event && (event->m_flags & CALENDAR_DAY_EVENT_FLAGS::CALENDAR_DAY_FLAG_PENDING_INVITE)) {
            pending = 1;
        }
    } else if (!CGCalendar::m_contextEventInfo) {
        luaL_error(L, "Usage: CalendarContextInviteIsPending([-1.0.1], monthDay, index)");
    }

    lua_pushboolean(L, pending);
    return 1;
}

// VERIFY: 7095cce2 manual
// OFFSET: 0x005BA7F0
static int32_t Script_CalendarContextInviteModeratorStatus(lua_State* L) {
    if (lua_isnumber(L, 1) && lua_isnumber(L, 2) && lua_isnumber(L, 3)) {
        uint32_t offset = static_cast<int32_t>(lua_tonumber(L, 1));
        uint32_t day = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;
        uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 3)) - 1;
        CalendarDayEvent* event = CGCalendar::GetDayEvent(offset, day, index);

        if (event) {
            if (event->m_flags & CALENDAR_DAY_EVENT_FLAGS::CALENDAR_DAY_FLAG_CREATOR) {
                lua_pushstring(L, "CREATOR");
                return 1;
            }

            if (event->m_flags & CALENDAR_DAY_EVENT_FLAGS::CALENDAR_DAY_FLAG_MODERATOR) {
                lua_pushstring(L, "MODERATOR");
                return 1;
            }
        }
    } else if (!CGCalendar::m_contextEventInfo) {
        luaL_error(L, "Usage: CalendarContextInviteModeratorStatus([-1.0.1], monthDay, index)");
    }

    lua_pushnil(L);
    return 1;
}

// VERIFY: 96a9b84e manual
// OFFSET: 0x005BA910
static int32_t Script_CalendarContextInviteStatus(lua_State* L) {
    CalendarDayEvent* event;

    if (lua_isnumber(L, 1) && lua_isnumber(L, 2) && lua_isnumber(L, 3)) {
        uint32_t offset = static_cast<int32_t>(lua_tonumber(L, 1));
        uint32_t day = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;
        uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 3)) - 1;
        event = CGCalendar::GetDayEvent(offset, day, index);

        if (!event) {
            lua_pushinteger(L, 0);
            return 1;
        }
    } else {
        event = CGCalendar::m_contextEventInfo;

        if (!event) {
            luaL_error(L, "Usage: CalendarContextInviteStatus([-1.0.1], monthDay, index)");
            return 0;
        }
    }

    lua_pushinteger(L, event->m_inviteStatus + 1);
    return 1;
}

// VERIFY: 0d48cc71 manual
// OFFSET: 0x005BAA20
static int32_t Script_CalendarContextInviteType(lua_State* L) {
    CalendarDayEvent* event;

    if (lua_isnumber(L, 1) && lua_isnumber(L, 2) && lua_isnumber(L, 3)) {
        uint32_t offset = static_cast<int32_t>(lua_tonumber(L, 1));
        uint32_t day = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;
        uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 3)) - 1;
        event = CGCalendar::GetDayEvent(offset, day, index);

        if (!event) {
            lua_pushinteger(L, 0);
            return 1;
        }
    } else {
        event = CGCalendar::m_contextEventInfo;

        if (!event) {
            luaL_error(L, "Usage: CalendarContextInviteType([-1.0.1], monthDay, index)");
            return 0;
        }
    }

    if (IsSignUpInvite(event)) {
        lua_pushinteger(L, CALENDAR_INVITE_TYPE_GUILD + 1);
    } else {
        lua_pushinteger(L, CALENDAR_INVITE_TYPE_NORMAL + 1);
    }

    return 1;
}

// VERIFY: 68a1b131 manual
// OFFSET: 0x005BAB50
static int32_t Script_CalendarContextInviteAvailable(lua_State* L) {
    CalendarDayEvent* event;

    if (lua_isnumber(L, 1) && lua_isnumber(L, 2) && lua_isnumber(L, 3)) {
        uint32_t offset = static_cast<int32_t>(lua_tonumber(L, 1));
        uint32_t day = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;
        uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 3)) - 1;
        event = CGCalendar::GetDayEvent(offset, day, index);

        if (!event) {
            return 0;
        }
    } else {
        event = CGCalendar::m_contextEventInfo;

        if (!event) {
            luaL_error(L, "Usage: CalendarContextInviteAvailable([-1.0.1], monthDay, index)");
            return 0;
        }
    }

    if (!CGCalendar::m_actionPending && !IsSignUpInvite(event)) {
        CDataStore msg;
        msg.Put(static_cast<uint32_t>(CMSG_CALENDAR_EVENT_RSVP));
        msg.Put(event->m_eventID);
        msg.Put(event->m_inviteID);
        msg.Put(static_cast<uint32_t>(1));
        msg.Finalize();
        ClientServices::Send2(&msg);
        CGCalendar::m_actionPending = 1;
        FrameScript_SignalEvent(SCRIPT_EVENT_CALENDAR_ACTION_PENDING, "%b", 1);
    }

    return 0;
}

// VERIFY: 93c40940 manual
// OFFSET: 0x005BAD00
static int32_t Script_CalendarContextInviteDecline(lua_State* L) {
    CalendarDayEvent* event;

    if (lua_isnumber(L, 1) && lua_isnumber(L, 2) && lua_isnumber(L, 3)) {
        uint32_t offset = static_cast<int32_t>(lua_tonumber(L, 1));
        uint32_t day = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;
        uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 3)) - 1;
        event = CGCalendar::GetDayEvent(offset, day, index);

        if (!event) {
            return 0;
        }
    } else {
        event = CGCalendar::m_contextEventInfo;

        if (!event) {
            luaL_error(L, "Usage: CalendarContextInviteDecline([-1.0.1], monthDay, index)");
            return 0;
        }
    }

    if (!CGCalendar::m_actionPending && !IsSignUpInvite(event)) {
        CDataStore msg;
        msg.Put(static_cast<uint32_t>(CMSG_CALENDAR_EVENT_RSVP));
        msg.Put(event->m_eventID);
        msg.Put(event->m_inviteID);
        msg.Put(static_cast<uint32_t>(2));
        msg.Finalize();
        ClientServices::Send2(&msg);
        CGCalendar::m_actionPending = 1;
        FrameScript_SignalEvent(SCRIPT_EVENT_CALENDAR_ACTION_PENDING, "%b", 1);
    }

    return 0;
}

// VERIFY: 519921f4 manual
// OFFSET: 0x005BAEB0
static int32_t Script_CalendarContextEventCanEdit(lua_State* L) {
    CalendarDayEvent* event;

    if (lua_isnumber(L, 1) && lua_isnumber(L, 2) && lua_isnumber(L, 3)) {
        uint32_t offset = static_cast<int32_t>(lua_tonumber(L, 1));
        uint32_t day = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;
        uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 3)) - 1;
        event = CGCalendar::GetDayEvent(offset, day, index);

        if (!event) {
            lua_pushboolean(L, 0);
            return 1;
        }
    } else {
        event = CGCalendar::m_contextEventInfo;

        if (!event) {
            luaL_error(L, "Usage: CalendarContextEventCanEdit([-1.0.1], monthDay, index)");
        }
    }

    bool canEdit = (event->m_type & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_GUILD_MASK) ? CGGuildInfo::CanEditGuildEvent() : (event->m_flags & (CALENDAR_DAY_EVENT_FLAGS::CALENDAR_DAY_FLAG_MODERATOR | CALENDAR_DAY_EVENT_FLAGS::CALENDAR_DAY_FLAG_CREATOR)) != 0;
    lua_pushboolean(L, canEdit);
    return 1;
}

// VERIFY: 7a11a5c5 manual
// OFFSET: 0x005BAFC0
static int32_t Script_CalendarContextEventGetCalendarType(lua_State* L) {
    CalendarDayEvent* event;

    if (lua_isnumber(L, 1) && lua_isnumber(L, 2) && lua_isnumber(L, 3)) {
        uint32_t offset = static_cast<int32_t>(lua_tonumber(L, 1));
        uint32_t day = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;
        uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 3)) - 1;
        event = CGCalendar::GetDayEvent(offset, day, index);

        if (!event) {
            lua_pushnil(L);
            return 1;
        }
    } else {
        event = CGCalendar::m_contextEventInfo;

        if (!event) {
            luaL_error(L, "Usage: CalendarContextEventGetCalendarType([-1.0.1], monthDay, index)");
        }
    }

    lua_pushstring(L, CGCalendar::GetCalendarTypeString(event->m_type));
    return 1;
}

// VERIFY: 1f224d8d auto
// OFFSET: 0x005BB0C0
static int32_t Script_CalendarEventRemoveInvite(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: CalendarEventRemoveInvite(index)");
        return 0;
    }

    CGCalendar::RemoveInvite(static_cast<uint32_t>(lua_tonumber(L, 1)) - 1);
    return 0;
}

// VERIFY: 3dbff87f auto
// OFFSET: 0x005BB130
static int32_t Script_CalendarEventGetStatusOptions(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: CalendarEventGetStatusOptions(index)");
        return 0;
    }

    double index = lua_tonumber(L, 1);
    CGCalendarEvent* event = CGCalendar::m_curEvent;

    if (!event) {
        return 0;
    }

    if (!event->IsModerator()) {
        CGCalendar::CalendarError("CALENDAR_ERROR_PERMISSIONS", 0);
        return 0;
    }

    int32_t count = 0;

    for (uint32_t i = 0; i < CALENDAR_STATUS::NUM_CALENDAR_STATUS_STRINGS; i++) {
        if (event->CanSetInviteStatus(static_cast<uint32_t>(index - 1), i)) {
            lua_pushinteger(L, i + 1);
            lua_pushstring(L, FrameScript_GetText(GetEventStatusString(i), -1, GENDER_NOT_APPLICABLE));
            count += 2;
        }
    }

    return count;
}

// VERIFY: cf28788c manual
// OFFSET: 0x005BB210
static int32_t Script_CalendarEventSetTitle(lua_State* L) {
    const char* title = nullptr;

    if (lua_isstring(L, 1)) {
        title = lua_tolstring(L, 1, nullptr);
    }

    if (!CGCalendar::CanEditCurrentEvent()) {
        return 0;
    }

    CGCalendar::m_curEvent->SetTitle(title);
    return 0;
}

// VERIFY: 25ceecec manual
// OFFSET: 0x005BB280
static int32_t Script_CalendarEventSetDescription(lua_State* L) {
    const char* description = nullptr;

    if (lua_isstring(L, 1)) {
        description = lua_tolstring(L, 1, nullptr);
    }

    if (!CGCalendar::CanEditCurrentEvent()) {
        return 0;
    }

    CGCalendar::m_curEvent->SetDescription(description);
    return 0;
}

// VERIFY: d21c122b manual
// OFFSET: 0x005BB2F0
static int32_t Script_CalendarEventSetType(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        return 0;
    }

    double type = lua_tonumber(L, 1);

    if (!CGCalendar::CanEditCurrentEvent()) {
        return 0;
    }

    CGCalendar::m_curEvent->SetType(static_cast<uint32_t>(type - 1));
    return 0;
}

// VERIFY: cca8fd6c manual
// OFFSET: 0x005BB380
static int32_t Script_CalendarEventSetRepeatOption(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        return 0;
    }

    double repeatOption = lua_tonumber(L, 1);

    if (!CGCalendar::CanEditCurrentEvent()) {
        return 0;
    }

    CGCalendar::m_curEvent->SetRepeatOption(static_cast<uint32_t>(repeatOption - 1));
    return 0;
}

// VERIFY: 8038ff09 manual
// OFFSET: 0x005BB410
static int32_t Script_CalendarEventSetSize(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        return 0;
    }

    double size = lua_tonumber(L, 1);

    if (!CGCalendar::CanEditCurrentEvent()) {
        return 0;
    }

    CGCalendar::m_curEvent->SetSize(static_cast<uint32_t>(size));
    return 0;
}

// VERIFY: c9bd4e1d manual
// OFFSET: 0x005BB4A0
static int32_t Script_CalendarEventSetDate(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2) || !lua_isnumber(L, 3)) {
        luaL_error(L, "Usage: CalendarEventSetDate(month, day, year)");
        return 0;
    }

    uint32_t month = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    uint32_t monthDay = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;
    uint32_t year = static_cast<uint32_t>(lua_tonumber(L, 3)) - 2000;

    if (!CGCalendar::SetEventDate(month, monthDay, year)) {
        CGCalendar::CalendarError("CALENDAR_ERROR_INVALID_DATE", 0);
    }

    return 0;
}

// VERIFY: c38beb47 auto
// OFFSET: 0x005BB5A0
static int32_t Script_CalendarEventSetTime(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: CalendarEventSetTime(hour, minute)");
        return 0;
    }

    uint32_t hour = static_cast<uint32_t>(lua_tonumber(L, 1));
    uint32_t minute = static_cast<uint32_t>(lua_tonumber(L, 2));

    if (!CGCalendar::SetEventTime(hour, minute)) {
        CGCalendar::CalendarError("CALENDAR_ERROR_INVALID_TIME", 0);
    }

    return 0;
}

// VERIFY: 81ea6cd9 manual
// OFFSET: 0x005BB650
static int32_t Script_CalendarEventSetLockoutDate(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2) || !lua_isnumber(L, 3)) {
        luaL_error(L, "Usage: CalendarEventSetLockoutDate(month, day, year)");
        return 0;
    }

    uint32_t month = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    uint32_t monthDay = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;
    uint32_t year = static_cast<uint32_t>(lua_tonumber(L, 3)) - 2000;

    if (!CGCalendar::SetEventLockoutDate(month, monthDay, year)) {
        CGCalendar::CalendarError("CALENDAR_ERROR_INVALID_DATE", 0);
    }

    return 0;
}

// VERIFY: 72d0c4f8 auto
// OFFSET: 0x005BB750
static int32_t Script_CalendarEventSetLockoutTime(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: CalendarEvenSettLockoutTime(hour, minute)");
        return 0;
    }

    uint32_t hour = static_cast<uint32_t>(lua_tonumber(L, 1));
    uint32_t minute = static_cast<uint32_t>(lua_tonumber(L, 2));

    if (!CGCalendar::SetEventLockoutTime(hour, minute)) {
        CGCalendar::CalendarError("CALENDAR_ERROR_INVALID_TIME", 0);
    }

    return 0;
}

// VERIFY: 87bf79dd auto
// OFFSET: 0x005BB800
static int32_t Script_CalendarEventSetTextureID(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: CalendarEventSetTextureID(textureIndex)");
        return 0;
    }

    CGCalendar::SetEventTextureID(static_cast<uint32_t>(lua_tonumber(L, 1)) - 1);
    return 0;
}

// VERIFY: 20d6b24e manual
// OFFSET: 0x005BB870
static int32_t Script_CalendarEventSetLocked(lua_State* L) {
    if (!CGCalendar::CanEditCurrentEvent()) {
        return 0;
    }

    CGCalendar::m_curEvent->SetFlag(CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_INVITES_LOCKED);
    return 0;
}

// VERIFY: 0d84b1df manual
// OFFSET: 0x005BB8B0
static int32_t Script_CalendarEventClearLocked(lua_State* L) {
    if (!CGCalendar::CanEditCurrentEvent()) {
        return 0;
    }

    CGCalendar::m_curEvent->ClearFlag(CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_INVITES_LOCKED);
    return 0;
}

// VERIFY: 3a4a63e9 manual
// OFFSET: 0x005BB8F0
static int32_t Script_CalendarEventSetAutoApprove(lua_State* L) {
    if (!CGCalendar::CanEditCurrentEvent()) {
        return 0;
    }

    CGCalendar::m_curEvent->SetFlag(CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_AUTO_APPROVE);
    return 0;
}

// VERIFY: b8e3ea42 manual
// OFFSET: 0x005BB930
static int32_t Script_CalendarEventClearAutoApprove(lua_State* L) {
    if (!CGCalendar::CanEditCurrentEvent()) {
        return 0;
    }

    CGCalendar::m_curEvent->ClearFlag(CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_AUTO_APPROVE);
    return 0;
}

// VERIFY: beadfddc manual
// OFFSET: 0x005BB970
static int32_t Script_CalendarEventGetTextures(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: CalendarEventGetTextures(eventType)");
        return 0;
    }

    double type = lua_tonumber(L, 1);
    uint32_t list;

    // Lua event types are 1-based.
    if (type == CALENDAR_TYPE_DUNGEON + 1) {
        list = 0;
    } else if (type == CALENDAR_TYPE_RAID + 1) {
        list = 1;
    } else {
        return 0;
    }

    TSFixedArray<int32_t>* textures = &s_eventTextures[list];
    uint32_t count = textures->Count();

    if (!count) {
        return 0;
    }

    lua_checkstack(L, 4 * count);

    for (uint32_t i = 0; i < count; i++) {
        LfgDungeonsRec* dungeon = g_lfgDungeonsDB.GetRecord(textures->m_data[i]);

        if (dungeon) {
            lua_pushstring(L, dungeon->m_name);
            lua_pushstring(L, dungeon->m_textureFilename);
            lua_pushinteger(L, dungeon->m_expansionLevel);
            MapDifficultyRec* difficulty;

            if (type == CALENDAR_TYPE_RAID + 1 && (difficulty = GetMapDifficultyEntryByMapIdAndDifficulty(dungeon->m_mapID, dungeon->m_difficulty, nullptr))) {
                lua_pushstring(L, FrameScript_GetText(difficulty->m_difficultystring, -1, GENDER_NOT_APPLICABLE));
            } else {
                lua_pushstring(L, "");
            }
        } else {
            lua_pushstring(L, "");
            lua_pushstring(L, "");
            lua_pushinteger(L, -1);
            lua_pushstring(L, "");
        }
    }

    return 4 * count;
}

// VERIFY: 38118389 auto
// OFFSET: 0x005BBB00
static int32_t Script_CalendarEventGetSelectedInvite(lua_State* L) {
    if (CGCalendar::m_curEvent) {
        lua_pushinteger(L, CGCalendar::m_curEvent->GetSelectedInviteIndex() + 1);
    } else {
        lua_pushinteger(L, 0);
    }

    return 1;
}

// VERIFY: a3403abe auto
// OFFSET: 0x005BCC70
static int32_t Script_CalendarAddEvent(lua_State* L) {
    if ((unk_BD09AC && unk_BD09AC->m_intValue) || CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_CALENDAR_EVENT)) {
        CGCalendar::AddEvent();
    }

    return 0;
}

// VERIFY: c17b27f8 auto
// OFFSET: 0x005BCCA0
static int32_t Script_CalendarNewEvent(lua_State* L) {
    CGCalendar::CreatePlayerEvent();
    return 0;
}

// VERIFY: d26ce326 auto
// OFFSET: 0x005BCCB0
static int32_t Script_CalendarMassInviteGuild(lua_State* L) {
    if (!lua_isnumber(L, 1) && !lua_isnumber(L, 2) && !lua_isnumber(L, 3)) {
        luaL_error(L, "Usage: CalendarMassInviteGuild(minLevel, maxLevel, minRank)");
        return 0;
    }

    uint32_t minLevel = static_cast<int32_t>(lua_tonumber(L, 1));
    uint32_t maxLevel = static_cast<int32_t>(lua_tonumber(L, 2));
    uint32_t minRank = static_cast<uint32_t>(lua_tonumber(L, 3)) - 1;
    CGCalendar::GuildFilter(minLevel, maxLevel, minRank);
    return 0;
}

// VERIFY: d59cfbfe auto
// OFFSET: 0x005BCD80
static int32_t Script_CalendarNewGuildAnnouncement(lua_State* L) {
    CGCalendar::CreateGuildAnnouncement();
    return 0;
}

// VERIFY: 0cbef7d1 auto
// OFFSET: 0x005BCD90
static int32_t Script_CalendarNewGuildEvent(lua_State* L) {
    CGCalendar::CreateGuildEvent();
    return 0;
}

// VERIFY: cfd24fb4 auto
// OFFSET: 0x005BCE60
static int32_t Script_CalendarMassInviteArenaTeam(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: CalendarNewArenaTeamEvent(index)");
        return 0;
    }

    CGCalendar::ArenaTeam(static_cast<uint32_t>(lua_tonumber(L, 1)) - 1);
    return 0;
}

// VERIFY: a049e522 auto
// OFFSET: 0x005BCED0
static int32_t Script_CalendarUpdateEvent(lua_State* L) {
    if ((unk_BD09AC && unk_BD09AC->m_intValue) || CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_CALENDAR_EVENT)) {
        CGCalendar::UpdateEvent();
    }

    return 0;
}

// VERIFY: 49208bb9 auto
// OFFSET: 0x005BCF00
static int32_t Script_CalendarEventInvite(lua_State* L) {
    const char* name = lua_tolstring(L, 1, nullptr);

    if (name) {
        CGCalendar::Invite(name);
    }

    return 0;
}

// VERIFY: 758a8bea manual
// OFFSET: 0x005BCF30
static int32_t Script_CalendarContextInviteTentative(lua_State* L) {
    CalendarDayEvent* event;

    if (lua_isnumber(L, 1) && lua_isnumber(L, 2) && lua_isnumber(L, 3)) {
        uint32_t offset = static_cast<int32_t>(lua_tonumber(L, 1));
        uint32_t day = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;
        uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 3)) - 1;
        event = CGCalendar::GetDayEvent(offset, day, index);

        if (!event) {
            return 0;
        }
    } else {
        event = CGCalendar::m_contextEventInfo;

        if (!event) {
            luaL_error(L, "Usage: Script_CalendarContextInviteTentative([-1.0.1], monthDay, index)");
            return 0;
        }
    }

    if (IsSignUpInvite(event)) {
        CGCalendar::ContextMenuEventSignUp(event, 1);
    } else {
        CGCalendar::ContextMenuInviteRSVP(event, 8);
    }

    return 0;
}

// VERIFY: ff942296 manual
// OFFSET: 0x005BD040
static int32_t Script_CalendarContextInviteRemove(lua_State* L) {
    CalendarDayEvent* event;

    if (lua_isnumber(L, 1) && lua_isnumber(L, 2) && lua_isnumber(L, 3)) {
        uint32_t offset = static_cast<int32_t>(lua_tonumber(L, 1));
        uint32_t day = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;
        uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 3)) - 1;
        event = CGCalendar::GetDayEvent(offset, day, index);

        if (!event) {
            return 0;
        }
    } else {
        event = CGCalendar::m_contextEventInfo;

        if (!event) {
            luaL_error(L, "Usage: CalendarContextInviteRemove([-1.0.1], monthDay, index)");
            return 0;
        }
    }

    if (event->m_type & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_PLAYER_OR_GUILD_EVENT_MASK) {
        CGCalendar::ContextMenuInviteRemove(event);
    }

    return 0;
}

// VERIFY: 40eb314d manual
// OFFSET: 0x005BD130
static int32_t Script_CalendarContextEventSignUp(lua_State* L) {
    CalendarDayEvent* event;

    if (lua_isnumber(L, 1) && lua_isnumber(L, 2) && lua_isnumber(L, 3)) {
        uint32_t offset = static_cast<int32_t>(lua_tonumber(L, 1));
        uint32_t day = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;
        uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 3)) - 1;
        event = CGCalendar::GetDayEvent(offset, day, index);

        if (!event) {
            return 0;
        }
    } else {
        event = CGCalendar::m_contextEventInfo;

        if (!event) {
            luaL_error(L, "Usage: CalendarContextEventSignUp([-1.0.1], monthDay, index)");
            return 0;
        }
    }

    if (event->m_type & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_GUILD_EVENT) {
        CGCalendar::ContextMenuEventSignUp(event, 0);
    }

    return 0;
}

// VERIFY: 117fedbb manual
// OFFSET: 0x005BD220
static int32_t Script_CalendarContextEventRemove(lua_State* L) {
    CalendarDayEvent* event;

    if (lua_isnumber(L, 1) && lua_isnumber(L, 2) && lua_isnumber(L, 3)) {
        uint32_t offset = static_cast<int32_t>(lua_tonumber(L, 1));
        uint32_t day = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;
        uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 3)) - 1;
        event = CGCalendar::GetDayEvent(offset, day, index);

        if (!event) {
            return 0;
        }
    } else {
        event = CGCalendar::m_contextEventInfo;

        if (!event) {
            luaL_error(L, "Usage: Script_CalendarContextEventRemove([-1.0.1], monthDay, index)");
            return 0;
        }
    }

    bool allowed = (event->m_type & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_GUILD_MASK) ? CGGuildInfo::CanEditGuildEvent() : (event->m_flags & (CALENDAR_DAY_EVENT_FLAGS::CALENDAR_DAY_FLAG_MODERATOR | CALENDAR_DAY_EVENT_FLAGS::CALENDAR_DAY_FLAG_CREATOR)) != 0;

    if (!allowed) {
        CGCalendar::CalendarError("CALENDAR_ERROR_PERMISSIONS", 0);
        return 0;
    }

    CGCalendar::ContextMenuEventRemove(event);
    return 0;
}

// VERIFY: 5ba74e47 manual
// OFFSET: 0x005BD340
static int32_t Script_CalendarContextEventCopy(lua_State* L) {
    CalendarDayEvent* event;

    if (lua_isnumber(L, 1) && lua_isnumber(L, 2) && lua_isnumber(L, 3)) {
        uint32_t offset = static_cast<int32_t>(lua_tonumber(L, 1));
        uint32_t day = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;
        uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 3)) - 1;
        event = CGCalendar::GetDayEvent(offset, day, index);

        if (!event) {
            return 0;
        }
    } else {
        event = CGCalendar::m_contextEventInfo;

        if (!event) {
            luaL_error(L, "Usage: Script_CalendarContextEventCopy([-1.0.1], monthDay, index)");
            return 0;
        }
    }

    bool allowed = (event->m_type & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_GUILD_MASK) ? CGGuildInfo::CanEditGuildEvent() : (event->m_flags & (CALENDAR_DAY_EVENT_FLAGS::CALENDAR_DAY_FLAG_MODERATOR | CALENDAR_DAY_EVENT_FLAGS::CALENDAR_DAY_FLAG_CREATOR)) != 0;

    if (!allowed) {
        CGCalendar::CalendarError("CALENDAR_ERROR_PERMISSIONS", 0);
        return 0;
    }

    CGCalendar::ContextMenuEventCopy(event);
    return 0;
}

// VERIFY: 69d55813 auto
// OFFSET: 0x005BD460
static int32_t Script_CalendarContextEventPaste(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: Script_CalendarContextEventPaste([-1.0.1], monthDay)");
        return 0;
    }

    int32_t offset = static_cast<int32_t>(lua_tonumber(L, 1));
    uint32_t day = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;
    CGCalendar::ContextMenuEventPaste(offset, day);
    return 0;
}

// VERIFY: 4eace431 manual
// OFFSET: 0x005BD4F0
static int32_t Script_CalendarContextEventCanComplain(lua_State* L) {
    CalendarDayEvent* event;

    if (lua_isnumber(L, 1) && lua_isnumber(L, 2) && lua_isnumber(L, 3)) {
        uint32_t offset = static_cast<int32_t>(lua_tonumber(L, 1));
        uint32_t day = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;
        uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 3)) - 1;
        event = CGCalendar::GetDayEvent(offset, day, index);
    } else {
        event = CGCalendar::m_contextEventInfo;

        if (!event) {
            luaL_error(L, "Usage: CalendarContextEventCanComplain([-1.0.1], monthDay, index)");
            return 0;
        }
    }

    if (CGCalendar::m_actionPending || !CGCalendar::CanComplainAboutEvent(event)) {
        lua_pushboolean(L, 0);
    } else {
        lua_pushboolean(L, 1);
    }

    return 1;
}

// VERIFY: 084e34b8 manual
// OFFSET: 0x005BD600
static int32_t Script_CalendarContextEventComplain(lua_State* L) {
    CalendarDayEvent* event;

    if (lua_isnumber(L, 1) && lua_isnumber(L, 2) && lua_isnumber(L, 3)) {
        uint32_t offset = static_cast<int32_t>(lua_tonumber(L, 1));
        uint32_t day = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;
        uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 3)) - 1;
        event = CGCalendar::GetDayEvent(offset, day, index);
    } else {
        event = CGCalendar::m_contextEventInfo;

        if (!event) {
            luaL_error(L, "Usage: CalendarContextEventComplain([-1.0.1], monthDay, index)");
            return 0;
        }
    }

    CGCalendar::Complain(event);
    return 0;
}

// VERIFY: 0adb7ecc manual
// OFFSET: 0x005BD6E0
static int32_t Script_CalendarEventAvailable(lua_State* L) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (player && !CGCalendar::m_actionPending && CGCalendar::m_curEvent && (!(CGCalendar::m_curEvent->m_flags & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_GUILD_EVENT) || CGCalendar::m_curEvent->m_guildID != player->m_player->playerGuildid)) {
        if (CGCalendar::m_curEvent->InviteRSVP(1)) {
            CGCalendar::SetActionPending(1);
        }
    }

    return 0;
}

// VERIFY: 2d764a19 auto
// OFFSET: 0x005BD750
static int32_t Script_CalendarEventTentative(lua_State* L) {
    CGCalendar::InviteRSVP(8);
    return 0;
}

// VERIFY: 5ef72a73 manual
// OFFSET: 0x005BD760
static int32_t Script_CalendarEventDecline(lua_State* L) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (player && !CGCalendar::m_actionPending && CGCalendar::m_curEvent && (!(CGCalendar::m_curEvent->m_flags & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_GUILD_EVENT) || CGCalendar::m_curEvent->m_guildID != player->m_player->playerGuildid)) {
        if (CGCalendar::m_curEvent->InviteRSVP(2)) {
            CGCalendar::SetActionPending(1);
        }
    }

    return 0;
}

// VERIFY: 3c288e81 auto
// OFFSET: 0x005BD7D0
static int32_t Script_CalendarEventSignUp(lua_State* L) {
    CGCalendar::EventSignUp();
    return 0;
}

// VERIFY: 08db3b12 auto
// OFFSET: 0x005BD7E0
static int32_t Script_OpenCalendar(lua_State* L) {
    if (!CGCalendar::m_openedCalendar) {
        CGCalendar::GetCalendar();
    }

    return 0;
}

// VERIFY: df735662 manual
// OFFSET: 0x005BD8A0
static int32_t Script_CalendarGetEventInfo(lua_State* L) {
    CGCalendarEvent* event = CGCalendar::m_curEvent;

    if (!event) {
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushstring(L, "");

        for (uint32_t i = 0; i < 16; i++) {
            lua_pushnumber(L, 0.0);
        }

        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        lua_pushstring(L, "");
        return 25;
    }

    char title[128];
    SStrCopy(title, event->m_title, STORM_MAX_STR);
    ProfanityFilter(title, false, false);
    lua_pushstring(L, title);
    char description[1024];
    SStrCopy(description, event->m_description, STORM_MAX_STR);
    ProfanityFilter(description, false, false);
    lua_pushstring(L, description);
    WOWGUID key = WOWGUID();
    NameCache* creator = g_nameDBCache.GetRecord(event->m_creatorGUID.m_guid, key, NameCacheCallback, nullptr, false);
    lua_pushstring(L, creator ? creator->m_name : "");
    lua_pushnumber(L, static_cast<int32_t>(event->m_type + 1));
    lua_pushnumber(L, static_cast<int32_t>(event->m_repeatOption + 1));
    lua_pushnumber(L, event->m_maxSize);
    lua_pushnumber(L, CGCalendar::GetTextureIndex(event->m_type, event->m_textureID) + 1);
    lua_pushnumber(L, event->m_date.m_weekDay + 1);
    lua_pushnumber(L, event->m_date.m_month + 1);
    lua_pushnumber(L, event->m_date.m_monthDay + 1);
    lua_pushnumber(L, event->m_date.m_year + 2000);
    lua_pushnumber(L, event->m_date.m_hour);
    lua_pushnumber(L, event->m_date.m_minute);
    lua_pushnumber(L, event->m_lockoutDate.m_weekDay + 1);
    lua_pushnumber(L, event->m_lockoutDate.m_month + 1);
    lua_pushnumber(L, event->m_lockoutDate.m_monthDay + 1);
    lua_pushnumber(L, event->m_lockoutDate.m_year + 2000);
    lua_pushnumber(L, event->m_lockoutDate.m_hour);
    lua_pushnumber(L, event->m_lockoutDate.m_minute);

    if (event->m_flags & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_INVITES_LOCKED) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    if (event->m_flags & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_AUTO_APPROVE) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    if (CGCalendar::HasPendingInvite(event->m_eventID)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    EventInviteInfo* invite = event->GetInvite(ClntObjMgrGetActivePlayer());

    if (invite) {
        lua_pushnumber(L, invite->m_status + 1);
        lua_pushnumber(L, invite->m_inviteType + 1);
    } else if (event->m_flags & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_GUILD_EVENT) {
        lua_pushnumber(L, CALENDAR_STATUS_NOT_SIGNEDUP + 1);
        lua_pushnumber(L, CALENDAR_INVITE_TYPE_GUILD + 1);
    } else {
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
    }

    lua_pushstring(L, CGCalendar::GetCalendarTypeString(event->m_flags));
    return 25;
}

// VERIFY: fed5193b auto
// OFFSET: 0x005BDD90
static int32_t Script_CalendarEventHasPendingInvite(lua_State* L) {
    if (CGCalendar::m_curEvent) {
        lua_pushboolean(L, CGCalendar::HasPendingInvite(CGCalendar::m_curEvent->m_eventID));
    } else {
        lua_pushboolean(L, 0);
    }

    return 1;
}

// VERIFY: a3de76cf manual
// OFFSET: 0x005C0FB0
static void PushDayEventTexture(lua_State* L, CalendarDayEvent* event) {
    const char* texture = "";

    if (event) {
        if (event->m_type & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_HOLIDAY) {
            DYNAMICHOLIDAYHASH* dynamic = s_dynamicHolidays.Ptr(static_cast<uint32_t>(event->m_eventID), HASHKEY_NONE());

            if (dynamic) {
                lua_pushstring(L, dynamic->m_textureFileName);
                return;
            }

            HolidaysRec* holiday = g_holidaysDB.GetRecord(static_cast<int32_t>(event->m_eventID));

            if (holiday) {
                lua_pushstring(L, holiday->m_textureFileName);
                return;
            }
        } else if ((event->m_type & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_SORT_PRIORITY_MASK) && event->m_textureID >= 0) {
            LfgDungeonsRec* dungeon = g_lfgDungeonsDB.GetRecord(event->m_textureID);

            if (dungeon) {
                texture = dungeon->m_textureFilename;
            }
        }
    }

    lua_pushstring(L, texture);
}

// VERIFY: 67f9a0da manual
// OFFSET: 0x005C1070
static int32_t Script_CalendarGetDayEvent(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2) || !lua_isnumber(L, 3)) {
        luaL_error(L, "Usage: CalendarGetDayEvent([-1.0.1], monthDay, index)");
        return 0;
    }

    uint32_t offset = static_cast<int32_t>(lua_tonumber(L, 1));
    uint32_t day = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;
    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 3)) - 1;
    CalendarDayEvent* event = CGCalendar::GetDayEvent(offset, day, index);

    if (!event) {
        lua_pushnil(L);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        lua_pushstring(L, "");
        lua_pushstring(L, "");
        lua_pushnumber(L, 0.0);
        lua_pushstring(L, "");
        lua_pushstring(L, "");
        lua_pushnumber(L, 0.0);
        lua_pushstring(L, "");
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        lua_pushstring(L, "");
        return 15;
    }

    WowTime start;
    WowTime::WowDecodeTime(event->m_startTime, &start);

    if (event->m_type & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_HOLIDAY) {
        lua_pushstring(L, GetHolidayName(static_cast<int32_t>(event->m_eventID)));
    } else if (event->m_type & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_RAID_MASK) {
        MapRec* map = g_mapDB.GetRecord(event->m_holidayID);

        if (map) {
            lua_pushstring(L, map->m_MapName_lang);
        } else {
            lua_pushstring(L, "");
        }
    } else {
        char title[128];
        SStrCopy(title, event->m_title, STORM_MAX_STR);
        ProfanityFilter(title, false, false);
        lua_pushstring(L, title);
    }

    lua_pushnumber(L, start.m_hour);
    lua_pushnumber(L, start.m_minute);
    lua_pushstring(L, CGCalendar::GetCalendarTypeString(event->m_type));
    lua_pushstring(L, GetSequenceLabel(event->m_type, event->m_sequenceIndex, event->m_sequenceLength));
    lua_pushnumber(L, event->m_eventType + 1);
    PushDayEventTexture(L, event);
    lua_pushstring(L, GetInviteRoleLabel(event->m_flags));
    lua_pushnumber(L, event->m_inviteStatus + 1);
    WOWGUID key = WOWGUID();
    NameCache* creator = g_nameDBCache.GetRecord(event->m_creatorGUID.m_guid, key, NameCacheCallback, nullptr, false);
    lua_pushstring(L, creator ? creator->m_name : "");
    lua_pushnumber(L, (event->m_type & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_RAID_MASK) ? static_cast<int32_t>(event->m_endTime + 1) : 0.0);
    lua_pushnumber(L, IsSignUpInvite(event) + 1);
    lua_pushnumber(L, event->m_sequenceIndex + 1);
    lua_pushnumber(L, event->m_sequenceLength);
    MapDifficultyRec* difficulty;

    if (!(event->m_type & CALENDAR_EVENT_FLAGS::CALENDAR_EVENT_FLAG_RAID_MASK) || !(difficulty = GetMapDifficultyEntryByMapIdAndDifficulty(event->m_holidayID, event->m_endTime, nullptr))) {
        lua_pushstring(L, "");
        return 15;
    }

    lua_pushstring(L, FrameScript_GetText(difficulty->m_difficultystring, -1, GENDER_NOT_APPLICABLE));
    return 15;
}

// VERIFY: a260d7b8 manual
// OFFSET: 0x005C1480
static int32_t Script_CalendarGetHolidayInfo(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2) || !lua_isnumber(L, 3)) {
        luaL_error(L, "Usage: CalendarGetHolidayInfo([-1,0,1], monthDay, index)");
        return 0;
    }

    uint32_t offset = static_cast<int32_t>(lua_tonumber(L, 1));
    uint32_t day = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;
    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 3)) - 1;
    CalendarDayEvent* event = CGCalendar::GetDayEvent(offset, day, index);
    const char* name;
    const char* description;

    if (!event || !(name = GetHolidayName(static_cast<int32_t>(event->m_eventID)), description = GetHolidayDescription(static_cast<int32_t>(event->m_eventID)), name) || !description) {
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
        return 3;
    }

    lua_pushstring(L, name);
    lua_pushstring(L, description);
    const char* texture = "";
    DYNAMICHOLIDAYHASH* dynamic = CalendarGetHolidayInfo(static_cast<int32_t>(event->m_eventID));

    if (dynamic) {
        texture = dynamic->m_textureFileName;
    } else {
        HolidaysRec* holiday = g_holidaysDB.GetRecord(static_cast<int32_t>(event->m_eventID));

        if (holiday) {
            texture = holiday->m_textureFileName;
        }
    }

    lua_pushstring(L, texture);
    return 3;
}

// STATIC: 0x00AD0030
static FrameScript_Method s_ScriptFunctions[] = {
    { "CalendarGetMonthNames", &Script_CalendarGetMonthNames },
    { "CalendarGetWeekdayNames", &Script_CalendarGetWeekdayNames },
    { "CalendarGetDate", &Script_CalendarGetDate },
    { "CalendarGetMinDate", &Script_CalendarGetMinDate },
    { "CalendarGetMaxDate", &Script_CalendarGetMaxDate },
    { "CalendarGetMinHistoryDate", &Script_CalendarGetMinHistoryDate },
    { "CalendarGetMaxCreateDate", &Script_CalendarGetMaxCreateDate },
    { "CalendarGetMonth", &Script_CalendarGetMonth },
    { "CalendarGetAbsMonth", &Script_CalendarGetAbsMonth },
    { "CalendarSetMonth", &Script_CalendarSetMonth },
    { "CalendarSetAbsMonth", &Script_CalendarSetAbsMonth },
    { "CalendarGetNumDayEvents", &Script_CalendarGetNumDayEvents },
    { "CalendarGetDayEvent", &Script_CalendarGetDayEvent },
    { "CalendarGetDayEventSequenceInfo", &Script_CalendarGetDayEventSequenceInfo },
    { "CalendarGetFirstPendingInvite", &Script_CalendarGetFirstPendingInvite },
    { "CalendarOpenEvent", &Script_CalendarOpenEvent },
    { "CalendarGetEventIndex", &Script_CalendarGetEventIndex },
    { "CalendarCloseEvent", &Script_CalendarCloseEvent },
    { "CalendarGetEventInfo", &Script_CalendarGetEventInfo },
    { "CalendarGetHolidayInfo", &Script_CalendarGetHolidayInfo },
    { "CalendarGetRaidInfo", &Script_CalendarGetRaidInfo },
    { "CalendarGetNumPendingInvites", &Script_CalendarGetNumPendingInvites },
    { "CalendarEventGetNumInvites", &Script_CalendarEventGetNumInvites },
    { "CalendarEventGetInvite", &Script_CalendarEventGetInvite },
    { "CalendarEventGetInviteResponseTime", &Script_CalendarEventGetInviteResponseTime },
    { "CalendarAddEvent", &Script_CalendarAddEvent },
    { "CalendarNewEvent", &Script_CalendarNewEvent },
    { "CalendarMassInviteGuild", &Script_CalendarMassInviteGuild },
    { "CalendarMassInviteArenaTeam", &Script_CalendarMassInviteArenaTeam },
    { "CalendarNewGuildAnnouncement", &Script_CalendarNewGuildAnnouncement },
    { "CalendarNewGuildEvent", &Script_CalendarNewGuildEvent },
    { "CalendarDefaultGuildFilter", &Script_CalendarDefaultGuildFilter },
    { "CalendarUpdateEvent", &Script_CalendarUpdateEvent },
    { "CalendarRemoveEvent", &Script_CalendarRemoveEvent },
    { "CalendarEventSelectInvite", &Script_CalendarEventSelectInvite },
    { "CalendarEventGetSelectedInvite", &Script_CalendarEventGetSelectedInvite },
    { "CalendarContextSelectEvent", &Script_CalendarContextSelectEvent },
    { "CalendarContextDeselectEvent", &Script_CalendarContextDeselectEvent },
    { "CalendarContextGetEventIndex", &Script_CalendarContextGetEventIndex },
    { "CalendarContextInviteIsPending", &Script_CalendarContextInviteIsPending },
    { "CalendarContextInviteModeratorStatus", &Script_CalendarContextInviteModeratorStatus },
    { "CalendarContextInviteStatus", &Script_CalendarContextInviteStatus },
    { "CalendarContextInviteType", &Script_CalendarContextInviteType },
    { "CalendarContextInviteAvailable", &Script_CalendarContextInviteAvailable },
    { "CalendarContextInviteTentative", &Script_CalendarContextInviteTentative },
    { "CalendarContextInviteDecline", &Script_CalendarContextInviteDecline },
    { "CalendarContextInviteRemove", &Script_CalendarContextInviteRemove },
    { "CalendarContextEventSignUp", &Script_CalendarContextEventSignUp },
    { "CalendarContextEventRemove", &Script_CalendarContextEventRemove },
    { "CalendarContextEventCopy", &Script_CalendarContextEventCopy },
    { "CalendarContextEventPaste", &Script_CalendarContextEventPaste },
    { "CalendarContextEventClipboard", &Script_CalendarContextEventClipboard },
    { "CalendarContextEventCanComplain", &Script_CalendarContextEventCanComplain },
    { "CalendarContextEventComplain", &Script_CalendarContextEventComplain },
    { "CalendarContextEventCanEdit", &Script_CalendarContextEventCanEdit },
    { "CalendarContextEventGetCalendarType", &Script_CalendarContextEventGetCalendarType },
    { "CalendarEventInvite", &Script_CalendarEventInvite },
    { "CalendarEventRemoveInvite", &Script_CalendarEventRemoveInvite },
    { "CalendarEventAvailable", &Script_CalendarEventAvailable },
    { "CalendarEventTentative", &Script_CalendarEventTentative },
    { "CalendarEventDecline", &Script_CalendarEventDecline },
    { "CalendarEventSignUp", &Script_CalendarEventSignUp },
    { "CalendarEventSortInvites", &Script_CalendarEventSortInvites },
    { "CalendarEventGetInviteSortCriterion", &Script_CalendarEventGetInviteSortCriterion },
    { "CalendarEventGetStatusOptions", &Script_CalendarEventGetStatusOptions },
    { "CalendarEventSetStatus", &Script_CalendarEventSetStatus },
    { "CalendarEventSetModerator", &Script_CalendarEventSetModerator },
    { "CalendarEventClearModerator", &Script_CalendarEventClearModerator },
    { "CalendarEventCanModerate", &Script_CalendarEventCanModerate },
    { "CalendarEventIsModerator", &Script_CalendarEventIsModerator },
    { "CalendarEventGetTypes", &Script_CalendarEventGetTypes },
    { "CalendarEventGetRepeatOptions", &Script_CalendarEventGetRepeatOptions },
    { "CalendarEventSetTitle", &Script_CalendarEventSetTitle },
    { "CalendarEventSetDescription", &Script_CalendarEventSetDescription },
    { "CalendarEventSetType", &Script_CalendarEventSetType },
    { "CalendarEventSetRepeatOption", &Script_CalendarEventSetRepeatOption },
    { "CalendarEventSetSize", &Script_CalendarEventSetSize },
    { "CalendarEventSetDate", &Script_CalendarEventSetDate },
    { "CalendarEventSetTime", &Script_CalendarEventSetTime },
    { "CalendarEventSetLockoutDate", &Script_CalendarEventSetLockoutDate },
    { "CalendarEventSetLockoutTime", &Script_CalendarEventSetLockoutTime },
    { "CalendarEventSetTextureID", &Script_CalendarEventSetTextureID },
    { "CalendarEventSetLocked", &Script_CalendarEventSetLocked },
    { "CalendarEventClearLocked", &Script_CalendarEventClearLocked },
    { "CalendarEventSetAutoApprove", &Script_CalendarEventSetAutoApprove },
    { "CalendarEventClearAutoApprove", &Script_CalendarEventClearAutoApprove },
    { "CalendarEventGetTextures", &Script_CalendarEventGetTextures },
    { "CalendarEventHasPendingInvite", &Script_CalendarEventHasPendingInvite },
    { "CalendarEventHaveSettingsChanged", &Script_CalendarEventHaveSettingsChanged },
    { "CalendarEventCanEdit", &Script_CalendarEventCanEdit },
    { "CalendarEventGetCalendarType", &Script_CalendarEventGetCalendarType },
    { "CalendarCanSendInvite", &Script_CalendarCanSendInvite },
    { "CalendarCanAddEvent", &Script_CalendarCanAddEvent },
    { "CalendarIsActionPending", &Script_CalendarIsActionPending },
    { "OpenCalendar", &Script_OpenCalendar },
};

// VERIFY: 70bc33d7 auto
// OFFSET: 0x005B8C30
void CalendarRegisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_RegisterFunction(s_ScriptFunctions[i].name, s_ScriptFunctions[i].method);
    }
}

// VERIFY: e4c5acbe auto
// OFFSET: 0x005B8C60
void CalendarUnregisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_UnregisterFunction(s_ScriptFunctions[i].name);
    }
}
