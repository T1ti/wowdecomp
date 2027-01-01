#ifndef WOW_SOURCE_UI_UIBINDINGS_H
#define WOW_SOURCE_UI_UIBINDINGS_H

#include <cstddef>
#include <cstdint>
#include <windows.h>
#include "Engine/Source/Base/Status.h"
#include "Engine/Source/Event/Types.h"
#include "Engine/Source/Os/OsFile.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "WoW/Source/Ui/KEYBINDING.h"
#include "WoW/Source/Ui/MODIFIEDCLICK.h"
#include "WoW/Source/Ui/Types.h"

class CKeyEvent;
class CMouseEvent;
class CSimpleFrame;
class HASHKEY_STR;
class HASHKEY_STRI;
struct KEYBINDING;
struct KEYCOMMAND;
struct MODIFIEDCLICK;
struct MD5_CTX;
struct OVERRIDEKEYBINDING;
struct OVERRIDEKEYBINDINGENTRY;
class XMLNode;
struct lua_State;

struct BINDINGPREFIX {
    /* 0000 */ const char* m_prefix;
    /* 0004 */ uint32_t m_length;
};

struct KEYCOMMAND : public TSHashObject<KEYCOMMAND, HASHKEY_STRI> {
    /* 0018 */ int32_t index;
    /* 001C */ int32_t function;
    /* 0020 */ int32_t runOnUp;
    /* 0024 */ int32_t pressure;
    /* 0028 */ int32_t angle;

    KEYCOMMAND();
    ~KEYCOMMAND();
};

struct OVERRIDEKEYBINDINGENTRY : public TSLinkedNode<OVERRIDEKEYBINDINGENTRY> {
    /* 0008 */ void* m_owner;
    /* 000C */ KEYBINDING m_binding;
};

struct OVERRIDEKEYBINDING : public TSHashObject<OVERRIDEKEYBINDING, HASHKEY_STRI> {
    /* 0018 */ TSList<OVERRIDEKEYBINDINGENTRY> m_lists [2];
    /* 0030 */ TSList<OVERRIDEKEYBINDINGENTRY> m_freeList;

    ~OVERRIDEKEYBINDING();
    KEYBINDING* GetActiveBinding();
    void SetOverrideBinding(void* owner, int32_t priority, const char* command);
};

struct CLICKFRAME : public TSHashObject<CLICKFRAME, HASHKEY_STR> {
    /* 0018 */ CSimpleFrame* m_frame;
};

class CGUIBindingsStatus : public CStatus {
    public:
    virtual void Add(STATUS_TYPE severity, const char* format, ...);
};

class CGUIBindings {
    friend struct MODIFIEDCLICK; // (inferred) uses AddMetaPrefix
    public:
    // INLINED
    static CGUIBindings* GetActive() { return CGUIBindings::s_bindings; }
    static CGUIBindings* s_bindings;

    static void AddModifiers(uint32_t& modifiers, const char*& binding);
    static void Initialize();
    static char* KeyEventToString(const CKeyEvent& evt, char* binding, int32_t maxLen);
    static void LoadBindings();
    static void LoadBindings(BINDING_SET set, const char* data);
    static void LoadBindingsCallback(HOSFILE localFile, HOSFILE file, void* param);
    static char* MouseEventToString(const CMouseEvent& evt, char* string, int32_t maxLen);
    static void SaveBindings();
    static void SaveBindingsCallback(HOSFILE localFile, HOSFILE file, void* param);
    static void Shutdown();
    static void StripModifiers(uint32_t& modifiers, const char* binding);

    /* 0000 */ int32_t m_numCommands;
    /* 0004 */ int32_t m_numHiddenCommands;
    /* 0008 */ int32_t m_numModifiedClicks;
    /* 000C */ TSHashTable<KEYCOMMAND, HASHKEY_STRI> m_commands;
    /* 0034 */ TSHashTable<KEYBINDING, HASHKEY_STRI> m_bindings [4];
    /* 00D4 */ TSHashTable<OVERRIDEKEYBINDING, HASHKEY_STRI> m_overrideBindings;
    /* 00FC */ TSHashTable<MODIFIEDCLICK, HASHKEY_STRI> m_modifiedClicks;
    /* 0124 */ int32_t m_saveSet;
    /* 0128 */ uint32_t m_dirtySets;
    /* 012C */ int32_t m_keyStateOverride;
    /* 0130 */ uint32_t m_heldModifiers;
    /* 0134 */ uint32_t m_bindingModeMask;
    /* 0138 */ uint32_t m_bindingModeToggles;

    CGUIBindings();
    ~CGUIBindings();
    void AdjustCommandKeyIndices(BINDING_SET set, BINDING_MODE mode, const char* command, int32_t index);
    int32_t Bind(BINDING_SET set, BINDING_MODE mode, const char* key, const char* command);
    void ClearOverrideBindings(void* owner, bool checkPermission);
    void CopyBindings(BINDING_SET source, BINDING_SET dest);
    void EnableBindingMode(BINDING_MODE mode, BOOL enable);
    int32_t ExecCommand(const char* command, BOOL isDown, float pressure, BOOL allowPressure, BOOL isPressure, BOOL isAngle, float angle, float precision, const char* taint);
    int32_t ExecKey(uint32_t modifiers, const char* key, BOOL isDown, BOOL allowPressure, BINDING_MODE mode);
    void FinishLoadBindings();
    const char* GetBindingCommand(KEYBINDING* binding, BINDING_MODE mode);
    int32_t GetBindingIndex(KEYBINDING* binding, BINDING_MODE mode);
    void GetCommand(int32_t index, const char** command);
    const char* GetCommandAction(BINDING_MODE mode, const char* key, int32_t checkOverride);
    const char* GetCommandKey(BINDING_MODE mode, const char* command, int32_t index);
    KEYBINDING* GetKeyBinding(BINDING_MODE mode, const char* key);
    const char* GetModifiedClick(int32_t index);
    // INLINED: 12213 asserts "index >= 0 && index < GetNumCommands()".
    int32_t GetNumCommands() const {
        return this->m_numCommands;
    }

    int32_t GetNumCommandKeys(BINDING_SET set, BINDING_MODE mode, const char* command);
    KEYBINDING* GetReducedKeyBinding(BINDING_MODE mode, const char* key, char* reducedKey, uint32_t maxLength);
    BOOL IsModifiedClick(const char* action);
    int32_t Load(const char* file, MD5_CTX* md5, CStatus* status);
    void LoadBinding(const char* file, XMLNode* node, CStatus* status);
    void LoadModifiedClick(const char* file, XMLNode* node, CStatus* status);
    void SaveBindings(BINDING_SET set, HOSFILE file);
    void SetOverrideBinding(void* owner, int32_t priority, const char* key, const char* command, bool checkPermission);

    protected:
    static int32_t AddMetaPrefix(uint32_t modifiers, char*& binding, int32_t& maxLen);
};

CSimpleFrame* GetClickFrame(lua_State* L, const char* name, uint32_t length);
MOUSEBUTTON IndexToMouseButton(uint32_t index);
int32_t MouseButtonToIndex(uint32_t button);
MOUSEBUTTON StringToMouseButton(const char* string);

void UIBindingsRegisterScriptFunctions();
void UIBindingsUnegisterScriptFunctions();

#endif
