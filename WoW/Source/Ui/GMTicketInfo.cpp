#include "GMTicketInfo.h"
#include "Engine/Source/Base/CDataStore.h"
#include "WoW/Source/Net/Types.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/ClientServices.h"
#include <cstring>
#include "Engine/Source/FrameScript/FrameScript.h"
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Source/Ui/GameUI.h"
#include "WoW/Source/Ui/Types.h"
#include <ctime>
#include <malloc.h>
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/Ui/ChatFrame.h"
#include <cstdint>
#include "Engine/Source/FrameScript/FrameScript_Object.h"
#include "Engine/Source/lua-5.1/src/lauxlib.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include "WoW/Source/Ui/GMSurveyInfo.h"
#include "GMSurveyInfo.h"
#include "WoW/Source/Client.h"
#include "WoW/Source/DB/DBClient/DBClient.h"

// STATIC: 0x00C1E8D0
int32_t CGGMTicketInfo::m_ticketID;

// STATIC: 0x00C1E8D4
int32_t CGGMTicketInfo::m_responseID;

// VERIFY: 681f5140 auto
// OFFSET: 0x005AC160
void CGGMTicketInfo::EnterWorld() {
    CGGMTicketInfo::m_ticketID = 0;
    CGGMTicketInfo::m_responseID = 0;
}

// VERIFY: a180cc26 auto
// OFFSET: 0x005AD600
void CGGMTicketInfo::InitializeGame() {
    ClientServices::SetMessageHandler(SMSG_GM_TICKET_CREATE, Packet_Group_5, nullptr);
    ClientServices::SetMessageHandler(SMSG_GM_TICKET_UPDATE_TEXT, Packet_Group_5, nullptr);
    ClientServices::SetMessageHandler(SMSG_GM_TICKET_GET_TICKET, Packet_Group_5, nullptr);
    ClientServices::SetMessageHandler(SMSG_GM_TICKET_DELETE_TICKET, Packet_Group_5, nullptr);
    ClientServices::SetMessageHandler(SMSG_GMRESPONSE_DB_ERROR, Packet_Group_5, nullptr);
    ClientServices::SetMessageHandler(SMSG_GMRESPONSE_RECEIVED, Packet_Group_5, nullptr);
    ClientServices::SetMessageHandler(SMSG_GMRESPONSE_STATUS_UPDATE, Packet_Group_5, nullptr);
    ClientServices::SetMessageHandler(SMSG_GM_TICKET_STATUS_UPDATE, Packet_Group_5, nullptr);
}

// VERIFY: bc332241 auto
// OFFSET: 0x005AC170
static BOOL IsTicketTextValid(const char* text) {
    if (SStrLenUTF8(text) > 500) {
        CGGameUI::DisplayError(ERR_TICKET_TEXT_TOO_LONG);
        return 0;
    }

    char token[2000];
    const char* string = text;
    SStrTokenize(&string, token, sizeof(token), " \t\r\n", nullptr);

    if (!token[0]) {
        CGGameUI::DisplayError(ERR_TICKET_NO_TEXT);
        return 0;
    }

    return 1;
}

// VERIFY: 5d46286a manual
// OFFSET: 0x005AC8F0
void CGGMTicketInfo::CreateTicket(const char* text, BOOL needResponse, uint32_t moreHelp) {
    if (moreHelp) {
        if (!CGGMTicketInfo::m_responseID) {
            return;
        }
    } else if (CGGMTicketInfo::m_ticketID) {
        return;
    }

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player || !IsTicketTextValid(text)) {
        return;
    }

    C3Vector position = player->GetPosition();
    int32_t continent = CGPlayer_C::GetNewContinentID();
    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_GM_TICKET_CREATE));
    msg.Put(static_cast<uint32_t>(continent));
    msg.Put(position.x);
    msg.Put(position.y);
    msg.Put(position.z);
    msg.PutString(text);
    msg.Put(static_cast<uint32_t>(needResponse ? 17 : 1));
    msg.Put(static_cast<uint8_t>(moreHelp != 0));
    uint32_t lines = 0;
    char* chat = static_cast<char*>(SMemAlloc(180000, __FILE__, __LINE__, 0));
    *chat = '\0';

    for (int32_t i = 0; i < 60; i++) {
        ChatRecord* record = GetChatRecord(i);

        if (record && record->m_description[0]) {
            SStrPack(chat, record->m_description, 180000);
            SStrPack(chat, "\n", 180000);
            lines++;
        }
    }

    msg.Put(lines);
    uint32_t now = static_cast<uint32_t>(::time(nullptr));

    for (int32_t i = 0; i < 60; i++) {
        ChatRecord* record = GetChatRecord(i);

        if (record && record->m_description[0]) {
            msg.Put(now - record->m_time);
        }
    }

    if (strlen(chat)) {
        uint32_t length = static_cast<uint32_t>(strlen(chat)) + 1;
        uint32_t size = length / 1000 + length + 13;
        uint8_t* compressed = static_cast<uint8_t*>(alloca(size));
        int32_t res = zlib_compress(compressed, &size, reinterpret_cast<uint8_t*>(chat), length, -1);
        STORM_ASSERT(res == 0);
        msg.Put(length);
        msg.PutData(compressed, size);
    } else {
        msg.Put(static_cast<uint32_t>(0));
    }

    SMemFree(chat, "delete[]", -1, 0);
    msg.Finalize();
    ClientServices::Send2(&msg);
}

// VERIFY: b82c7923 manual
// OFFSET: 0x005ACB50
void SendGMTicketUpdateText(const char* text) {
    if (!CGGMTicketInfo::m_ticketID || CGGMTicketInfo::m_responseID || !IsTicketTextValid(text)) {
        return;
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_GM_TICKET_UPDATE_TEXT));
    msg.PutString(text);
    msg.Finalize();
    ClientServices::Send2(&msg);
}

// VERIFY: bbb7574f manual
// OFFSET: 0x005ACC60
void SendGMTicketDeleteTicket() {
    if (!CGGMTicketInfo::m_ticketID || CGGMTicketInfo::m_responseID) {
        return;
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_GM_TICKET_DELETE_TICKET));
    msg.Finalize();
    ClientServices::Send2(&msg);
}

// VERIFY: 3a43cbfe manual
// OFFSET: 0x005ACCE0
void SendGMResponseResolve() {
    if (!CGGMTicketInfo::m_responseID) {
        return;
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_GM_TICKET_RESPONSE_RESOLVE));
    msg.Finalize();
    ClientServices::Send2(&msg);
}

// VERIFY: f9216848 manual
// OFFSET: 0x005ACF30
void CGGMReportLag::Submit(int32_t type) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player) {
        return;
    }

    C3Vector position = player->GetPosition();
    int32_t continent = CGPlayer_C::GetNewContinentID();
    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_GM_LAG_REPORT));
    msg.Put(static_cast<uint32_t>(type - 1));
    msg.Put(static_cast<uint32_t>(continent));
    msg.Put(position.x);
    msg.Put(position.y);
    msg.Put(position.z);
    msg.Finalize();
    ClientServices::Send2(&msg);
}

// VERIFY: 4c103e06 manual
// OFFSET: 0x005ACBF0
void SendGetTicketOpcode() {
    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_GM_TICKET_GET_TICKET));
    msg.Finalize();
    ClientServices::Send2(&msg);
}

// VERIFY: 96fb670a manual
// OFFSET: 0x005AD240
int32_t Packet_Group_5(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    switch (msgId) {
        case SMSG_GM_TICKET_CREATE:
        case SMSG_GM_TICKET_UPDATE_TEXT: {
            GM_TICKET_RESPONSE result;
            msg->Get(reinterpret_cast<uint32_t&>(result));

            switch (result) {
                case GM_TICKET_RESPONSE_ALREADY_EXISTS:
                    CGGameUI::DisplayError(ERR_TICKET_ALREADY_EXISTS);
                    break;

                case GM_TICKET_RESPONSE_CREATED:
                case GM_TICKET_RESPONSE_UPDATED:
                    SendGetTicketOpcode();
                    break;

                case GM_TICKET_RESPONSE_CREATE_ERROR:
                    CGGameUI::DisplayError(ERR_TICKET_CREATE_ERROR);
                    break;

                case GM_TICKET_RESPONSE_UPDATE_ERROR:
                    CGGameUI::DisplayError(ERR_TICKET_UPDATE_ERROR);
                    break;
            }

            break;
        }

        case SMSG_GM_TICKET_GET_TICKET: {
            GM_TICKET_RESPONSE status;
            msg->Get(reinterpret_cast<uint32_t&>(status));

            if (status != GM_TICKET_RESPONSE_HAS_TICKET) {
                if (status == GM_TICKET_RESPONSE_DB_ERROR) {
                    CGGameUI::DisplayError(ERR_TICKET_DB_ERROR);
                }

                FrameScript_SignalEvent(SCRIPT_EVENT_UPDATE_TICKET, nullptr);
                break;
            }

            CGGMTicketInfo::m_responseID = 0;
            msg->Get(reinterpret_cast<uint32_t&>(CGGMTicketInfo::m_ticketID));
            char text[2000];
            msg->GetString(text, sizeof(text));
            uint8_t category;
            msg->Get(category);
            float ticketAge;
            msg->Get(ticketAge);

            if (ticketAge < 0.0f) {
                ticketAge = 0.0f;
            }

            float oldestTicketAge;
            msg->Get(oldestTicketAge);
            float lastUpdate;
            msg->Get(lastUpdate);
            uint8_t assigned;
            msg->Get(assigned);
            uint8_t opened;
            msg->Get(opened);
            FrameScript_SignalEvent(SCRIPT_EVENT_UPDATE_TICKET, "%d%s%f%f%f%d%d", category, text, ticketAge, oldestTicketAge, lastUpdate, assigned, opened);
            break;
        }

        case SMSG_GM_TICKET_DELETE_TICKET: {
            GM_TICKET_RESPONSE result;
            msg->Get(reinterpret_cast<uint32_t&>(result));

            if (result == GM_TICKET_RESPONSE_DELETED) {
                CGGMTicketInfo::m_ticketID = 0;
                CGGMTicketInfo::m_responseID = 0;
                FrameScript_SignalEvent(SCRIPT_EVENT_UPDATE_TICKET, nullptr);
            } else {
                CGGameUI::DisplayError(ERR_TICKET_DB_ERROR);
            }

            break;
        }

        case SMSG_GM_TICKET_STATUS_UPDATE: {
            GM_TICKET_STATUS status;
            msg->Get(reinterpret_cast<uint32_t&>(status));

            switch (status) {
                case GM_TICKET_STATUS_UNKNOWN_1:
                case GM_TICKET_STATUS_UNKNOWN_4:
                    SendGetTicketOpcode();
                    break;

                case GM_TICKET_STATUS_CLOSED:
                    CGGMTicketInfo::m_ticketID = 0;
                    CGGMTicketInfo::m_responseID = 0;
                    FrameScript_SignalEvent(SCRIPT_EVENT_UPDATE_TICKET, nullptr);
                    break;

                case GM_TICKET_STATUS_SURVEY:
                    CGGMTicketInfo::m_ticketID = 0;
                    CGGMTicketInfo::m_responseID = 0;
                    FrameScript_SignalEvent(SCRIPT_EVENT_GMSURVEY_DISPLAY, nullptr);
                    break;
            }

            break;
        }

        case SMSG_GMRESPONSE_DB_ERROR:
            CGGameUI::DisplayError(ERR_GMRESPONSE_DB_ERROR);
            break;

        case SMSG_GMRESPONSE_RECEIVED: {
            msg->Get(reinterpret_cast<uint32_t&>(CGGMTicketInfo::m_responseID));
            msg->Get(reinterpret_cast<uint32_t&>(CGGMTicketInfo::m_ticketID));
            char text[2000];
            msg->GetString(text, sizeof(text));
            char response[16000] = { 0 };

            for (int32_t i = 0; i < 4; i++) {
                char line[4000];
                msg->GetString(line, sizeof(line));
                SStrPack(response, line, STORM_MAX_STR);
            }

            FrameScript_SignalEvent(SCRIPT_EVENT_GMRESPONSE_RECEIVED, "%s%s", text, response);
            break;
        }

        case SMSG_GMRESPONSE_STATUS_UPDATE: {
            CGGMTicketInfo::m_ticketID = 0;
            CGGMTicketInfo::m_responseID = 0;
            uint8_t showSurvey = 0;
            msg->Get(showSurvey);

            if (showSurvey) {
                FrameScript_SignalEvent(SCRIPT_EVENT_GMSURVEY_DISPLAY, nullptr);
            } else {
                FrameScript_SignalEvent(SCRIPT_EVENT_UPDATE_TICKET, nullptr);
            }

            break;
        }
    }

    return 1;
}

// VERIFY: 0cce60c6 auto
// OFFSET: 0x005AC100
void CGGMTicketInfo::ShutdownGame() {
    ClientServices::ClearMessageHandler(SMSG_GM_TICKET_CREATE);
    ClientServices::ClearMessageHandler(SMSG_GM_TICKET_UPDATE_TEXT);
    ClientServices::ClearMessageHandler(SMSG_GM_TICKET_GET_TICKET);
    ClientServices::ClearMessageHandler(SMSG_GM_TICKET_DELETE_TICKET);
    ClientServices::ClearMessageHandler(SMSG_GMRESPONSE_DB_ERROR);
    ClientServices::ClearMessageHandler(SMSG_GMRESPONSE_RECEIVED);
    ClientServices::ClearMessageHandler(SMSG_GMRESPONSE_STATUS_UPDATE);
    ClientServices::ClearMessageHandler(SMSG_GM_TICKET_STATUS_UPDATE);
}

// VERIFY: db6a0166 auto
// OFFSET: 0x005EEB70
void CGGMTicketInfo::LeaveWorld() {
}

// STATIC: 0x00ACFAC0
static StaticConstant s_staticConstants[7] = {
    { "STATIC_CONSTANTS", 0 },
    { "Loot", 1 },
    { "AuctionHouse", 2 },
    { "Mail", 3 },
    { "Chat", 4 },
    { "Movement", 5 },
    { "Spell", 6 },
};

// VERIFY: 030dc6aa auto
// OFFSET: 0x005AC320
static int32_t Script_RegisterStaticConstants(lua_State* L) {
    if (lua_type(L, 1) != LUA_TTABLE) {
        luaL_error(L, "Usage: RegisterStaticConstants(table)");
        return 0;
    }

    for (uint32_t i = 0; i < sizeof(s_staticConstants) / sizeof(s_staticConstants[0]); i++) {
        lua_pushstring(L, s_staticConstants[i].m_name);
        lua_pushnumber(L, s_staticConstants[i].m_value);
        lua_settable(L, 1);
    }

    return 0;
}

// VERIFY: 05686244 manual
// OFFSET: 0x005AD1C0
static int32_t Script_GetGMStatus(lua_State* L) {
    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_GM_TICKET_GET_SYSTEM_STATUS));
    msg.Finalize();
    ClientServices::Send2(&msg);
    return 0;
}

// VERIFY: bddd0a67 auto
// OFFSET: 0x005AD070
static int32_t Script_GetGMTicket(lua_State* L) {
    SendGetTicketOpcode();
    return 0;
}

// VERIFY: 61961e35 manual
// OFFSET: 0x005AC390
static int32_t Script_GMSurveyAnswerSubmit(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2) || !lua_isstring(L, 3)) {
        luaL_error(L, "Usage: GMSurveyAnswerSubmit(question, rank, comment)");
        return 0;
    }

    uint32_t question = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
    int32_t rank = static_cast<int32_t>(lua_tonumber(L, 2));
    const char* comment = lua_tolstring(L, 3, nullptr);

    if (question >= MAX_SURVEY_QUESTIONS) {
        luaL_error(L, "GMSurveyAnswerSubmit: Questions limited from %d to %d", 1, MAX_SURVEY_QUESTIONS);
        return 0;
    }

    CGGMSurveyInfo::SetAnswer(question, static_cast<uint8_t>(rank), comment);
    return 0;
}

// VERIFY: 8792c123 auto
// OFFSET: 0x005AC480
static int32_t Script_GMSurveyCommentSubmit(lua_State* L) {
    if (!lua_isstring(L, 1)) {
        luaL_error(L, "Usage: GMSurveyCommentSubmit(comment)");
        return 0;
    }

    CGGMSurveyInfo::SetComment(lua_tolstring(L, 1, nullptr));
    return 0;
}

// VERIFY: e840aec2 manual
// OFFSET: 0x005AC750
static int32_t Script_GMSurveyQuestion(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GMSurveyGetQuestion(index)");
        return 0;
    }

    uint32_t index = static_cast<int32_t>(lua_tonumber(L, 1));
    const char* question;

    if (index >= 1 && index <= MAX_SURVEY_QUESTIONS && (question = CGGMSurveyInfo::GetQuestion(index))) {
        lua_pushstring(L, question);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: f8da87e2 manual
// OFFSET: 0x005AC7D0
static int32_t Script_GMSurveyAnswer(lua_State* L) {
    if (!lua_isnumber(L, 1) && !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: GMSurveyGetAnswer(questionIndex, answerIndex)");
        return 0;
    }

    uint32_t index = static_cast<int32_t>(lua_tonumber(L, 1));
    double answerIndex = lua_tonumber(L, 2);
    const char* answer;

    if (index >= 1 && index <= MAX_SURVEY_QUESTIONS && (answer = CGGMSurveyInfo::GetAnswer(index, static_cast<int32_t>(answerIndex)))) {
        lua_pushstring(L, answer);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: ea936260 manual
// OFFSET: 0x005AC870
static int32_t Script_GMSurveyNumAnswers(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GMSurveyGetNumAnswers(questionIndex)");
        return 0;
    }

    int32_t count = 0;
    uint32_t index = static_cast<int32_t>(lua_tonumber(L, 1));

    if (index >= 1 && index <= MAX_SURVEY_QUESTIONS) {
        count = CGGMSurveyInfo::GetNumAnswers(index);
    }

    lua_pushnumber(L, count);
    return 1;
}

// VERIFY: ebaa1e68 auto
// OFFSET: 0x005AD020
static int32_t Script_GMReportLag(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GMReportLag(number)");
        return 0;
    }

    CGGMReportLag::Submit(static_cast<int32_t>(lua_tonumber(L, 1)));
    return 0;
}

// VERIFY: e36f68e8 auto
// OFFSET: 0x005AD080
static int32_t Script_NewGMTicket(lua_State* L) {
    if (!lua_isstring(L, 1) || lua_type(L, 2) != LUA_TBOOLEAN) {
        luaL_error(L, "Usage: NewGMTicket(ticketDescription, needResponse)");
        return 0;
    }

    if (CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_GM_TICKET)) {
        const char* text = lua_tolstring(L, 1, nullptr);
        CGGMTicketInfo::CreateTicket(text, lua_toboolean(L, 2), 0);
    }

    return 0;
}

// VERIFY: a547b787 auto
// OFFSET: 0x005AD0F0
static int32_t Script_UpdateGMTicket(lua_State* L) {
    if (!lua_isstring(L, 1)) {
        luaL_error(L, "Usage: UpdateGMTicket(ticketDescription)");
        return 0;
    }

    if (CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_GM_TICKET)) {
        SendGMTicketUpdateText(lua_tolstring(L, 1, nullptr));
    }

    return 0;
}

// VERIFY: d47bd341 auto
// OFFSET: 0x005AD140
static int32_t Script_DeleteGMTicket(lua_State* L) {
    SendGMTicketDeleteTicket();
    return 0;
}

// VERIFY: 438ebb53 auto
// OFFSET: 0x005AD150
static int32_t Script_GMResponseNeedMoreHelp(lua_State* L) {
    if (!lua_isstring(L, 1)) {
        luaL_error(L, "Usage: GMResponseNeedMoreHelp(newTicketDescription)");
        return 0;
    }

    if (CGGameUI::CanPerformAction(UI_ACTION::UI_ACTION_GM_TICKET)) {
        CGGMTicketInfo::CreateTicket(lua_tolstring(L, 1, nullptr), 1, 1);
    }

    return 0;
}

// VERIFY: 5ad04fb9 auto
// OFFSET: 0x005AD1B0
static int32_t Script_GMResponseResolve(lua_State* L) {
    SendGMResponseResolve();
    return 0;
}

// VERIFY: 082cae19 auto
// OFFSET: 0x005AD230
static int32_t Script_GMSurveySubmit(lua_State* L) {
    CGGMSurveyInfo::Submit();
    return 0;
}

// STATIC: 0x00ACFAF8
static FrameScript_Method s_ScriptFunctions[] = {
    { "GetGMTicket", &Script_GetGMTicket },
    { "NewGMTicket", &Script_NewGMTicket },
    { "UpdateGMTicket", &Script_UpdateGMTicket },
    { "DeleteGMTicket", &Script_DeleteGMTicket },
    { "GMResponseNeedMoreHelp", &Script_GMResponseNeedMoreHelp },
    { "GMResponseResolve", &Script_GMResponseResolve },
    { "GetGMStatus", &Script_GetGMStatus },
    { "GMSurveyQuestion", &Script_GMSurveyQuestion },
    { "GMSurveyNumAnswers", &Script_GMSurveyNumAnswers },
    { "GMSurveyAnswer", &Script_GMSurveyAnswer },
    { "GMSurveyAnswerSubmit", &Script_GMSurveyAnswerSubmit },
    { "GMSurveyCommentSubmit", &Script_GMSurveyCommentSubmit },
    { "GMSurveySubmit", &Script_GMSurveySubmit },
    { "GMReportLag", &Script_GMReportLag },
    { "RegisterStaticConstants", &Script_RegisterStaticConstants },
};

// VERIFY: 030f1972 auto
// OFFSET: 0x005AC4D0
void GMTicketInfoRegisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_RegisterFunction(s_ScriptFunctions[i].name, s_ScriptFunctions[i].method);
    }
}

// VERIFY: 1edba6c1 auto
// OFFSET: 0x005AC500
void GMTicketInfoUnregisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_UnregisterFunction(s_ScriptFunctions[i].name);
    }
}

// STATIC: 0x00C1E8C4
uint8_t CGGMSurveyInfo::m_surveyAnswers[MAX_SURVEY_QUESTIONS];

// STATIC: 0x00C1E8D8
char* CGGMSurveyInfo::m_surveyAnswerComments[MAX_SURVEY_QUESTIONS];

// STATIC: 0x00C1E900
char* CGGMSurveyInfo::m_surveyComment;

// VERIFY: 520e5a5d manual
// OFFSET: 0x005AC530
const char* CGGMSurveyInfo::GetQuestion(uint32_t index) {
    if (index < 1 || index > 10) {
        return nullptr;
    }

    GMSurveyCurrentSurveyRec* current = g_gmSurveyCurrentSurveyDB.GetRecord(s_locale);
    GMSurveySurveysRec* survey = g_gmSurveySurveysDB.GetRecord(current ? current->m_gmsurveyID : 0);

    if (!survey) {
        return nullptr;
    }

    int32_t questionId = survey->m_questionIds[index - 1];

    if (questionId <= 0) {
        return nullptr;
    }

    GMSurveyQuestionsRec* question = g_gmSurveyQuestionsDB.GetRecord(questionId);
    return question ? question->m_question : nullptr;
}

// VERIFY: 5721e142 manual
// OFFSET: 0x005AC5B0
const char* CGGMSurveyInfo::GetAnswer(uint32_t index, int32_t answer) {
    if (index < 1 || index > 10) {
        return nullptr;
    }

    GMSurveyCurrentSurveyRec* current = g_gmSurveyCurrentSurveyDB.GetRecord(s_locale);
    GMSurveySurveysRec* survey = g_gmSurveySurveysDB.GetRecord(current ? current->m_gmsurveyID : 0);

    if (!survey) {
        return nullptr;
    }

    int32_t questionId = survey->m_questionIds[index - 1];

    if (questionId <= 0 || !g_gmSurveyQuestionsDB.GetRecord(questionId)) {
        return nullptr;
    }

    for (int32_t i = 0; i < g_gmSurveyAnswersDB.GetNumRecords(); i++) {
        GMSurveyAnswersRec* rec = g_gmSurveyAnswersDB.GetRecordByIndex(i);

        if (rec && rec->m_gmsurveyQuestionID == questionId && rec->m_sortIndex == answer - 1) {
            return rec->m_answer;
        }
    }

    return nullptr;
}

// VERIFY: a6ffe8f6 manual
// OFFSET: 0x005AC680
int32_t CGGMSurveyInfo::GetNumAnswers(uint32_t index) {
    if (index < 1 || index > 10) {
        return 0;
    }

    GMSurveyCurrentSurveyRec* current = g_gmSurveyCurrentSurveyDB.GetRecord(s_locale);

    if (!g_gmSurveySurveysDB.GetRecord(current ? current->m_gmsurveyID : 0)) {
        return 0;
    }

    if (static_cast<int32_t>(index - 1) <= 0 || !g_gmSurveyQuestionsDB.GetRecord(index - 1)) {
        return 0;
    }

    int32_t count = 0;

    for (int32_t i = 0; i < g_gmSurveyAnswersDB.GetNumRecords(); i++) {
        GMSurveyAnswersRec* rec = g_gmSurveyAnswersDB.GetRecord(i);

        if (rec && rec->m_gmsurveyQuestionID == static_cast<int32_t>(index - 1)) {
            count++;
        }
    }

    return count;
}

// VERIFY: 1157a9a0 manual
// OFFSET: 0x005ACD50
void CGGMSurveyInfo::Submit() {
    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_GM_SURVEY_SUBMIT));
    GMSurveyCurrentSurveyRec* current = g_gmSurveyCurrentSurveyDB.GetRecord(s_locale);
    msg.Put(static_cast<uint32_t>(current ? current->m_gmsurveyID : 0));

    for (uint32_t i = 0; i < NUM_GM_SURVEY_QUESTIONS; i++) {
        GMSurveyCurrentSurveyRec* currentSurvey = g_gmSurveyCurrentSurveyDB.GetRecord(s_locale);
        GMSurveySurveysRec* survey = g_gmSurveySurveysDB.GetRecord(currentSurvey ? currentSurvey->m_gmsurveyID : 0);
        int32_t questionId = survey ? survey->m_questionIds[i] : 0;
        msg.Put(static_cast<uint32_t>(questionId));

        if (!questionId) {
            break;
        }

        msg.Put(CGGMSurveyInfo::m_surveyAnswers[i]);
        msg.PutString(CGGMSurveyInfo::m_surveyAnswerComments[i] ? CGGMSurveyInfo::m_surveyAnswerComments[i] : "");
    }

    msg.PutString(CGGMSurveyInfo::m_surveyComment ? CGGMSurveyInfo::m_surveyComment : "");
    msg.Finalize();
    ClientServices::Send2(&msg);
    CGGMSurveyInfo::FreeAnswers();
}

// OFFSET: 0x005EEB70
// Empty in 3.3.5. Class and name inferred from the order of CGGameUI::EnterWorld's calls (name inferred).
void CGGMSurveyInfo::EnterWorld() {
}

// VERIFY: cd4c7b4d auto
// OFFSET: 0x005EEB70
void CGGMSurveyInfo::InitializeGame() {
}

// VERIFY: 849050ba manual
// OFFSET: 0x005AC1F0
void CGGMSurveyInfo::FreeAnswers() {
    for (uint32_t i = 0; i < MAX_SURVEY_QUESTIONS; i++) {
        CGGMSurveyInfo::m_surveyAnswers[i] = 0;

        if (CGGMSurveyInfo::m_surveyAnswerComments[i]) {
            SMemFree(CGGMSurveyInfo::m_surveyAnswerComments[i], __FILE__, __LINE__, 0);
        }

        CGGMSurveyInfo::m_surveyAnswerComments[i] = nullptr;
    }

    if (CGGMSurveyInfo::m_surveyComment) {
        SMemFree(CGGMSurveyInfo::m_surveyComment, __FILE__, __LINE__, 0);
    }

    CGGMSurveyInfo::m_surveyComment = nullptr;
}

// VERIFY: 281b645f manual
// OFFSET: 0x005AC260
void CGGMSurveyInfo::SetAnswer(uint32_t index, uint8_t answer, const char* comment) {
    if (index > 9) {
        return;
    }

    CGGMSurveyInfo::m_surveyAnswers[index] = answer;

    if (CGGMSurveyInfo::m_surveyAnswerComments[index]) {
        SMemFree(CGGMSurveyInfo::m_surveyAnswerComments[index], __FILE__, __LINE__, 0);
    }

    CGGMSurveyInfo::m_surveyAnswerComments[index] = nullptr;

    if (comment && *comment) {
        CGGMSurveyInfo::m_surveyAnswerComments[index] = SStrDupA(comment, __FILE__, __LINE__);
    }
}

// VERIFY: 8239d7e7 manual
// OFFSET: 0x005AC2D0
void CGGMSurveyInfo::SetComment(const char* comment) {
    if (CGGMSurveyInfo::m_surveyComment) {
        SMemFree(CGGMSurveyInfo::m_surveyComment, __FILE__, __LINE__, 0);
    }

    CGGMSurveyInfo::m_surveyComment = nullptr;

    if (comment && *comment) {
        CGGMSurveyInfo::m_surveyComment = SStrDupA(comment, __FILE__, __LINE__);
    }
}

// VERIFY: df97a125 auto
// OFFSET: 0x005AC520
void CGGMSurveyInfo::ShutdownGame() {
    CGGMSurveyInfo::FreeAnswers();
}
