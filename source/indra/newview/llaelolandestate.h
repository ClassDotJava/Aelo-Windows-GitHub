#ifndef LL_AELO_LAND_ESTATE_H
#define LL_AELO_LAND_ESTATE_H

#include "llagent.h"
#include "llaurexarlv.h"
#include "llavatarnamecache.h"
#include "llbuycurrencyhtml.h"
#include "llcachename.h"
#include "llfloaterreg.h"
#include "llframetimer.h"
#include "llparcel.h"
#include "llstatusbar.h"
#include "lltabcontainer.h"
#include "lltextbox.h"
#include "llviewercontrol.h"
#include "llviewerparcelmgr.h"
#include "llviewerregion.h"

class LLAeloLandEstate final : public LLFloater
{
public:
    explicit LLAeloLandEstate(const LLSD& key) : LLFloater(key) {}

    static bool available()
    {
        return gSavedSettings.getBOOL("AeloLandEstateEnabled") && gAgent.getRegion() &&
            !AurexaRLV::blocked("showloc");
    }

    bool postBuild() override
    {
        getChild<LLUICtrl>("about")->setCommitCallback([this](LLUICtrl*, const LLSD&)
        {
            openAbout("land_general_panel");
        });
        getChild<LLUICtrl>("access")->setCommitCallback([this](LLUICtrl*, const LLSD&)
        {
            openAbout("land_access_panel");
        });
        getChild<LLUICtrl>("passes")->setCommitCallback([this](LLUICtrl*, const LLSD&)
        {
            openAbout("land_general_panel");
        });
        getChild<LLUICtrl>("objects")->setCommitCallback([this](LLUICtrl*, const LLSD&)
        {
            openAbout("land_objects_panel");
        });
        getChild<LLUICtrl>("media")->setCommitCallback([this](LLUICtrl*, const LLSD&)
        {
            openAbout("land_media_panel");
        });
        getChild<LLUICtrl>("audio")->setCommitCallback([this](LLUICtrl*, const LLSD&)
        {
            openAbout("land_audio_panel");
        });
        getChild<LLUICtrl>("estate")->setCommitCallback([](LLUICtrl*, const LLSD&)
        {
            if (available()) LLFloaterReg::showInstance("region_info");
        });
        getChild<LLUICtrl>("minimap")->setCommitCallback([](LLUICtrl*, const LLSD&)
        {
            if (available() && !AurexaRLV::blocked("showminimap"))
                LLFloaterReg::showInstance("mini_map");
        });
        getChild<LLUICtrl>("buy_linden")->setCommitCallback([](LLUICtrl*, const LLSD&)
        {
            if (available()) LLBuyCurrencyHTML::openCurrencyFloater();
        });
        getChild<LLUICtrl>("buy_land")->setCommitCallback([this](LLUICtrl*, const LLSD&)
        {
            beginPurchase(false);
        });
        getChild<LLUICtrl>("buy_for_group")->setCommitCallback([this](LLUICtrl*, const LLSD&)
        {
            beginPurchase(true);
        });
        return true;
    }

    void onOpen(const LLSD&) override
    {
        mFeedback.clear();
        refresh();
    }

    void onClose(bool) override
    {
        mSelecting = false;
        mSelection = nullptr;
    }

    void draw() override
    {
        const F64 now = LLFrameTimer::getElapsedSeconds();
        if (!available())
        {
            closeFloater();
            return;
        }
        if (now >= mNextRefresh)
        {
            mNextRefresh = now + .4;
            if (mSelecting) finishSelection(now);
            refresh();
        }
        LLFloater::draw();
    }

private:
    void openAbout(const char* tab)
    {
        if (!available())
        {
            return;
        }
        LLViewerParcelMgr::instance().selectParcelAt(gAgent.getPositionGlobal());
        if (auto* floater = LLFloaterReg::showInstance("about_land"))
        {
            if (auto* tabs = floater->findChild<LLTabContainer>("landtab"))
                tabs->selectTabByName(tab);
        }
    }

    void refresh()
    {
        if (!available())
        {
            return;
        }
        auto& manager = LLViewerParcelMgr::instance();
        auto* parcel = manager.getAgentParcel();
        if (!parcel || parcel->getLocalID() <= 0)
        {
            getChild<LLTextBox>("parcel_summary")->setText(std::string("Waiting for current parcel details."));
            getChild<LLUICtrl>("buy_land")->setEnabled(false);
            getChild<LLUICtrl>("buy_for_group")->setEnabled(false);
            getChild<LLUICtrl>("buy_linden")->setVisible(false);
            return;
        }
        std::string owner;
        if (parcel->getIsGroupOwned())
        {
            if (gCacheName) gCacheName->getGroupName(parcel->getOwnerID(), owner);
        }
        else if (parcel->getOwnerID().notNull())
        {
            LLAvatarName name;
            if (LLAvatarNameCache::get(parcel->getOwnerID(), &name))
                owner = name.getDisplayName();
        }
        if (owner.empty()) owner = parcel->isPublic() ? "Public land" : "Owner name loading";
        const S32 price = parcel->getSalePrice();
        const S32 balance = gStatusBar ? gStatusBar->getBalance() : 0;
        const bool for_sale = parcel->getForSale() && price >= 0;
        const bool funded = gStatusBar && balance >= price;
        std::string summary = parcel->getName() + " · " + gAgent.getRegion()->getName() +
            "\n" + owner + " · " + std::to_string(parcel->getArea()) + " m²";
        if (for_sale)
        {
            summary += "\nFor sale · L$" + std::to_string(price);
            if (gStatusBar)
            {
                summary += " · Balance L$" + std::to_string(balance);
                summary += funded ? " · After purchase L$" + std::to_string(balance - price)
                                  : " · Short L$" + std::to_string(S64(price) - balance);
            }
        }
        else
        {
            summary += "\nThis parcel is currently unavailable for purchase.";
        }
        if (!mFeedback.empty()) summary += "\n" + mFeedback;
        getChild<LLTextBox>("parcel_summary")->setText(summary);
        const bool ready = !mSelecting && for_sale && funded;
        getChild<LLUICtrl>("buy_land")->setEnabled(ready && manager.canAgentBuyParcel(parcel, false));
        getChild<LLUICtrl>("buy_for_group")->setEnabled(ready && manager.canAgentBuyParcel(parcel, true));
        getChild<LLUICtrl>("buy_linden")->setVisible(for_sale && !funded);
        getChild<LLUICtrl>("minimap")->setEnabled(!AurexaRLV::blocked("showminimap"));
        getChild<LLUICtrl>("passes")->setEnabled(parcel->getParcelFlag(PF_USE_PASS_LIST));
    }

    void beginPurchase(bool group)
    {
        if (mSelecting || !available())
        {
            return;
        }
        auto& manager = LLViewerParcelMgr::instance();
        auto* parcel = manager.getAgentParcel();
        if (!parcel || !parcel->getForSale() || !gStatusBar ||
            !manager.canAgentBuyParcel(parcel, group) ||
            gStatusBar->getBalance() < parcel->getSalePrice())
        {
            refresh();
            return;
        }
        mRegion = gAgent.getRegion()->getRegionID();
        mParcel = parcel->getLocalID();
        mOwner = parcel->getOwnerID();
        mPrice = parcel->getSalePrice();
        mArea = parcel->getArea();
        mAuthorized = parcel->getAuthorizedBuyerID();
        mGroup = group ? gAgent.getGroupID() : LLUUID::null;
        mBuyForGroup = group;
        mSelection = manager.selectParcelAt(gAgent.getPositionGlobal());
        mSelecting = mSelection.get() != nullptr;
        mSelectionDeadline = LLFrameTimer::getElapsedSeconds() + 6.;
        mFeedback = mSelecting ? "Verifying parcel and sale details…" :
            "Could not select this parcel. Move away from the boundary and try again.";
        refresh();
    }

    bool matchesSale(const LLParcel* parcel) const
    {
        return parcel && parcel->getForSale() && parcel->getLocalID() == mParcel &&
            parcel->getOwnerID() == mOwner && parcel->getSalePrice() == mPrice &&
            parcel->getArea() == mArea && parcel->getAuthorizedBuyerID() == mAuthorized;
    }

    void finishSelection(F64 now)
    {
        auto& manager = LLViewerParcelMgr::instance();
        auto* current = manager.getAgentParcel();
        auto* selected = mSelection->getParcel();
        const auto* selectedRegion = manager.getSelectionRegion();
        const bool same = gAgent.getRegion()->getRegionID() == mRegion && matchesSale(current) &&
            selectedRegion && selectedRegion->getRegionID() == mRegion &&
            (!mBuyForGroup || gAgent.getGroupID() == mGroup) &&
            mSelection.get() == manager.getParcelSelection().get();
        if (same && matchesSale(selected) &&
            manager.canAgentBuyParcel(selected, mBuyForGroup) && gStatusBar &&
            gStatusBar->getBalance() >= mPrice)
        {
            mSelecting = false;
            mFeedback.clear();
            manager.startBuyLand(mBuyForGroup);
            mSelection = nullptr;
        }
        else if (!same || now >= mSelectionDeadline)
        {
            mSelecting = false;
            mSelection = nullptr;
            mFeedback = "Parcel or sale details changed. Review them and try again.";
        }
    }

    LLParcelSelectionHandle mSelection;
    LLUUID mRegion, mOwner, mGroup, mAuthorized;
    S32 mParcel = -1, mPrice = 0, mArea = 0;
    F64 mNextRefresh = 0., mSelectionDeadline = 0.;
    bool mSelecting = false, mBuyForGroup = false;
    std::string mFeedback;
};

#endif
