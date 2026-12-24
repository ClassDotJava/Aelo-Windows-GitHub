/** One person at a glance, for places that show somebody beside a list. LGPL-2.1-only. */
#pragma once

#include "llavatarpropertiesprocessor.h"
#include "lldate.h"
#include "llpanel.h"
#include "llrect.h"
#include "lluuid.h"
#include <functional>
#include <string>
#include <utility>
#include <vector>

class LLTextEditor;

// The short version of the profile window: picture, name, About and the facts,
// with the few things you do next. Search shows it beside its results.
class LLAeloPersonCard final : public LLPanel, public LLAvatarPropertiesObserver
{
public:
    ~LLAeloPersonCard() override;
    bool postBuild() override;
    void draw() override;
    bool handleMouseDown(S32 x, S32 y, MASK mask) override;
    bool handleHover(S32 x, S32 y, MASK mask) override;
    void processProperties(void* data, EAvatarProcessorType type) override;

    void show(const LLUUID& avatar);

    // "Premium", "Lifetime member", "Linden Lab employee"; the profile says the same.
    static std::string accountName(const LLAvatarData& person);

private:
    void place(S32 width, S32 height, bool self, bool friendNow);

    LLUUID mAvatar, mPartner;
    LLDate mBorn;
    bool mLoaded = false, mHideAge = false;
    F64 mNextAsk = 0.; // asks again until the profile answers
    std::string mAccount, mPayment;
    LLTextEditor* mAbout = nullptr;
    LLRect mAboutBox;
    std::vector<std::pair<LLRect, std::function<void()>>> mHits;
};
