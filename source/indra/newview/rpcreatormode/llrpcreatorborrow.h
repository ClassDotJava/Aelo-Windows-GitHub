/** Creator Mode: use the viewer's selection for a moment, then give it back. LGPL-2.1-only. */
#pragma once
#include "llselectmgr.h"
#include "llviewercontrol.h"
#include "llviewerobject.h"
#include "llviewerobjectlist.h"
#include <algorithm>
#include <string>
#include <vector>

namespace RPCreator
{
inline bool usable(const LLViewerObject* object) { return object && !object->isDead() && !object->isAvatar(); }
inline std::string inQuotes(const std::string& text) { return "\xE2\x80\x9C" + text + "\xE2\x80\x9D"; }
inline std::string count(S32 number, const std::string& one, const std::string& many)
{
    return std::to_string(number) + " " + (number == 1 ? one : many);
}

// Copying, moving, naming and taking all work on what is selected. This selects
// the things to change, and puts your own selection back afterwards.
class Borrow
{
public:
    explicit Borrow(const std::vector<LLViewerObject*>& list) : mLinked(gSavedSettings.getBOOL("EditLinkedParts"))
    {
        if (mLinked) gSavedSettings.setBOOL("EditLinkedParts", false);
        auto& manager = LLSelectMgr::instance();
        auto selection = manager.getSelection();
        for (auto it = selection->root_begin(); it != selection->root_end(); ++it)
            if (auto* object = (*it)->getObject()) mWas.push_back(object->getID());
        mSame = mWas.size() == list.size() && std::all_of(list.begin(), list.end(), [this](const LLViewerObject* object)
            { return std::find(mWas.begin(), mWas.end(), object->getID()) != mWas.end(); });
        if (mSame) return;
        manager.deselectAll();
        for (auto* object : list) if (usable(object)) manager.selectObjectAndFamily(object, true);
        mHold = manager.getSelection();
    }
    ~Borrow()
    {
        if (!mSame)
        {
            auto& manager = LLSelectMgr::instance();
            mHold = nullptr;
            manager.deselectAll();
            for (const auto& id : mWas)
                if (auto* object = gObjectList.findObject(id); usable(object)) manager.selectObjectAndFamily(object, true);
        }
        if (mLinked) gSavedSettings.setBOOL("EditLinkedParts", true);
    }
    Borrow(const Borrow&) = delete;
    Borrow& operator=(const Borrow&) = delete;
private:
    bool mLinked, mSame = false;
    std::vector<LLUUID> mWas;
    LLObjectSelectionHandle mHold;
};
}
