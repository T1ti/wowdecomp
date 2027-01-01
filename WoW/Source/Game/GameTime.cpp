#include "GameTime.h"
#include "Engine/Source/Os/TimeManager.h"
#include "Engine/Source/Storm/H/storm.h"

static const float MAXMINUTES_PER_SECOND = 60.0f;

// STATIC: 0x00D37F98
CGameTime g_clientGameTime;

// VERIFY: c77f987f auto
// OFFSET: 0x0076CFF0
float CGameTime::GameTimeGetDayProgression() {
    uint32_t elapsed;

    if (this->m_running) {
        OsGetAsyncTimeMs();
        elapsed = OsGetAsyncTimeMs() - this->m_lastTickMs;
    } else {
        elapsed = 0;
    }

    float minutes = elapsed * TIME_SECONDS_PER_MILLISECOND_FLOAT * this->m_minutesPerSecond + this->m_baseMinuteOfDay;

    while (minutes > 1440.0f) {
        minutes -= 1440.0f;
    }

    return minutes * (1.0f / 1440.0f);
}

// VERIFY: c5dfac8a manual
// OFFSET: 0x0076CFA0
float CGameTime::GameTimeSetMinutesPerSecond(float minutesPerSecond) {
    float old = this->m_minutesPerSecond;

    if (minutesPerSecond < 1.0f / 60.0f) {
        this->m_minutesPerSecond = 1.0f / 60.0f;
    } else if (minutesPerSecond > MAXMINUTES_PER_SECOND) {
        this->m_minutesPerSecond = MAXMINUTES_PER_SECOND;
    } else {
        this->m_minutesPerSecond = minutesPerSecond;
    }

    return old;
}

// VERIFY: ad8714a6 auto
// OFFSET: 0x0076D600
CGameTime::CGameTime() {
    this->m_minutesPerSecond = 1.0f / 60.0f;
    this->m_gameMinutesThisTick = 0.0f;
    this->unused_0020 = 0;
    this->m_baseMinuteOfDay = 0.0f;
    this->m_minuteOffset = 0;
    this->unused_0048 = 0.0f;
    this->m_dayOffset = 0;
    this->unused_004C = 0.0f;
    this->m_minuteTicks = 0;
    this->m_elapsedMinutes = 0;
    this->m_lastTickMs = 0;
    this->m_running = 0;
}

// VERIFY: d1c1b754 auto
// OFFSET: 0x004C9850
bool CGameTime::IsDaytime() {
    CGameTime time;
    time.SetHourAndMinutes(this->GetHourAndMinutes());
    time.SetDate(0, 0, 0);

    uint32_t value;
    WowTime end;
    WowTime::WowEncodeTime(value, 0, 21, -1, -1, -1, -1, 0);
    WowTime::WowDecodeTime(value, &end);
    end.m_tzHours = 0;

    WowTime start;
    WowTime::WowEncodeTime(value, 30, 5, -1, -1, -1, -1, 0);
    WowTime::WowDecodeTime(value, &start);
    start.m_tzHours = 0;

    return time.InRange(start, end);
}

// VERIFY: 7db0b0c3 manual
// OFFSET: 0x0076D650
void CGameTime::UpdateTimeStamps(int32_t minutes) {
    HASHKEY_NONE key;
    TIMESTAMPSTRUCT* stamp = this->m_timeStamps.Ptr(minutes, key);

    if (!stamp) {
        return;
    }

    GAMETIMECBSTRUCT* curr = stamp->callbacks.Head();

    while (curr) {
        GAMETIMECBSTRUCT* next = stamp->callbacks.Next(curr);
        STORM_ASSERT(curr->m_callback); // 12213: "curr->callback"
        curr->m_callback(this, curr->m_param);
        curr = next;
    }
}

// VERIFY: eef716d6 manual
// OFFSET: 0x0076D740
void CGameTime::TickMinute() {
    int32_t minutes = (this->GetHourAndMinutes() + 1) % 1440;
    this->SetHourAndMinutes(minutes);

    if (!minutes) {
        this->AddDays(1, false);
    }

    this->m_minuteTicks++;
    this->UpdateTimeStamps(minutes);
    this->m_lastTickMs = OsGetAsyncTimeMs();
    this->m_running = 1;
    this->m_baseMinuteOfDay = minutes + this->m_gameMinutesThisTick;
}

// VERIFY: 71f0267b manual
// OFFSET: 0x0076D810
void CGameTime::GameTimeSetTime(const WowTime& time, bool tick) {
    WowTime newTime = time;

    if (this->m_minuteOffset) {
        int32_t minutes = newTime.GetHourAndMinutes() + this->m_minuteOffset;
        newTime.SetHourAndMinutes(minutes < 0 ? minutes + 1440 : minutes % 1440);
    }

    if (this->m_dayOffset) {
        newTime.AddDays(this->m_dayOffset, false);
    }

    newTime.m_tzHours = time.m_tzHours;
    *static_cast<WowTime*>(this) = newTime;

    if (!tick) {
        return;
    }

    if (this->m_minute) {
        this->m_minute--;
    } else {
        this->m_minute = 59;

        if (this->m_hour) {
            this->m_hour--;
        } else {
            this->m_hour = 23;
            this->AddDays(-1, false);
        }
    }

    this->TickMinute();
}

// VERIFY: b37d545d manual
// OFFSET: 0x0076D900
void CGameTime::GameTimeUpdate(float elapsedSeconds) {
    this->m_gameMinutesThisTick = this->m_minutesPerSecond * elapsedSeconds + this->m_gameMinutesThisTick;
    STORM_ASSERT(m_gameMinutesThisTick >= 0.0f);

    if (this->m_elapsedMinutes && this->m_gameMinutesThisTick >= 1.0f) {
        uint32_t minutes = static_cast<uint32_t>(this->m_gameMinutesThisTick);

        if (this->m_elapsedMinutes < minutes) {
            minutes = this->m_elapsedMinutes;
        }

        this->m_elapsedMinutes -= minutes;
        this->m_gameMinutesThisTick -= minutes;
    }

    while (this->m_gameMinutesThisTick >= 1.0f) {
        this->m_gameMinutesThisTick -= 1.0f;
        this->TickMinute();
    }
}

// VERIFY: 5022ff80 manual
// OFFSET: 0x0076D9A0
void CGameTime::GameTimeSync(const WowTime& time, bool force) {
    WowTime biasTime = time;

    if (this->m_minuteOffset) {
        int32_t minutes = biasTime.GetHourAndMinutes() + this->m_minuteOffset;
        biasTime.SetHourAndMinutes(minutes < 0 ? minutes + 1440 : minutes % 1440);
    }

    if (this->m_dayOffset) {
        biasTime.AddDays(this->m_dayOffset, false);
    }

    int32_t days = biasTime.GetDaysSinceEpoch() - this->GetDaysSinceEpoch();
    int32_t delta = (1440 * days - this->GetHourAndMinutes() + biasTime.GetHourAndMinutes()) % 1440;
    int32_t behind;

    if (force || delta > 0) {
        if (delta > 1) {
            char newString[1024];
            char currentString[1024];
            const char* newText = WowTime::WowGetTimeString(&biasTime, newString, sizeof(newString));
            const char* currentText = WowTime::WowGetTimeString(this, currentString, sizeof(currentString));
            DebugLog(0x10, "GameTimeSync: skipping forwards %d game minutes, (current = %s, newtime = %s)", delta, currentText, newText);
        }

        for (; delta > 0; delta--) {
            this->TickMinute();
        }

        behind = 0;
    } else {
        behind = -delta;
    }

    biasTime.m_tzHours = time.m_tzHours;
    *static_cast<WowTime*>(this) = biasTime;

    if (!behind) {
        return;
    }

    this->m_elapsedMinutes += behind;

    for (int32_t i = behind; i > 0; i--) {
        this->TickMinute();
    }

    DebugLog(0x10, "GameTimeSync: delta=%d, differential=%d, HoursAndMinutes=%d", 0, this->m_elapsedMinutes, this->GetHourAndMinutes());
}

// VERIFY: 580cfeb5 manual
// OFFSET: 0x0076D1D0
void __stdcall CGameTime::GameTimeUnregisterCallback(GAMETIMECBSTRUCT* callback) {
    callback->m_link.Unlink();
    delete callback;
}

// VERIFY: d53477cf manual
// OFFSET: 0x0076DB30
GAMETIMECBSTRUCT* CGameTime::GameTimeRegisterCallback(const WowTime* time, void (__stdcall* callback)(CGameTime* time, void* param), void* param) {
    if (!callback) {
        DebugValidate("callback");
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return nullptr;
    }

    if (time->m_hour < 0 || time->m_minute < 0) {
        return nullptr;
    }

    int32_t minutes = time->GetHourAndMinutes();
    HASHKEY_NONE key;
    TIMESTAMPSTRUCT* stamp = this->m_timeStamps.Ptr(minutes, key);

    if (!stamp) {
        stamp = this->m_timeStamps.New(minutes, key, 0, 0);
    }

    GAMETIMECBSTRUCT* node = stamp->callbacks.NewNode(TSLIST_LINK_BEFORE, 0, 0);
    node->m_param = param;
    node->m_callback = callback;
    return node;
}

// VERIFY: 6e0cf24b manual
// OFFSET: 0x004C9730
TIMESTAMPSTRUCT::~TIMESTAMPSTRUCT() {
    this->callbacks.Clear();
}
