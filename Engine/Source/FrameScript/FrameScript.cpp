#include <cmath>
#include <cstdint>
#include <cstring>
#include <malloc.h>
#include "Engine/Source/FrameScript/FrameScript.h"
#include "Engine/Source/FrameScript/FrameScript_Object.h"
#include "Engine/Source/Base/Status.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "Engine/Source/Os/TimeManager.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Storm/Source/MD5.h"
#include "Engine/Source/lua-5.1/src/lauxlib.h"
#include "Engine/Source/lua-5.1/src/lmemPool.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include "Engine/Source/lua-5.1/src/lualib.h"
#include <ctime>

// STATIC: 0x00D3F780
double s_scriptTimeDivisor;

// STATIC: 0x00D3F788
static void* s_mempool;

// STATIC: 0x00D3F78C
static lua_State* s_context;

// STATIC: 0x00D3F790
static int64_t s_scriptTimeUsed;

// STATIC: 0x00D3F798
static int32_t s_scriptProfileEnabled;

// STATIC: 0x00D3F79C
int32_t s_inErrorHandler;

// STATIC: 0x00D3F7A0
static PLURAL_RULE s_pluralRule;

// STATIC: 0x00D3F7A8
TSHashTable<FrameScript_EventObject, HASHKEY_CONSTSTRI> s_scriptEventsHash;

// STATIC: 0x00D3F7D0
static TSFixedArray<FrameScript_EventObject*> s_scriptEvents;

// STATIC: 0x00D3F7E0
static char s_printIndent[128];

// STATIC: 0x00D3F860
static char s_printBuffer[1024];

// STATIC: 0x00D3FC60
static char s_packIndent[128];

// STATIC: 0x00AF576C
int32_t s_errorHandlerRef = -1;

// STATIC: 0x00AF5770
int32_t s_errorHandlerFunc = -1;

// STATIC: 0x00AF5774
static int32_t s_recursiveTableHash = -1;

// STATIC: 0x00AF577C
static const char* s_savedVariablesTaint = "SavedVariables";

// STATIC: 0x00AF57F0
static const char* s_compatLua =
    "-------------------------------------------------------------------\n"
    "-- Table library\n"
    "local tab = table\n"
    "foreach = tab.foreach\n"
    "foreachi = tab.foreachi\n"
    "getn = tab.getn\n"
    "tinsert = tab.insert\n"
    "tremove = tab.remove\n"
    "sort = tab.sort\n"
    "wipe = tab.wipe\n"
    "\n"
    "-------------------------------------------------------------------\n"
    "-- math library\n"
    "local math = math\n"
    "abs = math.abs\n"
    "acos = function (x) return math.deg(math.acos(x)) end\n"
    "asin = function (x) return math.deg(math.asin(x)) end\n"
    "atan = function (x) return math.deg(math.atan(x)) end\n"
    "atan2 = function (x,y) return math.deg(math.atan2(x,y)) end\n"
    "ceil = math.ceil\n"
    "cos = function (x) return math.cos(math.rad(x)) end\n"
    "deg = math.deg\n"
    "exp = math.exp\n"
    "floor = math.floor\n"
    "frexp = math.frexp\n"
    "ldexp = math.ldexp\n"
    "log = math.log\n"
    "log10 = math.log10\n"
    "max = math.max\n"
    "min = math.min\n"
    "mod = math.fmod\n"
    "PI = math.pi\n"
    "--??? pow = math.pow\n"
    "rad = math.rad\n"
    "random = math.random\n"
    "--randomseed = math.randomseed\n"
    "sin = function (x) return math.sin(math.rad(x)) end\n"
    "sqrt = math.sqrt\n"
    "tan = function (x) return math.tan(math.rad(x)) end\n"
    "\n"
    "-------------------------------------------------------------------\n"
    "-- string library\n"
    "local str = string\n"
    "strbyte = str.byte\n"
    "strchar = str.char\n"
    "strfind = str.find\n"
    "format = str.format\n"
    "gmatch = str.gmatch\n"
    "gsub = str.gsub\n"
    "strlen = str.len\n"
    "strlower = str.lower\n"
    "strmatch = str.match\n"
    "strrep = str.rep\n"
    "strrev = str.reverse\n"
    "strsub = str.sub\n"
    "strupper = str.upper\n"
    "-------------------------------------------------------------------\n"
    "-- Add custom string functions to the string table\n"
    "str.trim = strtrim\n"
    "str.split = strsplit\n"
    "str.join = strjoin\n"
    "str.replace = strreplace\n";

// STATIC: 0x00AF57F4
static char s_argName[6] = "arg0";

// VERIFY: 6f7f711d manual
// OFFSET: 0x00816770
static BOOL IsNotFinite(double value) {
    return !std::isfinite(value);
}

// VERIFY: de8150e2 manual
// OFFSET: 0x00817050
int32_t FrameScript_HookWrapper(lua_State* L) {
    int32_t top = lua_gettop(L);

    for (int32_t i = 0; i < top; i++) {
        lua_pushvalue(L, i + 1);
    }

    lua_pushvalue(L, lua_upvalueindex(1));
    lua_insert(L, top + 1);
    lua_call(L, top, LUA_MULTRET);

    int32_t results = lua_gettop(L) - top;

    for (int32_t i = 0; i < results; i++) {
        lua_insert(L, 1);
    }

    ++lua_taintexpected;
    const char* taint = lua_tainted;

    lua_pushvalue(L, lua_upvalueindex(2));
    lua_insert(L, results + 1);
    lua_rawgeti(L, LUA_REGISTRYINDEX, s_errorHandlerRef);
    lua_insert(L, results + 1);

    if (lua_pcall(L, top, 0, results + 1)) {
        lua_pop(L, 2);
    } else {
        lua_pop(L, 1);
    }

    if (lua_taintexpected && !lua_taintedclosure) {
        lua_tainted = taint;
    }

    if (--lua_taintexpected <= 0) {
        lua_taintexpected = 0;
    }

    return results;
}

// VERIFY: c8513d96 auto
// OFFSET: 0x00817CE0
void FrameScript_MemoryCleanup() {
    lua_gc(s_context, LUA_GCRESTART, 0);
}

// VERIFY: 4e8fafd6 auto
// OFFSET: 0x00817D00
void FrameScript_SetPluralRule(PLURAL_RULE rule) {
    s_pluralRule = rule;
}

// VERIFY: 57567097 manual
// OFFSET: 0x00817D10
uint32_t FrameScript_GetPluralIndex(int32_t count) {
    switch (s_pluralRule) {
        case PLURAL_RULE_0:
            return count != 1;

        case PLURAL_RULE_1:
            return count > 1;

        case PLURAL_RULE_2:
            if (count % 100 >= 11 && count % 100 <= 14) {
                return 2;
            }

            if (count % 10 == 1) {
                return 0;
            }

            if (count % 10 >= 2 && count % 10 <= 4) {
                return 1;
            }

            return 2;

        default:
            STORM_ASSERT(!"Unhandled purality rule!");
            return 0;
    }
}

// VERIFY: 33168677 auto
// OFFSET: 0x00817DA0
void SetDecimalConversion(int32_t convert) {
    lua_setdecimalconversion(convert);
}

// VERIFY: fc5212d7 auto
// OFFSET: 0x00817DB0
lua_State* FrameScript_GetContext() {
    return s_context;
}

// VERIFY: 02c71ffb auto
// OFFSET: 0x00817DC0
int32_t FrameScript_GetTotalMemoryUsed() {
    return lua_gc(s_context, LUA_GCCOUNT, 0);
}

// VERIFY: 8190783d auto
// OFFSET: 0x00817DE0
const char* FrameScript_GetCurrentObject(lua_State* L, int32_t level) {
    lua_Debug ar;

    if (!lua_getstack(L, level, &ar)) {
        return nullptr;
    }

    lua_getinfo(L, "Sln", &ar);

    if ((*ar.source != '*' && SStrCmp(ar.namewhat, "method", STORM_MAX_STR)) || !lua_getlocal(L, &ar, 1)) {
        return nullptr;
    }

    if (lua_type(L, -1) == LUA_TTABLE) {
        lua_rawgeti(L, -1, 0);
        FrameScript_Object* object = static_cast<FrameScript_Object*>(lua_touserdata(L, -1));
        lua_pop(L, 1);

        if (object) {
            const char* name = object->GetName();
            lua_pop(L, 1);

            return name ? name : "<unnamed>";
        }
    }

    lua_pop(L, 1);

    return nullptr;
}

// VERIFY: 5c5c781d auto
// OFFSET: 0x00817EE0
char* FrameScript_GetCurrentFunction(lua_State* L, char* buffer, uint32_t bufferLen) {
    lua_Debug ar;
    memset(&ar, 0, sizeof(ar));

    if (lua_getstack(L, 0, &ar)) {
        lua_getinfo(L, "n", &ar);
    }

    if (ar.name) {
        const char* object = FrameScript_GetCurrentObject(L, 0);

        if (object) {
            SStrPrintf(buffer, bufferLen, "%s:%s", object, ar.name);
        } else {
            SStrPrintf(buffer, bufferLen, "%s", ar.name);
        }
    } else {
        SStrCopy(buffer, "UNKNOWN", bufferLen);
    }

    return buffer;
}

// VERIFY: f3afc104 auto
// OFFSET: 0x00817F90
void FrameScript_RegisterFunction(const char* name, lua_CFunction function) {
    lua_State* L = s_context;
    lua_pushcfunction(L, function);
    lua_setglobal(L, name);
}

// VERIFY: dab106df auto
// OFFSET: 0x00817FD0
void FrameScript_UnregisterFunction(const char* name) {
    lua_State* L = s_context;
    lua_pushnil(L);
    lua_setglobal(L, name);
}

// VERIFY: bfbda437 auto
// OFFSET: 0x00818010
int32_t FrameScript_GetVariable(const char* name, const char*& value) {
    lua_State* L = s_context;
    int32_t result = 0;

    lua_pushstring(L, name);
    lua_rawget(L, LUA_GLOBALSINDEX);

    if (lua_isstring(L, -1)) {
        result = 1;
        value = lua_tostring(L, -1);
    }

    lua_pop(L, 1);

    return result;
}

// VERIFY: ffd8aefd manual
// OFFSET: 0x00818070
char* FrameScript_Sprintf(lua_State* L, int32_t index, char* buffer, uint32_t bufferLen) {
    size_t length;
    const char* format = luaL_checklstring(L, index, &length);
    const char* formatEnd = format + length;
    char* dest = buffer;
    int32_t space = bufferLen;
    int32_t arg = index;

    while (format < formatEnd && space > 1) {
        char c = *format++;

        if (c != '%') {
            *dest++ = c;
            space--;
            continue;
        }

        if (*format == '%') {
            *dest++ = '%';
            format++;
            space--;
            continue;
        }

        char spec[128];
        spec[0] = '%';

        if (*format >= '0' && *format <= '9' && format[1] == '$') {
            arg = *format + index - '1';
            format += 2;
        }

        arg++;

        const char* start = format;

        while (*format == '-' || *format == '+' || *format == ' ' || *format == '#' || *format == '0') {
            format++;
        }

        while (*format >= '0' && *format <= '9') {
            format++;
        }

        if (*format == '.') {
            format++;
        }

        if (*format == '-') {
            format++;
        }

        while (*format >= '0' && *format <= '9') {
            format++;
        }

        size_t specLength = format - start;

        if (specLength > 125) {
            luaL_error(L, "invalid format (width or precision too long)");
        }

        memcpy(spec + 1, start, specLength + 1);
        spec[specLength + 2] = '\0';

        int32_t written;

        switch (*format++) {
            case 'c':
                *dest++ = static_cast<char>(luaL_checknumber(L, arg));
                space--;
                break;

            case 'd':
            case 'i':
                written = SStrPrintf(dest, space, spec, static_cast<int32_t>(luaL_checknumber(L, arg)));

                if (written > 0) {
                    lua_convertdecimal(dest);
                    dest += written;
                    space -= written;
                }

                break;

            case 'o':
            case 'u':
            case 'x':
            case 'X':
                written = SStrPrintf(dest, space, spec, static_cast<int64_t>(luaL_checknumber(L, arg)));

                if (written > 0) {
                    dest += written;
                    space -= written;
                }

                break;

            case 'e':
            case 'E':
            case 'f':
            case 'g':
            case 'G':
                written = SStrPrintf(dest, space, spec, luaL_checknumber(L, arg));

                if (written > 0) {
                    dest += written;
                    space -= written;
                }

                break;

            case 'F':
                for (char* f = spec; *f; f++) {
                    if (*f == 'F') {
                        *f = 'f';
                    }
                }

                written = SStrPrintf(dest, space, spec, luaL_checknumber(L, arg));

                if (written > 0) {
                    lua_convertdecimal(dest);
                    dest += written;
                    space -= written;
                }

                break;

            case 's': {
                size_t stringLength;
                written = SStrPrintf(dest, space, spec, luaL_checklstring(L, arg, &stringLength));

                if (written > 0) {
                    dest += written;
                    space -= written;
                }

                break;
            }

            default:
                luaL_error(L, "invalid option in `format'");
                break;
        }
    }

    *dest = '\0';

    return buffer;
}

// VERIFY: f3b61628 manual
// OFFSET: 0x008183A0
static void PrintVariable(HOSFILE file, lua_State* L, int32_t index, int32_t depth) {
    uint32_t written;

    switch (lua_type(L, index)) {
        case LUA_TNIL:
            SStrPrintf(s_printBuffer, sizeof(s_printBuffer), "nil");
            break;

        case LUA_TBOOLEAN:
            SStrPrintf(s_printBuffer, sizeof(s_printBuffer), "%s", lua_toboolean(L, index) ? "true" : "false");
            break;

        case LUA_TNUMBER: {
            double value = lua_tonumber(L, index);

            if (std::isnan(value)) {
                SStrPrintf(s_printBuffer, sizeof(s_printBuffer), "nil --[[ nan ]]");
            } else if (IsNotFinite(value)) {
                SStrPrintf(s_printBuffer, sizeof(s_printBuffer), "nil --[[ inf ]]");
            } else {
                SStrPrintf(s_printBuffer, sizeof(s_printBuffer), "%.16g", lua_tonumber(L, index));
            }

            break;
        }

        case LUA_TSTRING: {
            size_t length;
            const char* string = luaL_checklstring(L, index, &length);
            s_printBuffer[0] = '"';
            uint32_t pos = 1;

            while (length--) {
                switch (*string) {
                    case '\0':
                        s_printBuffer[pos++] = '\\';
                        s_printBuffer[pos++] = '0';
                        s_printBuffer[pos++] = '0';
                        s_printBuffer[pos] = '0';
                        break;

                    case '\n':
                        s_printBuffer[pos++] = '\\';
                        s_printBuffer[pos] = 'n';
                        break;

                    case '\r':
                        s_printBuffer[pos++] = '\\';
                        s_printBuffer[pos] = 'r';
                        break;

                    case '"':
                    case '\\':
                        s_printBuffer[pos++] = '\\';

                    default:
                        s_printBuffer[pos] = *string;
                        break;
                }

                pos++;
                string++;

                if (pos >= sizeof(s_printBuffer) - 8) {
                    OsWriteFile(file, s_printBuffer, pos, &written);
                    pos = 0;
                }
            }

            s_printBuffer[pos] = '"';
            OsWriteFile(file, s_printBuffer, pos + 1, &written);

            return;
        }

        case LUA_TTABLE: {
            lua_checkstack(L, 3);
            lua_rawgeti(L, LUA_REGISTRYINDEX, s_recursiveTableHash);
            int32_t tableIndex = index - 1;
            lua_pushvalue(L, tableIndex);
            lua_rawget(L, -2);

            if (lua_type(L, -1) != LUA_TNIL) {
                lua_pop(L, 2);
                SStrPrintf(s_printBuffer, sizeof(s_printBuffer), "nil --[[ skipped recursive table ]]");
                OsWriteFile(file, s_printBuffer, SStrLen(s_printBuffer), &written);

                return;
            }

            lua_pop(L, 1);
            lua_pushvalue(L, tableIndex);
            lua_pushboolean(L, 1);
            lua_rawset(L, -3);
            lua_pop(L, 1);

            SStrPrintf(s_printBuffer, sizeof(s_printBuffer), "{\r\n");
            OsWriteFile(file, s_printBuffer, SStrLen(s_printBuffer), &written);

            if (depth < sizeof(s_printIndent)) {
                if (depth > 0) {
                    s_printIndent[depth - 1] = '\t';
                }

                s_printIndent[depth] = '\0';
            }

            int32_t count = lua_objlen(L, index);

            for (int32_t i = 1; i <= count; i++) {
                lua_rawgeti(L, index, i);
                SStrPrintf(s_printBuffer, sizeof(s_printBuffer), "%s", s_printIndent);
                OsWriteFile(file, s_printBuffer, SStrLen(s_printBuffer), &written);
                PrintVariable(file, L, -1, depth + 1);
                SStrPrintf(s_printBuffer, sizeof(s_printBuffer), ", -- [%d]\r\n", i);
                OsWriteFile(file, s_printBuffer, SStrLen(s_printBuffer), &written);
                lua_pop(L, 1);
            }

            lua_pushnil(L);

            while (lua_next(L, tableIndex)) {
                switch (lua_type(L, -2)) {
                    case LUA_TNUMBER: {
                        double key = lua_tonumber(L, -2);

                        if (std::isnan(key)) {
                            SStrPrintf(s_printBuffer, sizeof(s_printBuffer), "%s--[[ skipped entry with nan key ]]\r\n", s_printIndent);
                            OsWriteFile(file, s_printBuffer, SStrLen(s_printBuffer), &written);
                            lua_pop(L, 1);
                            continue;
                        }

                        if (!std::isfinite(key)) {
                            SStrPrintf(s_printBuffer, sizeof(s_printBuffer), "%s--[[ skipped entry with inf key ]]\r\n", s_printIndent);
                            OsWriteFile(file, s_printBuffer, SStrLen(s_printBuffer), &written);
                            lua_pop(L, 1);
                            continue;
                        }

                        if (count > 0) {
                            uint32_t n = static_cast<uint32_t>(key);

                            if (key > 0 && key <= count && n == key) {
                                lua_pop(L, 1);
                                continue;
                            }
                        }
                    }

                    case LUA_TNIL:
                    case LUA_TBOOLEAN:
                    case LUA_TSTRING:
                        SStrPrintf(s_printBuffer, sizeof(s_printBuffer), "%s[", s_printIndent);
                        OsWriteFile(file, s_printBuffer, SStrLen(s_printBuffer), &written);
                        PrintVariable(file, L, -2, depth + 1);
                        SStrPrintf(s_printBuffer, sizeof(s_printBuffer), "] = ");
                        OsWriteFile(file, s_printBuffer, SStrLen(s_printBuffer), &written);
                        PrintVariable(file, L, -1, depth + 1);
                        SStrPrintf(s_printBuffer, sizeof(s_printBuffer), ",\r\n");
                        OsWriteFile(file, s_printBuffer, SStrLen(s_printBuffer), &written);
                        lua_pop(L, 1);
                        break;

                    default:
                        SStrPrintf(s_printBuffer, sizeof(s_printBuffer), "%s--[[ skipped entry with %s key ]]\r\n", s_printIndent, lua_typename(L, lua_type(L, -2)));
                        OsWriteFile(file, s_printBuffer, SStrLen(s_printBuffer), &written);
                        lua_pop(L, 1);
                        break;
                }
            }

            if (depth < sizeof(s_printIndent) && depth > 0) {
                s_printIndent[depth - 1] = '\0';
            }

            SStrPrintf(s_printBuffer, sizeof(s_printBuffer), "%s}", s_printIndent);
            OsWriteFile(file, s_printBuffer, SStrLen(s_printBuffer), &written);

            lua_rawgeti(L, LUA_REGISTRYINDEX, s_recursiveTableHash);
            lua_pushvalue(L, tableIndex);
            lua_pushnil(L);
            lua_rawset(L, -3);
            lua_pop(L, 1);

            return;
        }

        case LUA_TFUNCTION: {
            lua_Debug ar;
            lua_checkstack(L, 1);
            lua_pushvalue(L, index);
            lua_getinfo(L, ">n", &ar);

            if (ar.name) {
                SStrPrintf(s_printBuffer, sizeof(s_printBuffer), "nil --[[ skipped function %s (may be aliased) ]]", ar.name);
            } else {
                SStrPrintf(s_printBuffer, sizeof(s_printBuffer), "nil --[[ skipped inline function ]]");
            }

            break;
        }

        default:
            SStrPrintf(s_printBuffer, sizeof(s_printBuffer), "nil --[[ skipped %s ]]", lua_typename(L, lua_type(L, index)));
            break;
    }

    OsWriteFile(file, s_printBuffer, SStrLen(s_printBuffer), &written);
}

// VERIFY: b1d469c4 auto
// OFFSET: 0x00818B50
int32_t FrameScript_PrintVariable(HOSFILE file, const char* name) {
    lua_State* L = s_context;

    lua_pushstring(L, name);
    lua_rawget(L, LUA_GLOBALSINDEX);
    lua_checkstack(L, 4);
    lua_rawgeti(L, LUA_REGISTRYINDEX, s_recursiveTableHash);
    lua_pushnil(L);

    while (lua_next(L, -2)) {
        lua_pop(L, 1);
        lua_pushvalue(L, -1);
        lua_pushnil(L);
        lua_rawset(L, -4);
    }

    lua_pop(L, 1);

    uint32_t written;
    OsWriteFile(file, "\r\n", 2, &written);
    OsWriteFile(file, name, SStrLen(name), &written);
    OsWriteFile(file, " = ", 3, &written);
    PrintVariable(file, L, -1, 1);
    lua_pop(L, 1);

    return 1;
}

// VERIFY: fd959c82 manual
// OFFSET: 0x00818C40
int32_t FrameScript_LoadVariables(const char* filename, CStatus* status) {
    lua_State* L = s_context;

    char chunkname[261];
    SStrPrintf(chunkname, sizeof(chunkname), "@%s", filename);

    void* data;
    uint32_t bytes;

    if (!SFile::ReadFile(nullptr, filename, &data, &bytes, 0, 1, nullptr)) {
        if (status) {
            status->Add(STATUS_ERROR, "Error loading %s", filename);
        }

        return 0;
    }

    lua_rawgeti(L, LUA_REGISTRYINDEX, s_errorHandlerRef);

    if (luaL_loadbuffer(L, static_cast<const char*>(data), bytes, chunkname)) {
        if (status) {
            status->Add(STATUS_ERROR, "%s", lua_tostring(L, -1));
        }

        if (lua_pcall(L, 1, 0, 0)) {
            lua_pop(L, 1);
        }

        SFile::Unload(data);

        return 0;
    }

    SFile::Unload(data);

    lua_newtable(L);
    lua_insert(L, -3);
    lua_pushvalue(L, -3);
    lua_setfenv(L, -2);

    lua_closuretaint = s_savedVariablesTaint;
    int32_t error = lua_pcall(L, 0, 0, -2);
    lua_closuretaint = nullptr;

    if (error) {
        if (status) {
            status->Add(STATUS_ERROR, "%s", lua_tostring(L, -1));
        }

        lua_pop(L, 3);

        return 0;
    }

    lua_pop(L, 1);
    lua_pushnil(L);

    while (lua_next(L, -2)) {
        if (lua_type(L, -2) == LUA_TSTRING) {
            lua_pushstring(L, lua_tostring(L, -2));
            lua_insert(L, -2);
            lua_rawset(L, LUA_GLOBALSINDEX);
        } else {
            lua_pop(L, 1);
        }
    }

    lua_pop(L, 1);

    return 1;
}

// VERIFY: d3ad0327 auto
// OFFSET: 0x00818E50
int32_t FrameScript_ExecuteBuffer(const char* buffer, size_t bytes, const char* bufferName, CStatus* status, const char* wrapper) {
    STORM_ASSERT(s_context);

    lua_State* L = s_context;

    lua_rawgeti(L, LUA_REGISTRYINDEX, s_errorHandlerRef);

    if (luaL_loadbuffer(L, buffer, bytes, bufferName)) {
        if (status) {
            status->Add(STATUS_ERROR, "%s", lua_tostring(L, -1));
        }

        if (lua_pcall(L, 1, 0, 0)) {
            lua_pop(L, 1);
        }

        return 0;
    }

    int32_t args = 0;

    if (wrapper) {
        lua_pushstring(L, wrapper);
        STORM_ASSERT(lua_gettop(L) >= 4);
        STORM_ASSERT((lua_type(L, (-4)) == 5));
        lua_pushvalue(L, -4);
        args = 2;
    }

    if (lua_pcall(L, args, 0, -2 - args)) {
        if (status) {
            status->Add(STATUS_ERROR, "%s", lua_tostring(L, -1));
        }

        lua_pop(L, 2);

        return 0;
    }

    lua_pop(L, 1);

    return 1;
}

// VERIFY: 82c92a71 auto
// OFFSET: 0x00818F60
int32_t FrameScript_ExecuteFile(const char* filename, const char* wrapper, MD5_CTX* md5, CStatus* status) {
    const char* path = filename;
    char normalized[260];

    if (SStrStr(filename, "..")) {
        SStrCopy(normalized, filename, sizeof(normalized));

        for (char* dots = SStrStr(normalized, ".."); dots; dots = SStrStr(normalized, "..")) {
            if (dots[-1] != '\\' && dots[-1] != '/') {
                break;
            }

            if (dots[2] != '\\' && dots[2] != '/') {
                break;
            }

            char* slash;

            for (slash = dots - 2; slash >= normalized; slash--) {
                if (*slash == '\\' || *slash == '/') {
                    break;
                }
            }

            SStrCopy(slash + 1, dots + 3, STORM_MAX_STR);
        }

        path = normalized;
    }

    char chunkname[261];
    SStrPrintf(chunkname, sizeof(chunkname), "@%s", path);

    void* data;
    uint32_t bytes;

    if (!SFile::ReadFile(nullptr, path, &data, &bytes, 0, 1, nullptr)) {
        if (status) {
            status->Add(STATUS_ERROR, "Error loading %s", path);
        }

        return 0;
    }

    if (md5) {
        MD5Update(md5, static_cast<const uint8_t*>(data), bytes);
    }

    int32_t result = FrameScript_ExecuteBuffer(static_cast<const char*>(data), bytes, chunkname, status, wrapper);
    SFile::Unload(data);

    return result;
}

// VERIFY: 950ee226 auto
// OFFSET: 0x008190C0
int32_t FrameScript_CompileFunction(const char* name, const char* wrapper, const char* body, CStatus* status) {
    lua_State* L = s_context;

    size_t size = SStrLen(wrapper) + SStrLen(body) + 1;
    char* source = static_cast<char*>(alloca(size));
    SStrPrintf(source, size, wrapper, body);

    lua_rawgeti(L, LUA_REGISTRYINDEX, s_errorHandlerRef);

    if (luaL_loadbuffer(L, source, SStrLen(source), name)) {
        if (status) {
            status->Add(STATUS_ERROR, "%s", lua_tostring(L, -1));
        }

        if (lua_pcall(L, 1, 0, 0)) {
            lua_pop(L, 1);
        }

        return -1;
    }

    if (lua_pcall(L, 0, 1, -2)) {
        if (status) {
            status->Add(STATUS_ERROR, "%s", lua_tostring(L, -1));
        }

        lua_pop(L, 2);

        return -1;
    }

    int32_t function = luaL_ref(L, LUA_REGISTRYINDEX);
    lua_pop(L, 1);

    return function;
}

// VERIFY: 631b4ce4 auto
// OFFSET: 0x008191F0
void FrameScript_ReleaseFunction(int32_t function) {
    luaL_unref(s_context, LUA_REGISTRYINDEX, function);
}

// VERIFY: c2fefd61 auto
// OFFSET: 0x00819210
void FrameScript_Execute(const char* source, const char* filename, const char* taint) {
    const char* savedTaint = lua_tainted;

    if (++lua_taintexpected && !lua_taintedclosure) {
        lua_tainted = taint;
    }

    size_t length = SStrLen(source);
    lua_State* L = s_context;

    lua_rawgeti(L, LUA_REGISTRYINDEX, s_errorHandlerRef);

    if (luaL_loadbuffer(L, source, length, filename)) {
        if (lua_pcall(L, 1, 0, 0)) {
            lua_pop(L, 1);
        }
    } else if (lua_pcall(L, 0, 0, -2)) {
        lua_pop(L, 2);
    } else {
        lua_pop(L, 1);
    }

    if (lua_taintexpected && !lua_taintedclosure) {
        lua_tainted = savedTaint;
    }

    if (--lua_taintexpected <= 0) {
        lua_taintexpected = 0;
    }
}

// VERIFY: 755df109 auto
// OFFSET: 0x008192E0
double FrameScript_GetScriptCPUUsage() {
    return s_scriptTimeUsed * s_scriptTimeDivisor;
}

// VERIFY: fa9bf256 auto
// OFFSET: 0x008192F0
int32_t FrameScript_GetErrorHandlerReference() {
    return s_errorHandlerRef;
}

// VERIFY: 1baa9ed0 auto
// OFFSET: 0x00819300
void FrameScript_PackVariable(lua_State* L, const char* name, int32_t depth, char* buffer, uint32_t bufferLen) {
    char line[1024];

    if (depth < sizeof(s_packIndent)) {
        if (depth > 0) {
            s_packIndent[depth - 1] = ' ';
        }

        s_packIndent[depth] = '\0';
    }

    switch (lua_type(L, -1)) {
        case LUA_TNIL:
            SStrPrintf(line, sizeof(line), "%s%s = nil\n", s_packIndent, name);
            SStrPack(buffer, line, bufferLen);
            break;

        case LUA_TBOOLEAN:
            SStrPrintf(line, sizeof(line), "%s%s = %s\n", s_packIndent, name, lua_toboolean(L, -1) ? "true" : "false");
            SStrPack(buffer, line, bufferLen);
            break;

        case LUA_TLIGHTUSERDATA:
        case LUA_TUSERDATA:
            SStrPrintf(line, sizeof(line), "%s%s = <userdata>\n", s_packIndent, name);
            SStrPack(buffer, line, bufferLen);
            break;

        case LUA_TNUMBER:
            SStrPrintf(line, sizeof(line), "%s%s = %s\n", s_packIndent, name, lua_tostring(L, -1));
            SStrPack(buffer, line, bufferLen);
            break;

        case LUA_TSTRING:
            SStrPrintf(line, sizeof(line), "%s%s = \"%s\"\n", s_packIndent, name, lua_tostring(L, -1));
            SStrPack(buffer, line, bufferLen);
            break;

        case LUA_TTABLE: {
            FrameScript_Object* object = nullptr;
            const char* displayName = "<table>";

            lua_rawgeti(L, -1, 0);

            if (lua_type(L, -1) == LUA_TLIGHTUSERDATA) {
                object = static_cast<FrameScript_Object*>(lua_touserdata(L, -1));
            }

            lua_pop(L, 1);

            if (object) {
                displayName = object->GetDisplayName();
            }

            SStrPrintf(line, sizeof(line), "%s%s = %s {\n", s_packIndent, name, displayName);
            SStrPack(buffer, line, bufferLen);

            if (!depth) {
                lua_pushnil(L);

                while (lua_next(L, -2)) {
                    if (lua_isnumber(L, -2)) {
                        char key[32];
                        SStrPrintf(key, sizeof(key), "%d", static_cast<int32_t>(lua_tonumber(L, -2)));
                        FrameScript_PackVariable(L, key, 1, buffer, bufferLen);
                    } else {
                        FrameScript_PackVariable(L, lua_tostring(L, -2), 1, buffer, bufferLen);
                    }

                    lua_pop(L, 1);
                }
            }

            SStrPrintf(line, sizeof(line), "%s}\n", s_packIndent);
            SStrPack(buffer, line, bufferLen);
            break;
        }

        case LUA_TFUNCTION: {
            lua_Debug ar;
            lua_pushvalue(L, -1);
            lua_getinfo(L, ">nS", &ar);

            if (ar.name) {
                SStrPrintf(line, sizeof(line), "%s%s = %s() defined %s:%d\n", s_packIndent, name, ar.name, ar.source, ar.linedefined);
            } else {
                SStrPrintf(line, sizeof(line), "%s%s = <function> defined %s:%d\n", s_packIndent, name, ar.source, ar.linedefined);
            }

            SStrPack(buffer, line, bufferLen);
            break;
        }

        default:
            SStrPrintf(line, sizeof(line), "%s%s = <%s>\n", s_packIndent, name, lua_typename(L, -1));
            SStrPack(buffer, line, bufferLen);
            break;
    }

    if (depth < sizeof(s_packIndent) && depth > 0) {
        s_packIndent[depth - 1] = '\0';
    }
}

// VERIFY: 472836ad auto
// OFFSET: 0x00819730
static int32_t FrameScript_HandleError(lua_State* L) {
    if (!lua_isstring(L, -1)) {
        lua_pushstring(L, "UNKNOWN ERROR");
        lua_insert(L, -1);
    }

    const char* message = lua_tostring(L, -1);
    const char* marker = SStrStr(message, "*:");
    const char* object = FrameScript_GetCurrentObject(L, 1);

    if (marker && object) {
        lua_pushlstring(L, message, marker - message);
        lua_pushstring(L, object);
        lua_pushstring(L, marker + 1);
        lua_concat(L, 3);
        lua_replace(L, -2);
    }

    if (s_errorHandlerFunc != -1) {
        s_inErrorHandler = 1;
        lua_rawgeti(L, LUA_REGISTRYINDEX, s_errorHandlerFunc);
        lua_insert(L, -2);
        lua_call(L, 1, 1);
        s_inErrorHandler = 0;
    }

    return 1;
}

// VERIFY: 6d24b23a auto
// OFFSET: 0x00819BB0
int32_t FrameScript_Initialize(int32_t profile) {
    STORM_ASSERT(!s_context);

    s_mempool = luaM_initPool();
    s_context = lua_newstate(luaM_reallocPool, s_mempool, profile);
    s_scriptTimeUsed = 0;
    s_scriptProfileEnabled = profile;
    s_errorHandlerFunc = -1;
    s_scriptTimeDivisor = 1000.0 / OsGetAsyncClocksPerSecond();

    lua_pushcfunction(s_context, FrameScript_HandleError);
    s_errorHandlerRef = luaL_ref(s_context, LUA_REGISTRYINDEX);

    lua_newtable(s_context);
    s_recursiveTableHash = luaL_ref(s_context, LUA_REGISTRYINDEX);

    lua_gc(s_context, LUA_GCSETPAUSE, 110);

    luaopen_base(s_context);
    lua_pop(s_context, 2);
    luaopen_string(s_context);
    lua_pop(s_context, 1);
    luaopen_table(s_context);
    lua_pop(s_context, 1);
    luaopen_math(s_context);
    lua_pop(s_context, 1);
    luaopen_bit(s_context);
    lua_pop(s_context, 1);

    luaL_register(s_context, "_G", s_extraFuncs);
    lua_pop(s_context, 1);

    FrameScript_Execute(s_compatLua, "compat.lua", nullptr);

    return 1;
}

// VERIFY: 65dd09ef manual
// OFFSET: 0x00819D40
const char* FrameScript_GetText(const char* token, int32_t count, FRAMESCRIPT_GENDER gender) {
    // STATIC: 0x00D3FCE0
    static const char* text;

    text = "";

    uint32_t plural = FrameScript_GetPluralIndex(count);
    char pluralSuffix[4];
    memset(pluralSuffix, 0, sizeof(pluralSuffix));

    if (plural >= 1 && plural <= 9) {
        pluralSuffix[0] = '_';
        pluralSuffix[1] = 'P';
        pluralSuffix[2] = '0' + plural;
        pluralSuffix[3] = '\0';
    }

    const char* genderSuffix = "";

    if (gender == GENDER_FEMALE) {
        genderSuffix = "_FEMALE";
    }

    size_t size = SStrLen(genderSuffix) + SStrLen(token) + SStrLen(pluralSuffix) + 1;
    char* name = static_cast<char*>(alloca(size));
    name[0] = '\0';

    SStrPrintf(name, size, "%s%s%s", token, pluralSuffix, genderSuffix);

    if (!FrameScript_GetVariable(name, text)) {
        SStrPrintf(name, size, "%s%s", token, pluralSuffix);

        if (!FrameScript_GetVariable(name, text)) {
            SStrPrintf(name, size, "%s%s", token, genderSuffix);

            if (!FrameScript_GetVariable(name, text)) {
                FrameScript_GetVariable(token, text);
            }
        }
    }

    return text;
}

// VERIFY: cfc227f0 manual
// OFFSET: 0x00819EA0
void FrameScript_Execute(int32_t function, FrameScript_Object* object, int32_t argCount, const char* taint, FrameScript_EventObject* event) {
    lua_State* L = s_context;
    int64_t start = 0;

    if (s_scriptProfileEnabled) {
        start = OsGetAsyncTimeClocks();
    }

    int32_t argBase = lua_gettop(L) - argCount + 1;
    int32_t callArgs = argCount;

    const char* savedTaint = lua_tainted;

    if (lua_taintexpected && !lua_taintedclosure) {
        lua_tainted = nullptr;
    }

    int32_t savedExpected = lua_taintexpected;
    lua_taintexpected = 0;

    lua_checkstack(L, argCount + 2);

    if (object) {
        const char* name = object->GetName();

        if (!name) {
            name = "<unnamed>";
        }

        char* debugName = static_cast<char*>(alloca(SStrLen(name) + 5));
        SStrCopy(debugName, "DBG:", STORM_MAX_STR);
        SStrCopy(debugName + 4, name, STORM_MAX_STR);

        lua_pushstring(L, "this");
        lua_rawget(L, LUA_GLOBALSINDEX);

        lua_rawgeti(L, LUA_REGISTRYINDEX, object->GetLuaObjectRef());
        lua_setglobal(L, "this");
    }

    if (event) {
        lua_pushstring(L, "event");
        lua_rawget(L, LUA_GLOBALSINDEX);
        lua_pushvalue(L, argBase);
        lua_setglobal(L, "event");
    }

    int32_t argNum = 0;

    for (int32_t i = event != nullptr; i < argCount; i++) {
        argNum++;

        if (argNum >= 10) {
            SStrPrintf(&s_argName[3], 3, "%d", argNum);
        } else {
            s_argName[3] = '0' + argNum;
            s_argName[4] = '\0';
        }

        lua_pushstring(L, s_argName);
        lua_rawget(L, LUA_GLOBALSINDEX);
        lua_pushvalue(L, i + argBase);
        lua_setglobal(L, s_argName);
    }

    lua_taintexpected = savedExpected;

    if (lua_taintexpected && !lua_taintedclosure) {
        lua_tainted = savedTaint;
    }

    savedTaint = lua_tainted;

    if (++lua_taintexpected && !lua_taintedclosure) {
        lua_tainted = taint;
    }

    lua_checkstack(L, argCount + 3);
    lua_rawgeti(L, LUA_REGISTRYINDEX, s_errorHandlerRef);
    lua_rawgeti(L, LUA_REGISTRYINDEX, function);

    if (object) {
        lua_rawgeti(L, LUA_REGISTRYINDEX, object->GetLuaObjectRef());
        callArgs = argCount + 1;
    }

    for (int32_t i = 0; i < argCount; i++) {
        lua_pushvalue(L, i + argBase);
    }

    if (lua_pcall(L, callArgs, 0, -2 - callArgs)) {
        lua_pop(L, 1);
    }

    lua_pop(L, 1);

    if (lua_taintexpected && !lua_taintedclosure) {
        lua_tainted = savedTaint;
    }

    lua_taintexpected = 0;

    for (int32_t i = argNum; i > 0; i--) {
        if (i >= 10) {
            SStrPrintf(&s_argName[3], 3, "%d", i);
        } else {
            s_argName[3] = '0' + i;
            s_argName[4] = '\0';
        }

        lua_setglobal(L, s_argName);
    }

    if (event) {
        lua_setglobal(L, "event");
    }

    if (object) {
        lua_setglobal(L, "this");
    }

    lua_taintexpected = savedExpected;
    lua_pop(L, argCount);

    if (s_scriptProfileEnabled) {
        int64_t elapsed = OsGetAsyncTimeClocks() - start;

        if (event) {
            event->m_timeUsed += elapsed;
        }

        s_scriptTimeUsed += elapsed;
    }
}

// VERIFY: b79cad76 auto
// OFFSET: 0x0081A450
void FrameScript_GetEventCPUUsage(const char* name, double* time, uint32_t* count) {
    int64_t timeUsed = 0;
    uint32_t signalCount = 0;

    for (FrameScript_EventObject* event = s_scriptEventsHash.m_fulllist.Head(); event; event = s_scriptEventsHash.m_fulllist.Next(event)) {
        timeUsed += event->m_timeUsed;
        signalCount += event->m_signalCount;
    }

    *time = timeUsed * s_scriptTimeDivisor;
    *count = signalCount;
}

// VERIFY: ae3608a7 manual
// OFFSET: 0x0081A4D0
void FrameScript_ResetCPUUsage() {
    s_scriptTimeUsed = 0;

    for (FrameScript_EventObject* event = s_scriptEventsHash.m_fulllist.Head(); event; event = s_scriptEventsHash.m_fulllist.Next(event)) {
        event->m_timeUsed = 0;
        event->m_signalCount = 0;
    }

    lua_gcresettimes(s_context);
}

// VERIFY: 1cb4c5ea manual
// OFFSET: 0x0081A6B0
FrameScript_EventObject::~FrameScript_EventObject() {
    this->m_listeners.Clear();
}

// VERIFY: 136616c2 manual
// OFFSET: 0x0081A790
void FrameScript_RegisterScriptEvent(FrameScript_Object* object, FrameScript_EventObject* event) {
    if (event->m_pendingSignalCount) {
        for (EVENTLISTENERNODE* node = event->m_registerListeners.Head(); !event->m_registerListeners.IsEnd(node); node = event->m_registerListeners.RawNext(node)) {
            if (node->object == object) {
                return;
            }
        }

        EVENTLISTENERNODE* node = event->m_registerListeners.NewNode(TSLIST_LINK_BEFORE, 0, 0);
        node->object = object;
    } else {
        EVENTLISTENERNODE* node = event->m_listeners.NewNode(TSLIST_LINK_BEFORE, 0, 0);
        node->object = object;
    }
}

// VERIFY: 1181f6bd manual
// OFFSET: 0x0081A8C0
void FrameScript_UnregisterScriptEvent(FrameScript_Object* object, FrameScript_EventObject* event) {
    if (event->m_pendingSignalCount) {
        for (EVENTLISTENERNODE* node = event->m_unregisterListeners.Head(); !event->m_unregisterListeners.IsEnd(node); node = event->m_unregisterListeners.RawNext(node)) {
            if (node->object == object) {
                return;
            }
        }

        EVENTLISTENERNODE* node = event->m_unregisterListeners.NewNode(TSLIST_LINK_BEFORE, 0, 0);
        node->object = object;
    } else {
        for (EVENTLISTENERNODE* node = event->m_listeners.Head(); !event->m_listeners.IsEnd(node); node = event->m_listeners.RawNext(node)) {
            if (node->object == object) {
                event->m_listeners.DeleteNode(node);
                break;
            }
        }
    }
}

// VERIFY: 29317daf manual
// OFFSET: 0x0081A9A0
void FrameScript_Destroy() {
    STORM_ASSERT(s_context);

    lua_close(s_context);
    s_context = nullptr;
    luaM_freePool(s_mempool);
    s_mempool = nullptr;
    s_scriptEventsHash.Clear();
    s_scriptEvents.Clear();
}

// VERIFY: 8009da99 manual
// OFFSET: 0x0081AA00
void FrameScript_SignalEvent(uint32_t index, lua_State* L, int32_t argCount) {
    if (!s_scriptEvents.Count()) {
        return;
    }

    FrameScript_EventObject* event = s_scriptEvents[index];

    if (!event) {
        return;
    }

    event->m_signalCount++;
    event->m_pendingSignalCount++;
    lua_checkstack(L, argCount);

    EVENTLISTENERNODE* entry = event->m_listeners.Head();

    while (!event->m_listeners.IsEnd(entry)) {
        EVENTLISTENERNODE* next = event->m_listeners.RawNext(entry);
        int32_t unregistered = 0;

        for (EVENTLISTENERNODE* other = event->m_unregisterListeners.Head(); !event->m_unregisterListeners.IsEnd(other); other = event->m_unregisterListeners.RawNext(other)) {
            if (entry->object == other->object) {
                unregistered = 1;
                break;
            }
        }

        if (!unregistered) {
            STORM_ASSERT(entry->object);
            FrameScript_Object::ScriptIx& script = entry->object->m_onEvent;

            if (script.m_luaRef) {
                for (int32_t i = argCount; i > 0; i--) {
                    lua_pushvalue(L, -argCount);
                }

                FrameScript_Execute(script.m_luaRef, entry->object, argCount, script.m_tainted, event);
            }
        }

        entry = next;
    }

    event->m_pendingSignalCount--;

    for (entry = event->m_unregisterListeners.Head(); !event->m_unregisterListeners.IsEnd(entry); entry = event->m_unregisterListeners.DeleteNode(entry)) {
        FrameScript_UnregisterScriptEvent(entry->object, event);
    }

    for (entry = event->m_registerListeners.Head(); !event->m_registerListeners.IsEnd(entry); entry = event->m_registerListeners.DeleteNode(entry)) {
        FrameScript_RegisterScriptEvent(entry->object, event);
    }
}

// VERIFY: 96fb99f3 auto
// OFFSET: 0x0081AC70
void FrameScript_Flush() {
    if (s_context) {
        FrameScript_Destroy();
        FrameScript_Initialize(s_scriptProfileEnabled);
    }
}

// VERIFY: 34c0cd89 manual
// OFFSET: 0x0081AC90
void vFrameScript_SignalEvent(uint32_t index, const char* format, va_list args) {
    if (!s_scriptEvents.Count()) {
        return;
    }

    STORM_ASSERT_INT(index < s_scriptEvents.Count(), index);

    FrameScript_EventObject* event = s_scriptEvents[index];

    if (!event || !event->m_listeners.Head()) {
        return;
    }

    int32_t argCount = 1;

    const char* taint = lua_tainted;

    if (++lua_taintexpected && !lua_taintedclosure) {
        lua_tainted = nullptr;
    }

    lua_State* L = s_context;
    lua_pushstring(L, event->m_key.GetString());

    if (format) {
        for (; *format; format++) {
            if (*format != '%') {
                continue;
            }

            switch (format[1]) {
                case 'b':
                    lua_pushboolean(L, va_arg(args, int32_t));
                    argCount++;
                    break;

                case 'd':
                    lua_pushnumber(L, va_arg(args, int32_t));
                    argCount++;
                    break;

                case 'f':
                    lua_pushnumber(L, va_arg(args, double));
                    argCount++;
                    break;

                case 's':
                    lua_pushstring(L, va_arg(args, const char*));
                    argCount++;
                    break;

                case 'u':
                    lua_pushnumber(L, va_arg(args, uint32_t));
                    argCount++;
                    break;
            }
        }
    }

    FrameScript_SignalEvent(index, L, argCount);
    lua_pop(L, argCount);

    if (lua_taintexpected && !lua_taintedclosure) {
        lua_tainted = taint;
    }

    if (--lua_taintexpected <= 0) {
        lua_taintexpected = 0;
    }
}

// VERIFY: 5d689ba0 auto
// OFFSET: 0x0081AEE0
FrameScript_EventObject::FrameScript_EventObject() {
    this->m_key.m_str = nullptr;
    this->m_timeUsed = 0;
    this->m_signalCount = 0;
    this->m_pendingSignalCount = 0;
}

// VERIFY: d3aa1ca5 manual
// OFFSET: 0x0081B510
TSList<EVENTLISTENERNODE>* FrameScript_GetEventListeners(const char* name) {
    STORM_ASSERT(name);

    FrameScript_EventObject* event = s_scriptEventsHash.Ptr(name);

    return event ? &event->m_listeners : nullptr;
}

// VERIFY: 3031d147 auto
// OFFSET: 0x0081B530
void FrameScript_SignalEvent(uint32_t index, const char* format, ...) {
    va_list args;
    va_start(args, format);
    vFrameScript_SignalEvent(index, format, args);
    va_end(args);
}

// VERIFY: 2207d978 manual
// OFFSET: 0x0081B5F0
void FrameScript_CreateEvents(const char** names, uint32_t count) {
    STORM_ASSERT(s_scriptEvents.Count() == 0);

    s_scriptEvents.SetCount(count);

    for (uint32_t i = 0; i < count; i++) {
        if (names[i]) {
            FrameScript_EventObject* event = s_scriptEventsHash.Ptr(names[i]);

            if (!event) {
                event = s_scriptEventsHash.New(names[i], 0, 0);
            }

            s_scriptEvents[i] = event;
        } else {
            s_scriptEvents[i] = nullptr;
        }
    }
}

// STATIC: 0x00D3F778
int32_t FrameScript_Object::s_objectTypes;

// VERIFY: 53798b75 auto
// OFFSET: 0x00482AA0
const char* FrameScript_Object::GetDisplayName() {
    const char* name = this->GetName();

    return name ? name : "<unnamed>";
}

// VERIFY: da17dfd1 auto
// OFFSET: 0x00488380
int32_t FrameScript_Object::GetLuaObjectRef() {
    if (!this->lua_registered) {
        this->RegisterScriptObject(nullptr);
    }

    return this->lua_objectRef;
}

// VERIFY: 1a7b2f73 auto
// OFFSET: 0x00816790
int32_t FrameScript_Object::CreateScriptMetaTable(lua_State* L, void (*registerFunc)(lua_State*)) {
    lua_newtable(L);
    lua_pushstring(L, "__index");
    lua_newtable(L);
    registerFunc(L);
    lua_settable(L, -3);

    return luaL_ref(L, LUA_REGISTRYINDEX);
}

// VERIFY: 9883b20b manual
// OFFSET: 0x008167E0
void FrameScript_Object::FillScriptMethodTable(lua_State* L, FrameScript_Method* methods, int32_t count) {
    for (int32_t i = 0; i < count; i++) {
        lua_pushstring(L, methods[i].name);
        lua_pushcfunction(L, methods[i].method);
        lua_settable(L, -3);
    }
}

// VERIFY: 12a35642 auto
// OFFSET: 0x00816830
FrameScript_Object::ScriptIx* FrameScript_Object::GetScriptByName(const char* name, FrameScript_Object::ScriptData& data) {
    if (!SStrCmpI(name, "OnEvent", STORM_MAX_STR)) {
        data.m_wrapper = "return function(self,event,...) %s end";
        return &this->m_onEvent;
    }

    return nullptr;
}

// VERIFY: 91b0dc03 auto
// OFFSET: 0x00816870
void FrameScript_Object::GetScriptTime(lua_State* L, const FrameScript_Object::ScriptIx& script, double* time, uint32_t* calls) {
    if (!script.m_luaRef) {
        return;
    }

    lua_rawgeti(L, LUA_REGISTRYINDEX, script.m_luaRef);

    double functionTime;
    double totalTime;
    int functionCalls;
    lua_gcgetfunctiontime(L, &functionTime, &totalTime, &functionCalls);
    lua_pop(L, 1);

    *time += totalTime;
    *calls += functionCalls;
}

// VERIFY: d82c975a auto
// OFFSET: 0x00819810
FrameScript_Object::ScriptIx::~ScriptIx() {
    if (this->m_luaRef) {
        luaL_unref(FrameScript_GetContext(), LUA_REGISTRYINDEX, this->m_luaRef);
    }
}

// VERIFY: 37adfba3 auto
// OFFSET: 0x00819830
FrameScript_Object::FrameScript_Object() {
    this->lua_registered = 0;
    this->lua_objectRef = LUA_NOREF;
}

// VERIFY: b0bf6152 auto
// OFFSET: [0x00819850, 0x00819E50]
FrameScript_Object::~FrameScript_Object() {
}

// VERIFY: 12e14749 auto
// OFFSET: 0x00819880
void FrameScript_Object::RegisterScriptObject(const char* name) {
    lua_State* L = FrameScript_GetContext();

    if (!this->lua_registered) {
        const char* taint = lua_tainted;

        if (++lua_taintexpected && !lua_taintedclosure) {
            lua_tainted = nullptr;
        }

        lua_newtable(L);
        lua_pushnumber(L, 0.0);
        lua_pushlightuserdata(L, this);
        lua_rawset(L, -3);
        lua_rawgeti(L, LUA_REGISTRYINDEX, this->GetScriptMetaTable());
        lua_setmetatable(L, -2);
        this->lua_objectRef = luaL_ref(L, LUA_REGISTRYINDEX);

        if (lua_taintexpected && !lua_taintedclosure) {
            lua_tainted = taint;
        }

        if (--lua_taintexpected <= 0) {
            lua_taintexpected = 0;
        }
    }

    this->lua_registered++;

    if (name) {
        bool exists = false;

        lua_pushstring(L, name);
        lua_rawget(L, LUA_GLOBALSINDEX);

        if (lua_type(L, -1) != LUA_TNIL) {
            exists = true;
        }

        lua_pop(L, 1);

        if (!exists) {
            lua_rawgeti(L, LUA_REGISTRYINDEX, this->lua_objectRef);
            lua_setglobal(L, name);
        }
    }
}

// VERIFY: 067f37ae auto
// OFFSET: 0x008199C0
void FrameScript_Object::UnregisterScriptObject(const char* name) {
    lua_State* L = FrameScript_GetContext();

    if (this->lua_registered > 0 && --this->lua_registered == 0) {
        lua_rawgeti(L, LUA_REGISTRYINDEX, this->lua_objectRef);
        lua_pushnumber(L, 0.0);
        lua_pushnil(L);
        lua_rawset(L, -3);
        lua_pop(L, 1);
        luaL_unref(L, LUA_REGISTRYINDEX, this->lua_objectRef);
        this->lua_objectRef = LUA_NOREF;
    }

    if (name) {
        lua_pushnil(L);
        lua_setglobal(L, name);
    }
}

// VERIFY: c69819bb auto
// OFFSET: 0x0081A2C0
void FrameScript_Object::RunScript(const FrameScript_Object::ScriptIx& script, int32_t argCount, const char* taint) {
    if (!taint) {
        taint = script.m_tainted;
    }

    FrameScript_Execute(script.m_luaRef, this, argCount, taint, nullptr);
}

// VERIFY: 965dec45 auto
// OFFSET: 0x0081B330
int32_t FrameScript_Object::IsScriptEventRegistered(const char* name) {
    STORM_ASSERT(name);

    FrameScript_EventObject* event = s_scriptEventsHash.Ptr(name);

    if (event) {
        for (EVENTLISTENERNODE* node = event->m_listeners.Head(); !event->m_listeners.IsEnd(node); node = event->m_listeners.RawNext(node)) {
            if (node->object == this) {
                return 1;
            }
        }
    }

    return 0;
}

// VERIFY: 3ab070bd manual
// OFFSET: 0x0081B380
int32_t FrameScript_Object::RegisterScriptEvent(const char* name) {
    STORM_ASSERT(name);

    FrameScript_EventObject* event = s_scriptEventsHash.Ptr(name);

    if (!event) {
        return 0;
    }

    if (event->m_pendingSignalCount) {
        for (EVENTLISTENERNODE* node = event->m_unregisterListeners.Head(); !event->m_unregisterListeners.IsEnd(node); node = event->m_unregisterListeners.RawNext(node)) {
            if (node->object == this) {
                event->m_unregisterListeners.DeleteNode(node);
                break;
            }
        }
    }

    for (EVENTLISTENERNODE* node = event->m_listeners.Head(); !event->m_listeners.IsEnd(node); node = event->m_listeners.RawNext(node)) {
        if (node->object == this) {
            return 1;
        }
    }

    FrameScript_RegisterScriptEvent(this, event);

    return 1;
}

// VERIFY: f450bc3d manual
// OFFSET: 0x0081B410
void FrameScript_Object::UnregisterScriptEvent(const char* name) {
    STORM_ASSERT(name);

    FrameScript_EventObject* event = s_scriptEventsHash.Ptr(name);

    if (!event) {
        return;
    }

    if (event->m_pendingSignalCount) {
        for (EVENTLISTENERNODE* node = event->m_registerListeners.Head(); !event->m_registerListeners.IsEnd(node); node = event->m_registerListeners.RawNext(node)) {
            if (node->object == this) {
                event->m_registerListeners.DeleteNode(node);
                break;
            }
        }
    }

    FrameScript_UnregisterScriptEvent(this, event);
}

// VERIFY: e2ddf32b manual
// OFFSET: 0x0081B470
void FrameScript_Object::RegisterAllScriptEvents() {
    for (FrameScript_EventObject* event = s_scriptEventsHash.m_fulllist.Head(); event; event = s_scriptEventsHash.m_fulllist.Next(event)) {
        this->RegisterScriptEvent(event->m_key.GetString());
    }
}

// VERIFY: 5895f3a8 manual
// OFFSET: 0x0081B4C0
void FrameScript_Object::UnregisterAllScriptEvents() {
    for (FrameScript_EventObject* event = s_scriptEventsHash.m_fulllist.Head(); event; event = s_scriptEventsHash.m_fulllist.Next(event)) {
        this->UnregisterScriptEvent(event->m_key.GetString());
    }
}

// STATIC: 0x00D3F770
static int64_t s_debugProfileStart;

// VERIFY: b4a5451d auto
// OFFSET: 0x008168D0
static int32_t Script_setglobal(lua_State* L) {
    const char* name = luaL_checkstring(L, 1);
    lua_settop(L, 2);
    lua_setfield(L, LUA_GLOBALSINDEX, name);

    return 0;
}

// VERIFY: 5a22310d auto
// OFFSET: 0x00816910
static int32_t Script_getglobal(lua_State* L) {
    if (lua_isstring(L, 1)) {
        lua_getfield(L, LUA_GLOBALSINDEX, lua_tostring(L, 1));
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: b949915a manual
// OFFSET: 0x00816960
static int32_t Script_strtrim(lua_State* L) {
    const char* string = luaL_checkstring(L, 1);
    const char* chars = luaL_optstring(L, 2, " \t\r\n");
    size_t length = SStrLen(string);
    lua_settop(L, 1);

    if (!length) {
        return 1;
    }

    const char* c;

    for (c = chars; *c && *c != *string; c++) {
    }

    if (!*c) {
        for (c = chars; *c && *c != string[length - 1]; c++) {
        }

        if (!*c) {
            return 1;
        }
    }

    while (true) {
        for (c = chars; *c && *c != *string; c++) {
        }

        if (!*c) {
            break;
        }

        string++;
        length--;
    }

    while (length) {
        for (c = chars; *c && *c != string[length - 1]; c++) {
        }

        if (!*c) {
            break;
        }

        length--;
    }

    lua_pushlstring(L, string, length);

    return 1;
}

// VERIFY: 11413fb1 manual
// OFFSET: 0x00816A60
static int32_t Script_strsplit(lua_State* L) {
    const char* delimiters = luaL_checkstring(L, 1);
    const char* string = luaL_checkstring(L, 2);
    int32_t limit = luaL_optinteger(L, 3, 0);
    lua_settop(L, 0);

    int32_t count = 0;

    if (!limit || limit > 1) {
        for (const char* c = string; *c; c++) {
            const char* d;

            for (d = delimiters; *d && *d != *c; d++) {
            }

            if (!*d) {
                continue;
            }

            if (!lua_checkstack(L, count + 1)) {
                luaL_error(L, "strsplit(): Stack overflow");
            }

            lua_pushlstring(L, string, c - string);
            count++;
            string = c + 1;

            if (count == limit - 1) {
                break;
            }
        }
    }

    if (!lua_checkstack(L, count + 1)) {
        luaL_error(L, "strsplit(): Stack overflow");
    }

    lua_pushstring(L, string);

    return count + 1;
}

// VERIFY: cad68086 auto
// OFFSET: 0x00816B60
static int32_t Script_strjoin(lua_State* L) {
    size_t length;
    const char* separator = luaL_checklstring(L, 1, &length);
    int32_t top = lua_gettop(L);
    int32_t count = top - 1;

    if (!length) {
        lua_concat(L, top);
        return 1;
    }

    if (top == 1) {
        lua_pushstring(L, "");
        return 1;
    }

    if (!lua_checkstack(L, 2 * count)) {
        luaL_error(L, "strjoin(): Stack overflow");
        return 0;
    }

    for (int32_t i = 1; i < count; i++) {
        lua_pushlstring(L, separator, length);
        lua_insert(L, 2 * i + 1);
    }

    lua_concat(L, 2 * count - 1);

    return 1;
}

// VERIFY: e631ca5d auto
// OFFSET: 0x00816C40
static int32_t Script_strreplace(lua_State* L) {
    size_t length;
    size_t searchLength;
    size_t replaceLength;
    const char* string = luaL_checklstring(L, 1, &length);
    const char* search = luaL_checklstring(L, 2, &searchLength);
    const char* replace = luaL_checklstring(L, 3, &replaceLength);
    int32_t limit = luaL_optinteger(L, 4, 0);

    char buffer[4096];
    const char* source = string;
    int32_t count = 0;
    char* dest = buffer;
    size_t space = sizeof(buffer);

    while (!limit || count < limit) {
        const char* found = SStrStr(source, search);

        if (!found) {
            break;
        }

        size_t bytes = found - source;

        if (bytes > space) {
            bytes = space;
        }

        memcpy(dest, source, bytes);
        space -= bytes;
        dest += bytes;

        bytes = replaceLength;

        if (bytes > space) {
            bytes = space;
        }

        memcpy(dest, replace, replaceLength);
        dest += bytes;
        space -= bytes;

        count++;
        source = found + searchLength;
    }

    if (count > 0) {
        size_t bytes = string + length - source;

        if (bytes > space) {
            bytes = space;
        }

        memcpy(dest, source, bytes);
        lua_pushlstring(L, buffer, dest + bytes - buffer);
    } else {
        lua_pushlstring(L, string, length);
    }

    lua_pushinteger(L, count);

    return 2;
}

// VERIFY: ff6f3541 auto
// OFFSET: 0x00816D80
static int32_t Script_strconcat(lua_State* L) {
    lua_concat(L, lua_gettop(L));

    return 1;
}

// VERIFY: 8c9d9de7 auto
// OFFSET: 0x00816DA0
static int32_t Script_issecure(lua_State* L) {
    if (lua_tainted) {
        lua_pushnil(L);
    } else {
        lua_pushnumber(L, 1.0);
    }

    return 1;
}

// VERIFY: ed335c44 auto
// OFFSET: 0x00816DE0
static int32_t Script_issecurevariable(lua_State* L) {
    if (lua_type(L, 1) != LUA_TTABLE) {
        lua_pushvalue(L, LUA_GLOBALSINDEX);
        lua_insert(L, 1);
    }

    if (!lua_isstring(L, 2)) {
        luaL_error(L, "Usage: issecurevariable([table,] \"variable\")");
        return 0;
    }

    const char* name = lua_tostring(L, 2);

    const char* taint = lua_tainted;

    if (++lua_taintexpected && !lua_taintedclosure) {
        lua_tainted = nullptr;
    }

    lua_pushstring(L, name);
    lua_gettable(L, 1);
    const char* variableTaint = lua_tainted;
    lua_pop(L, 2);

    if (lua_taintexpected && !lua_taintedclosure) {
        lua_tainted = taint;
    }

    if (--lua_taintexpected <= 0) {
        lua_taintexpected = 0;
    }

    if (variableTaint) {
        lua_pushnil(L);
        lua_pushstring(L, variableTaint);
    } else {
        lua_pushnumber(L, 1.0);
        lua_pushstring(L, nullptr);
    }

    return 2;
}

// VERIFY: 5259e07f auto
// OFFSET: 0x00816F00
static int32_t Script_forceinsecure(lua_State* L) {
    if (!lua_tainted && lua_taintexpected && !lua_taintedclosure) {
        lua_tainted = "*** TaintForced ***";
    }

    return 0;
}

// VERIFY: 5ffaf535 auto
// OFFSET: 0x00816F30
static int32_t Script_securecall(lua_State* L) {
    ++lua_taintexpected;
    const char* taint = lua_tainted;

    if (lua_isstring(L, 1)) {
        lua_pushstring(L, lua_tostring(L, 1));
        lua_rawget(L, LUA_GLOBALSINDEX);
        lua_remove(L, 1);
        lua_insert(L, 1);
    }

    if (!lua_gettop(L)) {
        lua_pushnil(L);
    }

    lua_rawgeti(L, LUA_REGISTRYINDEX, s_errorHandlerRef);
    lua_insert(L, 1);

    if (lua_pcall(L, lua_gettop(L) - 2, LUA_MULTRET, 1)) {
        lua_pop(L, 2);
    } else {
        lua_remove(L, 1);
    }

    int32_t top = lua_gettop(L);

    for (int32_t i = 1; i <= top; i++) {
        lua_settaint(L, i, taint);
    }

    if (lua_taintexpected && !lua_taintedclosure) {
        lua_tainted = taint;
    }

    if (--lua_taintexpected <= 0) {
        lua_taintexpected = 0;
    }

    return top;
}

// VERIFY: 458bba82 auto
// OFFSET: 0x00817170
static int32_t Script_hooksecurefunc(lua_State* L) {
    if (lua_type(L, 1) != LUA_TTABLE) {
        lua_pushvalue(L, LUA_GLOBALSINDEX);
        lua_insert(L, 1);
    }

    if (!lua_isstring(L, 2) || lua_type(L, 3) != LUA_TFUNCTION) {
        luaL_error(L, "Usage: hooksecurefunc([table,] \"function\", hookfunc)");
        return 0;
    }

    lua_settop(L, 3);
    const char* name = lua_tostring(L, 2);
    lua_remove(L, 2);

    const char* taint = lua_tainted;

    if (++lua_taintexpected && !lua_taintedclosure) {
        lua_tainted = nullptr;
    }

    lua_pushstring(L, name);
    lua_gettable(L, 1);

    bool hooked;

    if (lua_type(L, -1) == LUA_TFUNCTION) {
        const char* functionTaint = lua_tainted;

        ++lua_taintexpected;
        const char* savedTaint = lua_tainted;

        lua_insert(L, 2);
        lua_settaint(L, 2, functionTaint);
        lua_settaint(L, 3, taint);
        lua_pushcclosure(L, FrameScript_HookWrapper, 2);
        lua_settaint(L, 2, functionTaint);

        if (lua_taintexpected && !lua_taintedclosure) {
            lua_tainted = savedTaint;
        }

        if (--lua_taintexpected <= 0) {
            lua_taintexpected = 0;
        }

        lua_pushstring(L, name);
        lua_insert(L, 2);
        lua_rawset(L, 1);
        hooked = true;
    } else {
        lua_pop(L, 2);
        hooked = false;
    }

    lua_pop(L, 1);

    if (lua_taintexpected && !lua_taintedclosure) {
        lua_tainted = taint;
    }

    if (--lua_taintexpected <= 0) {
        lua_taintexpected = 0;
    }

    if (!hooked) {
        luaL_error(L, "hooksecurefunc(): %s is not a function", name);
        return 0;
    }

    return 0;
}

// VERIFY: aa0b2992 auto
// OFFSET: 0x00817350
static int32_t Script_debugprofilestart(lua_State* L) {
    s_debugProfileStart = OsGetAsyncTimeClocks();

    return 0;
}

// VERIFY: 8e488cf3 auto
// OFFSET: 0x00817370
static int32_t Script_debugprofilestop(lua_State* L) {
    lua_pushnumber(L, (static_cast<int64_t>(OsGetAsyncTimeClocks()) - s_debugProfileStart) * s_scriptTimeDivisor);

    return 1;
}

// VERIFY: 712665fd manual
// OFFSET: 0x008173C0
static int32_t Script_seterrorhandler(lua_State* L) {
    if (lua_type(L, 1) != LUA_TFUNCTION) {
        luaL_error(L, "Usage: seterrorhandler(errfunc)");
        return 0;
    }

    if (s_errorHandlerFunc != -1) {
        luaL_unref(L, LUA_REGISTRYINDEX, s_errorHandlerFunc);
    }

    s_errorHandlerFunc = luaL_ref(L, LUA_REGISTRYINDEX);

    return 0;
}

// VERIFY: e7da762e auto
// OFFSET: 0x00817420
static int32_t Script_geterrorhandler(lua_State* L) {
    lua_rawgeti(L, LUA_REGISTRYINDEX, s_errorHandlerFunc);

    return 1;
}

// VERIFY: 20d7d8ce manual
// OFFSET: 0x00817450
static int32_t Script_date(lua_State* L) {
    const char* format = luaL_optstring(L, 1, "%c");
    time_t t = lua_isnoneornil(L, 2) ? time(nullptr) : static_cast<time_t>(luaL_checknumber(L, 2));
    struct tm* stm;

    if (*format == '!') {
        stm = gmtime(&t);
        format++;
    } else {
        stm = localtime(&t);
    }

    if (!stm) {
        lua_pushnil(L);
        return 1;
    }

    if (!strcmp(format, "*t")) {
        lua_createtable(L, 0, 9);
        lua_pushinteger(L, stm->tm_sec);
        lua_setfield(L, -2, "sec");
        lua_pushinteger(L, stm->tm_min);
        lua_setfield(L, -2, "min");
        lua_pushinteger(L, stm->tm_hour);
        lua_setfield(L, -2, "hour");
        lua_pushinteger(L, stm->tm_mday);
        lua_setfield(L, -2, "day");
        lua_pushinteger(L, stm->tm_mon + 1);
        lua_setfield(L, -2, "month");
        lua_pushinteger(L, stm->tm_year + 1900);
        lua_setfield(L, -2, "year");
        lua_pushinteger(L, stm->tm_wday + 1);
        lua_setfield(L, -2, "wday");
        lua_pushinteger(L, stm->tm_yday + 1);
        lua_setfield(L, -2, "yday");

        if (stm->tm_isdst >= 0) {
            lua_pushboolean(L, stm->tm_isdst);
            lua_setfield(L, -2, "isdst");
        }
    } else {
        char buffer[256];

        if (strftime(buffer, sizeof(buffer), format, stm)) {
            lua_pushstring(L, buffer);
        } else {
            luaL_error(L, "'date' format too long");
        }
    }

    return 1;
}

// VERIFY: 385ff36c manual
// OFFSET: 0x00817650
static int32_t Script_time(lua_State* L) {
    time_t t;

    if (lua_isnoneornil(L, 1)) {
        t = time(nullptr);
    } else {
        struct tm ts;
        luaL_checktype(L, 1, LUA_TTABLE);
        lua_settop(L, 1);

        lua_getfield(L, -1, "sec");
        ts.tm_sec = lua_isnumber(L, -1) ? lua_tointeger(L, -1) : 0;
        lua_pop(L, 1);

        lua_getfield(L, -1, "min");
        ts.tm_min = lua_isnumber(L, -1) ? lua_tointeger(L, -1) : 0;
        lua_pop(L, 1);

        lua_getfield(L, -1, "hour");
        ts.tm_hour = lua_isnumber(L, -1) ? lua_tointeger(L, -1) : 12;
        lua_pop(L, 1);

        lua_getfield(L, -1, "day");

        if (!lua_isnumber(L, -1)) {
            luaL_error(L, "field '%s' missing in date table", "day");
        }

        ts.tm_mday = lua_tointeger(L, -1);
        lua_pop(L, 1);

        lua_getfield(L, -1, "month");

        if (!lua_isnumber(L, -1)) {
            luaL_error(L, "field '%s' missing in date table", "month");
        }

        ts.tm_mon = lua_tointeger(L, -1) - 1;
        lua_pop(L, 1);

        lua_getfield(L, -1, "year");

        if (!lua_isnumber(L, -1)) {
            luaL_error(L, "field '%s' missing in date table", "year");
        }

        ts.tm_year = lua_tointeger(L, -1) - 1900;
        lua_pop(L, 1);

        lua_getfield(L, -1, "isdst");
        ts.tm_isdst = lua_isnil(L, -1) ? -1 : lua_toboolean(L, -1);
        lua_pop(L, 1);

        t = mktime(&ts);
    }

    if (t == static_cast<time_t>(-1)) {
        lua_pushnil(L);
    } else {
        lua_pushnumber(L, static_cast<lua_Number>(t));
    }

    return 1;
}

// VERIFY: 35211e53 auto
// OFFSET: 0x008178A0
static int32_t Script_difftime(lua_State* L) {
    lua_pushnumber(L, difftime(static_cast<time_t>(luaL_checknumber(L, 1)), static_cast<time_t>(luaL_optnumber(L, 2, 0))));

    return 1;
}

// VERIFY: 4d31c728 manual
// OFFSET: 0x008178F0
static int32_t Script_debugstack(lua_State* L) {
    lua_State* L1 = L;
    uint32_t level = 1;
    uint32_t levels1 = 12;
    uint32_t levels2 = 10;
    int32_t firstpart = 1;
    lua_Debug ar;

    if (lua_type(L, 1) == LUA_TTHREAD) {
        L1 = lua_tothread(L, 1);
        level = 0;
        lua_remove(L, 1);
    }

    if (lua_isnumber(L, 1)) {
        level = lua_tonumber(L, 1);
        lua_remove(L, 1);
    }

    if (lua_isnumber(L, 1)) {
        levels1 = lua_tonumber(L, 1);
        lua_remove(L, 1);
    }

    if (lua_isnumber(L, 1)) {
        levels2 = lua_tonumber(L, 1);
        lua_remove(L, 1);
    }

    if (lua_gettop(L) == 0) {
        lua_pushliteral(L, "");
    } else if (!lua_isstring(L, 1)) {
        return 1;
    }

    uint32_t last = level + levels1;

    while (lua_getstack(L1, level++, &ar)) {
        if (level > last && firstpart) {
            if (!lua_getstack(L1, level + levels2, &ar)) {
                level--;
            } else {
                lua_pushliteral(L, "...\n");

                while (lua_getstack(L1, level + levels2, &ar)) {
                    level++;
                }
            }

            firstpart = 0;
            continue;
        }

        lua_getinfo(L1, "Snl", &ar);
        lua_pushfstring(L, "%s:", ar.short_src);

        if (ar.currentline > 0) {
            lua_pushfstring(L, "%d:", ar.currentline);
        }

        switch (*ar.namewhat) {
            case 'g':
            case 'l':
            case 'f':
            case 'm':
                lua_pushfstring(L, " in function `%s'", ar.name);
                break;

            default:
                if (*ar.what == 'm') {
                    lua_pushfstring(L, " in main chunk");
                } else if (*ar.what == 'C' || *ar.what == 't') {
                    lua_pushliteral(L, " ?");
                } else {
                    lua_pushfstring(L, " in function <%s:%d>", ar.short_src, ar.linedefined);
                }

                break;
        }

        lua_pushliteral(L, "\n");
        lua_concat(L, lua_gettop(L));
    }

    lua_concat(L, lua_gettop(L));

    return 1;
}

// VERIFY: 348d552b manual
// OFFSET: 0x00817BF0
static int32_t Script_scrub(lua_State* L) {
    int32_t top = lua_gettop(L);
    lua_checkstack(L, 1);

    for (int32_t i = 1; i <= top; i++) {
        int32_t type = lua_type(L, i);

        if (type != LUA_TBOOLEAN && (type < LUA_TNUMBER || type > LUA_TSTRING)) {
            lua_pushnil(L);
            lua_replace(L, i);
        }
    }

    return top;
}

// VERIFY: d7c57f5a auto
// OFFSET: 0x00817C70
static int32_t Script_strlenutf8(lua_State* L) {
    if (!lua_isstring(L, 1)) {
        luaL_error(L, "Usage: strlenutf8(string)");
        return 0;
    }

    lua_pushnumber(L, SStrLenUTF8(lua_tostring(L, 1)));

    return 1;
}

// VERIFY: 28a509c4 auto
// OFFSET: 0x00819A60
static int32_t Script_debuglocals(lua_State* L) {
    if (!s_inErrorHandler) {
        return 0;
    }

    int32_t level = lua_tonumber(L, 1);

    if (level <= 0) {
        level = 1;
    }

    char buffer[4096] = "\0";

    lua_Debug ar;

    if (lua_getstack(L, level, &ar)) {
        const char* name;

        for (int32_t i = 1; (name = lua_getlocal(L, &ar, i)) != nullptr; i++) {
            FrameScript_PackVariable(L, name, 0, buffer, sizeof(buffer));
            lua_pop(L, 1);
        }

        lua_getinfo(L, "f", &ar);

        for (int32_t i = 1; (name = lua_getupvalue(L, -1, i)) != nullptr; i++) {
            FrameScript_PackVariable(L, name, 0, buffer, sizeof(buffer));
            lua_pop(L, 1);
        }

        lua_pop(L, 1);
    }

    lua_pushstring(L, buffer);

    return 1;
}

// VERIFY: 85de31cd auto
// OFFSET: 0x008E5250
static int32_t Script_debugload(lua_State* L) {
#ifdef WOWDECOMP_DEBUG_FEATURES
    // TODO: debug-only, compiled out of the 3.3.5 release build (body folds into the shared return-0 stub).
    // No 0.5.3 reference.
#endif
    return 0;
}

#ifdef WOWDECOMP_DEBUG_FEATURES
// Port: writes the value at the top of the stack to the debugger, with FrameScript_PackVariable, and pops it.
static void DebugInfoVariable(lua_State* L, const char* name) {
    char buffer[4096] = "\0";
    FrameScript_PackVariable(L, name, 0, buffer, sizeof(buffer));
    OutputDebugStringA(buffer);
    lua_pop(L, 1);
}

// Port: the same for a global, if it is set.
static void DebugInfoGlobal(lua_State* L, const char* name) {
    lua_pushstring(L, name);
    lua_gettable(L, LUA_GLOBALSINDEX);

    if (lua_type(L, -1) != LUA_TNIL) {
        DebugInfoVariable(L, name);
    } else {
        lua_pop(L, 1);
    }
}
#endif

// VERIFY: 2907b51f auto
// OFFSET: 0x008E5250
static int32_t Script_debuginfo(lua_State* L) {
#ifdef WOWDECOMP_DEBUG_FEATURES
    // Debug feature: compiled out of the 3.3.5 release build (body folds into the shared return-0 stub). FrameXML's
    // _ERRORMESSAGE calls it first.
    // 0.5.3: the function FrameScript_Initialize registers as "debuginfo" (0x006E6440): writes the caller, the
    // globals this, event and arg1.., its locals and the arguments to the debugger. The values are written by
    // FrameScript_PackVariable, so their layout differs from 0.5.3's.
    OutputDebugStringA("// ==========================================================\n");

    char text[512];
    lua_Debug ar;

    if (lua_getstack(L, 1, &ar)) {
        lua_getinfo(L, "Sl", &ar);
        SStrPrintf(text, sizeof(text), "// DEBUGINFO - %s:%d\n", ar.source, ar.currentline);
        OutputDebugStringA(text);
    }

    int32_t top = lua_gettop(L);

    // Port: reading an add-on's globals must not taint the error handler that calls this.
    const char* savedTaint = lua_tainted;

    DebugInfoGlobal(L, "this");
    DebugInfoGlobal(L, "event");

    // arg1, arg2, ... up to the first unset one (at most 9: 0.5.3 numbered them with one digit).
    for (int32_t i = 1; i <= 9; i++) {
        char name[8];
        SStrPrintf(name, sizeof(name), "arg%d", i);
        lua_pushstring(L, name);
        lua_gettable(L, LUA_GLOBALSINDEX);
        bool unset = lua_type(L, -1) == LUA_TNIL;
        lua_pop(L, 1);

        if (unset) {
            break;
        }

        DebugInfoGlobal(L, name);
    }

    if (lua_getstack(L, 1, &ar)) {
        const char* name;

        for (int32_t i = 1; (name = lua_getlocal(L, &ar, i)) != nullptr; i++) {
            DebugInfoVariable(L, name);
        }
    }

    for (int32_t i = 1; i <= top; i++) {
        SStrPrintf(text, sizeof(text), "debuginfo[%d]", i);
        lua_pushvalue(L, i);
        DebugInfoVariable(L, text);
    }

    lua_tainted = savedTaint;
#endif
    return 0;
}

// VERIFY: c72f64d9 auto
// OFFSET: 0x008E5250
static int32_t Script_debugprint(lua_State* L) {
#ifdef WOWDECOMP_DEBUG_FEATURES
    // TODO: debug-only, compiled out of the 3.3.5 release build (body folds into the shared return-0 stub).
    // No 0.5.3 reference.
#endif
    return 0;
}

// VERIFY: 41518b2f auto
// OFFSET: 0x008E5250
static int32_t Script_debugdump(lua_State* L) {
#ifdef WOWDECOMP_DEBUG_FEATURES
    // TODO: debug-only, compiled out of the 3.3.5 release build (body folds into the shared return-0 stub).
    // No 0.5.3 reference.
#endif
    return 0;
}

// VERIFY: 7104531d auto
// OFFSET: 0x008E5250
static int32_t Script_debugbreak(lua_State* L) {
#ifdef WOWDECOMP_DEBUG_FEATURES
    // TODO: debug-only, compiled out of the 3.3.5 release build (body folds into the shared return-0 stub).
    // No 0.5.3 reference.
#endif
    return 0;
}

// VERIFY: 11b77409 auto
// OFFSET: 0x008E5250
static int32_t Script_debughook(lua_State* L) {
#ifdef WOWDECOMP_DEBUG_FEATURES
    // TODO: debug-only, compiled out of the 3.3.5 release build (body folds into the shared return-0 stub).
    // No 0.5.3 reference.
#endif
    return 0;
}

// VERIFY: 580c4aae auto
// OFFSET: 0x008E5250
static int32_t Script_debugtimestamp(lua_State* L) {
#ifdef WOWDECOMP_DEBUG_FEATURES
    // TODO: debug-only, compiled out of the 3.3.5 release build (body folds into the shared return-0 stub).
    // No 0.5.3 reference.
#endif
    return 0;
}

// STATIC: 0x00A443A8
const luaL_Reg s_extraFuncs[] = {
    { "setglobal", Script_setglobal },
    { "getglobal", Script_getglobal },
    { "strtrim", Script_strtrim },
    { "strsplit", Script_strsplit },
    { "strjoin", Script_strjoin },
    { "strreplace", Script_strreplace },
    { "strconcat", Script_strconcat },
    { "strlenutf8", Script_strlenutf8 },
    { "issecure", Script_issecure },
    { "issecurevariable", Script_issecurevariable },
    { "forceinsecure", Script_forceinsecure },
    { "securecall", Script_securecall },
    { "hooksecurefunc", Script_hooksecurefunc },
    { "debugload", Script_debugload },
    { "debuginfo", Script_debuginfo },
    { "debugprint", Script_debugprint },
    { "debugdump", Script_debugdump },
    { "debugbreak", Script_debugbreak },
    { "debughook", Script_debughook },
    { "debugtimestamp", Script_debugtimestamp },
    { "debugprofilestart", Script_debugprofilestart },
    { "debugprofilestop", Script_debugprofilestop },
    { "seterrorhandler", Script_seterrorhandler },
    { "geterrorhandler", Script_geterrorhandler },
    { "date", Script_date },
    { "time", Script_time },
    { "difftime", Script_difftime },
    { "debugstack", Script_debugstack },
    { "debuglocals", Script_debuglocals },
    { "scrub", Script_scrub },
    { nullptr, nullptr },
};
