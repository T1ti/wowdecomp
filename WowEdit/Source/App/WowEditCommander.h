#ifndef WOWEDIT_SOURCE_APP_WOWEDITCOMMANDER_H
#define WOWEDIT_SOURCE_APP_WOWEDITCOMMANDER_H

// The commander, after the Warcraft III World Editor's CCommander (port): runs editor commands (WowEditCommands.h)
// through the modules (WowEditModule.h) and puts the undoable changes they return on the undo stack.

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstdint>
#include "Engine/Source/Storm/H/stpl.h"
#include "WowEdit/Source/App/WowEditCommands.h"

class CWowEditModule;
class CWowEditUndoer;

class CWowEditCommander {
    public:
    explicit CWowEditCommander(CWowEditUndoer* undoer);
    ~CWowEditCommander();

    // Takes ownership.
    void AddModule(CWowEditModule* module);

    // Runs the command; false when no module runs it.
    bool DoCommand(int32_t command);
    // Editor command state: enabled and checked.
    void GetCommandStatus(int32_t command, bool* enabled, bool* checked);
    CWowEditUndoer* GetUndoer() const { return this->m_undoer; }

    private:
    CWowEditUndoer* m_undoer;
    TSGrowableArray<CWowEditModule*> m_modules;
};

#endif

#endif
