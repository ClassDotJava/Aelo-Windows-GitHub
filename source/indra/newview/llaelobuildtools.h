#ifndef LL_AELO_BUILD_TOOLS_H
#define LL_AELO_BUILD_TOOLS_H

#include "pipeline.h"
#include "lldrawpoolalpha.h"
#include "llaeloformlayout.h"
#include "llaelooriginmotion.h"
#include "rpcreatormode/llrpcreatormode.h"
#include "llbutton.h"
#include "llcheckboxctrl.h"
#include "llcombobox.h"
#include "lldraghandle.h"
#include "llresizebar.h"
#include "llresizehandle.h"
#include "llviewermenu.h"
#include "llfloateraurexarp.h" // AeloRPDraw: the theme's own corners
#include "llfloaterreg.h"
#include "llfloatertools.h"
#include "llkeyboard.h"
#include "llradiogroup.h"
#include "llselectmgr.h"
#include "llscrollbar.h"
#include "llslider.h"
#include "lltabcontainer.h"
#include "lltexturectrl.h"
#include "lllineeditor.h"
#include "llmenugl.h"
#include "llpanel.h"
#include "llrender2dutils.h"
#include "llspinctrl.h"
#include "lltextbox.h"
#include "lltexteditor.h"
#include "lltextureentry.h"
#include "llviewerobject.h"
#include "llviewercontrol.h"
#include "llviewertexture.h"
#include "lluicolortable.h"
#include "llaurexacomponents.h"
#include "llaurexathemepalette.h"
#include <array>
#include <algorithm>
#include <functional>
#include <initializer_list>
#include <vector>
#include <string_view>

class LLAeloBuildTools final : public LLFloaterTools
{
public:
    explicit LLAeloBuildTools(const LLSD& key) : LLFloaterTools(key) {}

    void onOpen(const LLSD& key) override
    {
        LLFloaterTools::onOpen(key);
        // Refresh native visibility/enabled state even when an existing tool
        // window is reopened after deselection or a different tool context.
        updatePopup(LLCoordGL(),gKeyboard?gKeyboard->currentMask(true):MASK_NONE);
        dirty();
    }

    bool creatorInspector() const { return mCreatorInspector; }
    void setCreatorInspector(bool on)
    {
        if (on == mCreatorInspector || !mStudio) return;
        mCreatorInspector = on;
        if (on)
        {
            mPreviousDrag = getCanDrag(); mPreviousBackground=isBackgroundVisible();setCanDrag(false);
            if(!mCreatorSurface)mCreatorSurface=addSurface(*this);
            mCreatorSurface->setShape(getLocalRect());mCreatorSurface->setVisible(true);setBackgroundVisible(false);
        }
        else
        {
            setCanDrag(mPreviousDrag);setBackgroundVisible(mPreviousBackground);
            delete mCreatorSurface;mCreatorSurface=nullptr;
            for(S32 index=0;index<S32(mFaces.size());++index)
            {mFaceThumbnailIDs[index].setNull();mFaces[index]->setImageOverlay(std::string{});}
            constexpr std::array labels{"General","Object","Features","Texture","Content"};
            for(S32 index=0;index<PANEL_COUNT;++index)mStudioTabs[index]->setLabel(labels[index]);
        }
        setTitle(on ? "Creator inspector" : "Edit Studio");
        layoutWorkspace(getRect().getWidth(), getRect().getHeight());
    }
    void creatorAction(const std::string& id)
    {
        if (!mTab) return;
        const char* panel = id == "texture" || id == "material" || id == "face" ? "Texture" :
            id == "script" || id == "content" ? "Contents" : id == "permissions" ? "General" :
            id == "features" ? "Features" : "Object";
        mTab->selectTabByName(panel);
        if (id == "move" || id == "rotate" || id == "scale" || id == "face")
        {
            const S32 index = id == "rotate" ? 1 : id == "scale" ? 2 : id == "face" ? 3 : 0;
            if (mRadioGroupEdit->setSelectedIndex(index)) mRadioGroupEdit->onCommit();
        }
        dirty();
        if (id == "texture" && mStudio)
        {
            // A disabled or loading swatch never becomes an unguarded write.
            if (auto* swatch = activeSwatch()) swatch->showPicker(true);
        }
    }
    void creatorFace(S32 face) { if (mStudio) chooseFace(face); }
    void creatorAllFaces() { if (mStudio) selectFaceSet(false); }

    bool postBuild() override
    {
        if (!LLFloaterTools::postBuild())
        {
            return false;
        }
        if (!gSavedSettings.getBOOL("AeloScrollableBuildTools") || !mTab)
        {
            // Classic Edit: one click back to Edit Studio, keeping the selection.
            if (mTab)
            {
                const S32 width = getRect().getWidth(), height = getRect().getHeight();
                auto* back = button(*this, "classic_to_studio", "Edit Studio", LLRect(width - 150, height - 3, width - 58, height - 21),
                    "Go back to Edit Studio; your object selection is kept.", [] { RPCreatorMode::classic(false); });
                back->setFollows(FOLLOWS_RIGHT | FOLLOWS_TOP);
            }
            return true;
        }

        setTitle("Edit Studio");
        setShortTitle("EDIT STUDIO");
        {
            // Native controls Edit Studio keeps for their state and callbacks
            // but does not show live here: never drawn, never hit, still
            // "visible" to the tool code. (They used to sit off to the left of
            // the window, where they floated over the world.)
            LLView::Params params;
            params.name("edit_studio_parking");
            params.mouse_opaque(false);
            params.rect(LLRect());
            mParking = new Parking(params);
            addChild(mParking);
        }
        addStudioHeader();
        mTextStatus->setColor(LLUIColorTable::instance().getColor("AurexaText"));
        mTextSelectionCount->setColor(LLUIColorTable::instance().getColor("AurexaMuted"));
        mTextSelectionFaces->setColor(LLUIColorTable::instance().getColor("AurexaMuted"));
        mTextSelectionEmpty->setColor(LLUIColorTable::instance().getColor("AurexaMuted"));
        addStudioNavigation();
        mBtnLink->setToolTip(LLStringExplicit("Link selected objects. You need at least two modifiable objects you can link."));
        mBtnUnlink->setToolTip(LLStringExplicit("Unlink the selected objects or parts of a modifiable linkset."));
        mHint = caption(*this, "Choose a tool. Ctrl+Alt+K searches commands.", false);
        mLandPanel = findChild<LLPanel>("land info panel");
        mTab->setTabsHidden(true);
        for (S32 index = 0; index < mTab->getTabCount(); ++index)
        {
            if (auto* panel = mTab->getPanelByIndex(index))
            {
                if (panel->getName() == "Texture")
                    addTextureTools(*panel);
                if (auto* scroll = AeloFormLayout::makeScrollable(*panel, "build_panel", 0, true))
                {
                    scroll->setMouseOpaque(false);
                    mPages.push_back({panel, scroll, panel->findChild<LLPanel>("build_panel_content"), {}, {}, {}, 0});
                    preparePage(mPages.back());
                }
            }
        }
        if (mLandPanel)
        {
            mLandPanel->setFollows(FOLLOWS_ALL);
            AeloFormLayout::makeScrollable(*mLandPanel, "build_panel", 0, true);
        }
        mTab->setFollows(FOLLOWS_ALL);
        setCanResize(true);
        setResizeLimits(minimumWidth, minimumHeight);
        mStudio = true;
        setMouseOpaque(false);
        reshape(llmax(470, getRect().getWidth()), llmax(650, getRect().getHeight()));
        return true;
    }

    void reshape(S32 width, S32 height, bool calledFromParent = true) override
    {
        LLFloaterTools::reshape(width, height, calledFromParent);
        if (mStudio && !isMinimized())
        {
            layoutWorkspace(width, height);
        }
    }

    bool handleDragAndDrop(S32 x, S32 y, MASK mask, bool drop, EDragAndDropType type,
        void* cargo, EAcceptance* accept, std::string& tooltip) override
    {
        if (mStudio && !isMinimized())
        {
            S32 hovered = -1;
            for (S32 index = 0; index < PANEL_COUNT; ++index)
            {
                const auto* tab = mStudioTabs[index];
                if (tab->getVisible() && tab->getEnabled() && tab->getRect().pointInRect(x, y))
                {
                    hovered = index;
                    break;
                }
            }
            const F64 now = LLFrameTimer::getElapsedSeconds();
            if (hovered != mDragTab || now - mDragTabLast > .20)
            {
                mDragTab = hovered;
                mDragTabSince = now;
            }
            mDragTabLast = now;
            if (!drop && hovered >= 0 && hovered != mTab->getCurrentPanelIndex() && now - mDragTabSince >= .35)
                mTab->selectTab(hovered);
        }
        return LLFloaterTools::handleDragAndDrop(x, y, mask, drop, type, cargo, accept, tooltip);
    }

    bool handleMouseDown(S32 x, S32 y, MASK mask) override
    {
        if (mStudio && !isMinimized() && (mInspectInput || (mask & MASK_ALT)))
        {
            const auto* target = studioControlAt(*this, x, y);
            if (mInspectInput)
                mHint->setText(target ? "Input: " + target->getName() : "Input: open area");
            if ((mask & MASK_ALT) && !target) return false;
        }
        const bool handled = LLFloaterTools::handleMouseDown(x, y, mask);
        return handled || mStudio;
    }

    bool hasStudioControlAt(S32 screenX, S32 screenY) const
    {
        if (!mStudio || isMinimized() || !isInVisibleChain()) return false;
        if (AeloOriginMotion::enabled() && !mapOriginPointer(screenX, screenY)) return false;
        S32 x, y;
        screenPointToLocal(screenX, screenY, &x, &y);
        return getLocalRect().pointInRect(x, y) && studioControlAt(*this, x, y);
    }

    bool handleScrollWheel(S32 x, S32 y, S32 clicks) override
    {
        if (!mStudio || isMinimized()) return LLFloaterTools::handleScrollWheel(x, y, clicks);

        // Scroll the property sheet before its inline fields can change an object.
        // Contents has its own inventory scroller and keeps native dispatch.
        for (const auto& page : mPages)
        {
            if (!page.scroll->isInVisibleChain() || page.panel->getName() == "Contents") continue;
            LLRect viewport;
            page.scroll->localRectToOtherView(page.scroll->getLocalRect(), &viewport, this);
            if (!viewport.pointInRect(x, y)) continue;
            if (auto* bar = page.scroll->findChild<LLScrollbar>("scrollable vertical"); bar && bar->isAvailable())
            {
                bar->handleScrollWheel(0, 0, clicks);
                page.scroll->getContentWindowRect();
            }
            return true;
        }
        LLFloaterTools::handleScrollWheel(x, y, clicks);
        return true;
    }

    void draw() override
    {
        if (mStudio && !isMinimized())
        {
            auto& selection = LLSelectMgr::instance();
            mUndo->setEnabled(selection.canUndo());
            mRedo->setEnabled(selection.canRedo());
            // Dragging an object refreshes the native panels every frame. The
            // studio's own buttons, labels and face strip follow at 10 Hz; the
            // native option controls the tool code re-shows each frame are
            // still hidden every frame so nothing flickers.
            const F64 now = LLFrameTimer::getElapsedSeconds();
            if (now >= mNextRefresh)
            {
                mNextRefresh = now + .1;
                updateNavigation();
                if (mTexture && mTexture->isInVisibleChain()) updateFaceButtons();
            }
            else applyOptionVisibility(mRadioGroupEdit->getVisible());
            for (auto& page : mPages)
                if (page.panel->isInVisibleChain()) layoutPage(page);
        }
        LLFloaterTools::draw();
    }

private:
    static constexpr S32 minimumWidth = 520; // room for search beside the header switches
    static constexpr S32 minimumHeight = 470;
    struct Section
    {
        LLTextBox* title = nullptr;
        LLView* surface = nullptr;
    };
    struct Page
    {
        LLPanel* panel;
        LLScrollContainer* scroll;
        LLPanel* content;
        std::vector<Section> sections;
        std::vector<LLView*> controls;
        std::vector<bool> visibility;
        S32 width = 0;
        F64 nextReflow = 0.;
    };
    bool mStudio = false;
    LLView* mParking = nullptr;
    std::vector<LLView*> mPlaced; // what the last layout pass put on the window
    LLButton* mMore = nullptr;
    std::array<LLButton*, 6> mQuick{};
    bool mCreatorInspector = false, mPreviousDrag = true, mPreviousBackground = true;
    LLView* mCreatorSurface = nullptr;
    S32 mDragTab = -1;
    F64 mDragTabSince = 0., mDragTabLast = 0.;
    LLPanel* mLandPanel = nullptr;
    LLView* mToolSurface = nullptr;
    LLView* mSelectionSurface = nullptr;
    LLButton* mClassic = nullptr;
    LLButton* mHighlightSwitch = nullptr; // one click: all edit highlights on or off
    LLComboBox* mToolRailLayout = nullptr;
    LLTextBox* mScopeCaption = nullptr;
    LLTextBox* mHint = nullptr;
    std::array<LLButton*, 4> mTransformButtons{};
    std::array<LLButton*, 4> mEditOptions{};
    LLButton* mEditLinked = nullptr;
    // Highlights: selection outlines, the selection beam and transparent prims.
    LLCheckBoxCtrl* mCheckOutlines = nullptr;
    LLCheckBoxCtrl* mCheckBeam = nullptr;
    LLCheckBoxCtrl* mCheckTransparent = nullptr;
    LLComboBox* mSelectionScope = nullptr;
    S32 mOpenEditOption = -1;
    bool mInspectInput = false;
    std::array<LLButton*, PANEL_COUNT> mStudioTabs{};
    std::array<LLButton*, 3> mMaterialChannels{};
    LLRadioGroup* mMaterialRadio = nullptr;
    std::vector<Page> mPages;
    LLLineEditor* mFind = nullptr;
    LLButton* mUndo = nullptr;
    LLButton* mRedo = nullptr;
    LLHandle<LLContextMenu> mCommandMenu;
    LLPanel* mTexture = nullptr;
    LLSpinCtrl* mOffsetU = nullptr;
    LLSpinCtrl* mOffsetV = nullptr;
    std::array<LLTextureCtrl*, 4> mSwatches{};
    F64 mNextRefresh = 0.;
    LLButton* mTexturePicker = nullptr;
    LLTextBox* mFaceStatus = nullptr;
    std::array<LLButton*, 8> mFaces{};
    std::array<LLUUID, 8> mFaceThumbnailIDs{};
    LLButton* mAllFaces = nullptr;
    LLButton* mInvertFaces = nullptr;
    LLButton* mPreviousFaces = nullptr;
    LLButton* mNextFaces = nullptr;
    LLButton* mResetUV = nullptr;
    S32 mFacePage = 0;
    LLUUID mFaceObject;

    static const LLView* studioControlAt(const LLView& parent, S32 x, S32 y)
    {
        for (const auto* child : *parent.getChildList())
        {
            if (!child->getVisible() || !child->getRect().pointInRect(x, y)) continue;
            const auto& box = child->getRect();
            if (const auto* target = studioControlAt(*child, x - box.mLeft, y - box.mBottom)) return target;
            if (child->getMouseOpaque() && !dynamic_cast<const LLPanel*>(child) &&
                !dynamic_cast<const LLScrollContainer*>(child) && !dynamic_cast<const LLTabContainer*>(child))
                return child;
        }
        return nullptr;
    }
    class UVPreview final : public LLUICtrl
    {
    public:
        UVPreview(const LLUICtrl::Params& params, LLAeloBuildTools& studio)
            : LLUICtrl(params), mStudio(studio) {}

        void draw() override
        {
            const LLRect box = getLocalRect();
            const auto& colors = LLUIColorTable::instance();
            const LLColor4 paper = colors.getColor("AurexaControl").get();
            const LLColor4 edge = colors.getColor("AurexaMuted").get();
            gl_rect_2d(box, paper);
            if (const auto* face = mStudio.previewFace())
            {
                if (face->getID() != mTextureID)
                {
                    mTextureID = face->getID();
                    mTexture = LLViewerTextureManager::getFetchedTexture(mTextureID);
                }
                if (mTexture && !mTexture->isMissingAsset())
                {
                    mTexture->addTextureStats(F32(box.getWidth() * box.getHeight()));
                    if (mTexture->getDiscardLevel() >= 0)
                    {
                        const F32 u = face->getOffsetS(), v = face->getOffsetT();
                        const F32 su = face->getScaleS() * .5f, sv = face->getScaleT() * .5f;
                        const F32 c = std::cos(face->getRotation()), s = std::sin(face->getRotation());
                        const std::array<F32, 4> x{-su, su, su, -su}, y{-sv, -sv, sv, sv};
                        const std::array<S32, 4> px{1, box.mRight - 1, box.mRight - 1, 1};
                        const std::array<S32, 4> py{1, 1, box.mTop - 1, box.mTop - 1};
                        auto* unit = gGL.getTexUnit(0);
                        if (unit->bind(mTexture.get()))
                        {
                            // Addressing belongs to the shared texture. Restore it after drawing this preview.
                            const auto address = mTexture->getAddressMode();
                            gGL.flush();
                            unit->setTextureAddressMode(LLTexUnit::TAM_WRAP);
                            gGL.color4f(1.f, 1.f, 1.f, 1.f);
                            gGL.begin(LLRender::TRIANGLES);
                            for (const size_t i : {0u, 1u, 2u, 0u, 2u, 3u})
                            {
                                gGL.texCoord2f(.5f + u + c * x[i] - s * y[i], .5f + v + s * x[i] + c * y[i]);
                                gGL.vertex2i(px[i], py[i]);
                            }
                            gGL.end();
                            gGL.flush();
                            unit->setTextureAddressMode(address);
                            unit->unbind(LLTexUnit::TT_TEXTURE);
                        }
                    }
                }
            }
            gl_rect_2d(box, edge, false);
            if(mStudio.mCreatorInspector&&mStudio.previewFace())
            {
                const auto ink=LLUIColorTable::instance().getColor("AurexaText").get();
                gl_rect_2d(box.mRight-12,12,box.mRight-2,2,ink);
                const S32 mid=box.getWidth()/2;
                gl_rect_2d(mid-5,box.mTop-2,mid+5,box.mTop-12,ink);
            }
        }

        bool handleMouseDown(S32 x, S32 y, MASK) override
        {
            const auto* face = mStudio.previewFace();
            auto* object = mStudio.faceObject();
            if (!face || !object) return false;
            mObject = object->getID();
            mFace = mStudio.previewFaceIndex();
            mX = x;
            mY = y;
            mU = face->getOffsetS();
            mV = face->getOffsetT();
            mScaleU=face->getScaleS();mScaleV=face->getScaleT();mRotation=face->getRotation();
            mOperation=mStudio.mCreatorInspector&&x>=getRect().getWidth()-16&&y<=16?1:
                mStudio.mCreatorInspector&&std::abs(x-getRect().getWidth()/2)<=12&&y>=getRect().getHeight()-16?2:0;
            mLastUpdate = -1.;
            gFocusMgr.setMouseCapture(this);
            return true;
        }

        bool handleHover(S32 x, S32 y, MASK mask) override
        {
            if (!hasMouseCapture()) return LLUICtrl::handleHover(x, y, mask);
            apply(x, y, false);
            return true;
        }

        bool handleMouseUp(S32 x, S32 y, MASK) override
        {
            if (!hasMouseCapture()) return false;
            apply(x, y, true);
            gFocusMgr.setMouseCapture(nullptr);
            return true;
        }

    private:
        void apply(S32 x, S32 y, bool final)
        {
            const auto* object = mStudio.faceObject();
            if (!object || object->getID() != mObject || mStudio.previewFaceIndex() != mFace ||
                !mStudio.previewFace() || (x == mX && y == mY && mLastUpdate < 0.)) return;
            const F64 now = LLFrameTimer::getElapsedSeconds();
            if (!final && mLastUpdate >= 0. && now - mLastUpdate < .085) return;
            if(mOperation)
            {
                if(mLastUpdate>=0.&&x==mLastX&&y==mLastY)return;
                const F32 amount=F32(x-mX+y-mY)/llmax(1.f,F32(getRect().getWidth()));
                const F32 factor=std::pow(2.f,amount*2.f);
                const F32 angle=mRotation+amount*F_PI;
                if(!mStudio.commitUVTransform(mU,mV,mOperation==1?mScaleU*factor:mScaleU,
                    mOperation==1?mScaleV*factor:mScaleV,mOperation==2?angle:mRotation))return;
                mLastUpdate=now;mLastX=x;mLastY=y;return;
            }
            const F32 nextU = std::remainder(mU + F32(x - mX) / F32(getRect().getWidth()), 1.f);
            const F32 nextV = std::remainder(mV + F32(y - mY) / F32(getRect().getHeight()), 1.f);
            if (mLastUpdate >= 0. && nextU == mLastU && nextV == mLastV) return;
            if (!mStudio.commitUVOffset(nextU, nextV)) return;
            mLastUpdate = now;
            mLastU = nextU;
            mLastV = nextV;
        }

        LLAeloBuildTools& mStudio;
        LLUUID mTextureID, mObject;
        LLPointer<LLViewerFetchedTexture> mTexture;
        S32 mFace = -1, mX = 0, mY = 0, mLastX = 0, mLastY = 0, mOperation = 0;
        F32 mU = 0.f, mV = 0.f, mLastU = 0.f, mLastV = 0.f;
        F32 mScaleU=1.f,mScaleV=1.f,mRotation=0.f;
        F64 mLastUpdate = -1.;
    };
    UVPreview* mUVPreview = nullptr;

    class Surface final : public LLView
    {
    public:
        Surface(const LLView::Params& params, bool accent) : LLView(params), mAccent(accent) {}
        void draw() override
        {
            const auto& palette = AurexaThemePalette::current();
            const auto outline = AurexaProfileDraw::mix(palette.surface, mAccent ? palette.accent : palette.frame, .42f);
            const auto fill = AurexaProfileDraw::mix(palette.surface, mAccent ? palette.accent : palette.text,
                mAccent ? .09f : .035f);
            const F32 alpha = getDrawContext().mAlpha;
            LLRect bounds = getLocalRect();
            AeloRPDraw::rounded(bounds, 10.f, outline % alpha, outline % alpha);
            bounds.stretch(-1);
            AeloRPDraw::rounded(bounds, 9.f, fill % alpha, palette.surface % alpha);
        }

    private:
        bool mAccent;
    };

    class Parking final : public LLView
    {
    public:
        explicit Parking(const LLView::Params& params) : LLView(params) {}
        void draw() override {}
        bool handleToolTip(S32, S32, MASK) override { return false; }
    };

    // Keeps a native control working without showing it.
    void park(LLView* view)
    {
        if (view && mParking && view != mParking && view->getParent() != mParking) mParking->addChild(view);
    }

    // Before a layout pass: everything parked comes back, except the native
    // edit radio group, whose visible buttons are drawn by Edit Studio.
    void unparkAll()
    {
        if (!mParking) return;
        const std::vector<LLView*> parked(mParking->getChildList()->begin(), mParking->getChildList()->end());
        for (auto* view : parked)
            if (view != mRadioGroupEdit) addChild(view);
    }

    // After a layout pass: a native control the layout did not place still sits
    // where the stock 295-pixel window had it, over or outside this window.
    void parkStrays()
    {
        if (!mParking) return;
        std::vector<LLView*> strays;
        for (auto* child : *getChildList())
        {
            if (child == mParking || !dynamic_cast<LLUICtrl*>(child)) continue;
            if (dynamic_cast<LLDragHandle*>(child) || dynamic_cast<LLResizeBar*>(child) || dynamic_cast<LLResizeHandle*>(child)) continue;
            if (child->getName().rfind("llfloater_", 0) == 0) continue;
            if (std::find(mPlaced.begin(), mPlaced.end(), child) != mPlaced.end()) continue;
            strays.push_back(child);
        }
        for (auto* view : strays) park(view);
    }

    static LLView* addSurface(LLView& parent, bool accent = false)
    {
        LLView::Params params;
        params.name("studio_section_surface");
        params.mouse_opaque(false);
        params.follows.flags(FOLLOWS_NONE);
        auto* surface = new Surface(params, accent);
        parent.addChildInBack(surface);
        return surface;
    }

    static LLTextBox* caption(LLView& parent, const std::string& text, bool heading = false)
    {
        LLTextBox::Params params;
        params.name("studio_section_heading");
        params.font(heading ? LLFontGL::getFontSansSerifBold() : LLFontGL::getFontSansSerifSmall());
        params.text_color(LLUIColorTable::instance().getColor(heading ? "AurexaText" : "AurexaMuted"));
        params.mouse_opaque(false);
        auto* label = LLUICtrlFactory::create<LLTextBox>(params);
        label->setText(text);
        parent.addChild(label);
        return label;
    }

    void place(LLView* view, S32 x, S32 top, S32 width, S32 height)
    {
        if (view)
        {
            if (view->getParent() == this) mPlaced.push_back(view);
            view->setFollowsNone();
            if (auto* spin = dynamic_cast<LLSpinCtrl*>(view))
            {
                if (auto* editor = spin->findChild<LLLineEditor>("SpinCtrl Editor"))
                {
                    // The native UV labels reserve nearly 200 pixels. Refit
                    // the label, arrows and editor when a row has two fields.
                    const LLRect oldEditor = editor->getRect();
                    if (auto* label = spin->findChild<LLTextBox>("SpinCtrl Label"))
                    {
                        const S32 labelWidth = llmin(label->getRect().getWidth(), llmax(10, width - 60));
                        const S32 delta = labelWidth - label->getRect().getWidth();
                        if (delta)
                        {
                            label->reshape(labelWidth, label->getRect().getHeight(), true);
                            for (auto* child : *spin->getChildList())
                                if (child != label && child != editor) child->translate(delta, 0);
                            editor->setOrigin(oldEditor.mLeft + delta, oldEditor.mBottom);
                        }
                    }
                    editor->setFollows(FOLLOWS_LEFT | FOLLOWS_RIGHT | FOLLOWS_BOTTOM);
                    view->setShape(LLRect(x, top, x + width, top - height));
                    const LLRect bounds = editor->getRect();
                    editor->reshape(llmax(24, width - bounds.mLeft), bounds.getHeight(), true);
                    return;
                }
            }
            view->setShape(LLRect(x, top, x + width, top - height));
        }
    }

    static void styleButton(LLButton& control)
    {
        control.setFont(LLFontGL::getFontSansSerifSmall());
        control.setUnselectedLabelColor(LLUIColorTable::instance().getColor("AurexaText"));
        control.setSelectedLabelColor(LLUIColorTable::instance().getColor("AurexaSelectedInk"));
        control.setUseEllipses(true);
    }

    template<typename Callback>
    static LLButton* button(LLView& parent, const char* name, const std::string& label,
        const LLRect& rect, const char* hint, Callback callback)
    {
        LLButton::Params params;
        params.name(name);
        params.label(label);
        params.rect(rect);
        params.tool_tip(hint);
        params.hover_hand_cursor(true);
        auto* result = LLUICtrlFactory::create<LLButton>(params);
        styleButton(*result);
        result->setFollows(FOLLOWS_TOP | FOLLOWS_LEFT);
        result->setClickedCallback([callback](LLUICtrl*, const LLSD&) { callback(); });
        parent.addChild(result);
        return result;
    }

    void addStudioHeader()
    {
        constexpr S32 y = 40;
        LLLineEditor::Params params;
        params.name("edit_studio_find");
        params.rect(LLRect(7, y, 132, y - 25));
        mFind = LLUICtrlFactory::create<LLLineEditor>(params);
        mFind->setLabel(LLStringExplicit("Find a property…"));
        mFind->setToolTip(LLStringExplicit("Ctrl+Shift+F finds a property. Ctrl+Alt+K searches commands."));
        mFind->setFollows(FOLLOWS_TOP | FOLLOWS_LEFT);
        mFind->setCommitCallback([this](LLUICtrl*, const LLSD&) { findProperty(); });
        addChild(mFind);
        mUndo = button(*this, "edit_studio_undo", "Undo", LLRect(138, y, 184, y - 25),
            "Undo the last object edit where the simulator supports it.", [] {
                auto& manager = LLSelectMgr::instance();
                if (manager.canUndo()) manager.undo();
            });
        mRedo = button(*this, "edit_studio_redo", "Redo", LLRect(189, y, 235, y - 25),
            "Redo the last undone object edit.", [] {
                auto& manager = LLSelectMgr::instance();
                if (manager.canRedo()) manager.redo();
            });
        mHighlightSwitch = button(*this, "edit_studio_highlights", "Highlights on", LLRect(308, y, 398, y - 25),
            "Turn selection outlines, the selection beam and the transparent tint on or off together.", [this] {
                const bool any = gSavedSettings.getBOOL("RenderHighlightSelections") || gSavedSettings.getBOOL("ShowSelectionBeam") ||
                    LLDrawPoolAlpha::sShowDebugAlpha;
                const bool on = !any;
                gSavedSettings.setBOOL("AeloEditOutlines", on);
                gSavedSettings.setBOOL("RenderHighlightSelections", on);
                gSavedSettings.setBOOL("ShowSelectionBeam", on);
                if (!on && LLDrawPoolAlpha::sShowDebugAlpha)
                {
                    LLDrawPoolAlpha::sShowDebugAlpha = false;
                    gPipeline.rebuildDrawInfo();
                }
                updateNavigation();
            });
        mClassic = button(*this, "edit_studio_classic", "Classic", LLRect(240, y, 303, y - 25),
            "Switch to Classic Edit now; your object selection is preserved.", [] {
                RPCreatorMode::classic();
            });
        LLComboBox::Params rail;
        rail.name("edit_studio_rail_layout");
        rail.tool_tip("Choose a left rail, a top row, or an icons-only rail.");
        mToolRailLayout = LLUICtrlFactory::create<LLComboBox>(rail);
        mToolRailLayout->add("Left rail", LLSD(0));
        mToolRailLayout->add("Top row", LLSD(1));
        mToolRailLayout->add("Icons only", LLSD(2));
        mToolRailLayout->setCurrentByIndex(llclamp(gSavedSettings.getS32("AeloBuildToolRailLayout"), 0, 2));
        mToolRailLayout->setCommitCallback([this](LLUICtrl*, const LLSD& value) {
            gSavedSettings.setS32("AeloBuildToolRailLayout", value.asInteger());
            layoutWorkspace(getRect().getWidth(), getRect().getHeight());
        });
        addChild(mToolRailLayout);
        mMore = button(*this, "edit_studio_more", "More \xE2\x96\xBE", LLRect(), "Classic Edit, highlights, tool layout and every command.",
            [this] { showCommands(mMore); });
    }

    bool showCommands(LLView* anchor = nullptr)
    {
        if (!LLMenuGL::sMenuContainer) return false;
        auto* menu = mCommandMenu.get();
        if (!menu)
        {
            LLContextMenu::Params params;
            params.name("edit_studio_commands");
            menu = LLUICtrlFactory::create<LLContextMenu>(params);
            LLMenuGL::sMenuContainer->addChild(menu);
            mCommandMenu = menu->getHandle();
        }
        menu->deleteAllChildren();
        const auto add = [&](const char* label, LLUICtrl* target, bool focusOnly = false) {
            LLMenuItemCallGL::Params params;
            params.name(label);
            params.label(label);
            auto* command = LLUICtrlFactory::create<LLMenuItemCallGL>(params);
            command->setEnabled(target->isInVisibleChain() && target->isInEnabledChain());
            command->setClickCallback([target = target->getHandle(), focusOnly](LLUICtrl*, const LLSD&) {
                if (auto* control = dynamic_cast<LLUICtrl*>(target.get()))
                {
                    if (!control->isInVisibleChain() || !control->isInEnabledChain()) return;
                    if (focusOnly) control->setFocus(true);
                    else control->onCommit();
                }
            });
            menu->addChild(command);
        };
        add("Find a property", mFind, true);
        add("Undo", mUndo);
        add("Redo", mRedo);
        add("Focus camera", mBtnFocus);
        add("Grab", mBtnMove);
        add("Edit", mBtnEdit);
        add("Create", mBtnCreate);
        add("Land", mBtnLand);
        add("Link", mBtnLink);
        add("Unlink", mBtnUnlink);
        LLMenuItemCallGL::Params inspect;
        inspect.name("edit_studio_inspect_input");
        inspect.label(mInspectInput ? "Stop inspecting input" : "Inspect input targets");
        auto* command = LLUICtrlFactory::create<LLMenuItemCallGL>(inspect);
        command->setClickCallback([handle = getHandle()](LLUICtrl*, const LLSD&) {
            if (auto* studio = dynamic_cast<LLAeloBuildTools*>(handle.get()))
            {
                studio->mInspectInput = !studio->mInspectInput;
                studio->mHint->setText(LLStringExplicit("Click a control to see its input target."));
                studio->updateNavigation();
            }
        });
        menu->addChild(command);
        const auto item = [&](const std::string& label, std::function<void()> fn)
        {
            LLMenuItemCallGL::Params params;
            params.name(label);
            params.label(label);
            auto* entry = LLUICtrlFactory::create<LLMenuItemCallGL>(params);
            entry->setClickCallback([fn](LLUICtrl*, const LLSD&) { fn(); });
            menu->addChild(entry);
        };
        menu->addSeparator();
        item("Reset scripts", [] { resetScripts(); });
        menu->addSeparator();
        const bool highlights = gSavedSettings.getBOOL("RenderHighlightSelections") || gSavedSettings.getBOOL("ShowSelectionBeam") ||
            LLDrawPoolAlpha::sShowDebugAlpha;
        item(highlights ? "Turn highlights off" : "Turn highlights on", [this] { mHighlightSwitch->onCommit(); });
        constexpr std::array layouts{"Tools on the left", "Tools in a top row", "Tools as icons only"};
        const S32 current = llclamp(gSavedSettings.getS32("AeloBuildToolRailLayout"), 0, 2);
        for (S32 index = 0; index < 3; ++index)
            item(std::string(index == current ? "\xE2\x9C\x93 " : "     ") + layouts[index], [this, index] {
                gSavedSettings.setS32("AeloBuildToolRailLayout", index);
                mToolRailLayout->setCurrentByIndex(index);
                layoutWorkspace(getRect().getWidth(), getRect().getHeight());
            });
        menu->addSeparator();
        item("Switch to Classic Edit", [] { RPCreatorMode::classic(); });
        LLMenuGL::showPopup(anchor ? anchor : mFind, menu, 0, 0);
        return true;
    }

    static constexpr std::array toolLabels{"Focus", "Grab", "Edit", "Create", "Land"};

    void addStudioNavigation()
    {
        mToolSurface = addSurface(*this, true);
        mSelectionSurface = addSurface(*this);
        mScopeCaption = caption(*this, "Selection", true);
        const std::array<LLButton*, 5> tools{mBtnFocus, mBtnMove, mBtnEdit, mBtnCreate, mBtnLand};
        constexpr std::array toolHints{"Focus camera · Alt", "Grab or move objects", "Edit object properties",
            "Create an object", "Select or edit land"};
        for (size_t index = 0; index < tools.size(); ++index)
        {
            auto& tool = *tools[index];
            if (const auto icon = tool.getImageOverlay())
                tool.setImageOverlay(icon->getName(), LLFontGL::LEFT);
            tool.setUseEllipses(true);
            tool.setToolTip(LLStringExplicit(toolHints[index]));
            styleButton(tool);
        }
        constexpr std::array transforms{"Move", "Rotate", "Stretch", "Select face"};
        for (S32 index = 0; index < S32(transforms.size()); ++index)
        {
            const auto name = "studio_transform_" + std::to_string(index);
            mTransformButtons[index] = button(*this, name.c_str(), transforms[index], LLRect(),
                "Choose the active editing tool.", [this, index] {
                    if (mRadioGroupEdit->setSelectedIndex(index))
                        mRadioGroupEdit->onCommit();
                });
        }
        // Keep the original radio state and callback for shortcuts and native tool changes.
        mRadioGroupEdit->setTabStop(false);
        constexpr std::array optionLabels{"Snap", "Stretch", "Scope", "Highlights"};
        for (S32 index = 0; index < S32(optionLabels.size()); ++index)
        {
            const auto name = "studio_edit_options_" + std::to_string(index);
            mEditOptions[index] = button(*this, name.c_str(), optionLabels[index], LLRect(),
                "Show or hide these options.", [this, index] {
                    mOpenEditOption = mOpenEditOption == index ? -1 : index;
                    mNextRefresh = 0.;
                    updateNavigation();
                });
        }
        // Edit linked: one click to pick single parts of a linkset, always in view.
        mEditLinked = button(*this, "studio_edit_linked", "Edit linked", LLRect(),
            "Select and edit single parts of a linkset instead of the whole object.", [this] {
                mCheckSelectIndividual->set(!mCheckSelectIndividual->get());
                mCheckSelectIndividual->onCommit();
                mNextRefresh = 0.;
                updateNavigation();
            });
        LLComboBox::Params scope;
        scope.name("studio_selection_scope");
        scope.tool_tip("Select whole objects, linked parts, or individual faces.");
        mSelectionScope = LLUICtrlFactory::create<LLComboBox>(scope);
        mSelectionScope->add("Object", LLSD(0));
        mSelectionScope->add("Linked part", LLSD(1));
        mSelectionScope->add("Face", LLSD(2));
        mSelectionScope->setCommitCallback([this](LLUICtrl* control, const LLSD&) {
            const S32 scope = control->getValue().asInteger();
            if (scope == 2)
            {
                if (mRadioGroupEdit->setSelectedIndex(3)) mRadioGroupEdit->onCommit();
                return;
            }
            if (mRadioGroupEdit->getSelectedIndex() == 3 && mRadioGroupEdit->setSelectedIndex(0))
                mRadioGroupEdit->onCommit();
            if (mCheckSelectIndividual->get() != (scope == 1))
            {
                mCheckSelectIndividual->set(scope == 1);
                mCheckSelectIndividual->onCommit();
            }
        });
        addChild(mSelectionScope);
        // Highlights. Outlines are remembered across logins (the stock
        // setting resets every session); the beam setting already persists.
        const auto highlight = [this](const char* name, const char* label, const char* tip, auto onCommit)
        {
            LLCheckBoxCtrl::Params params;
            params.name(name);
            params.label(label);
            params.tool_tip(tip);
            auto* box = LLUICtrlFactory::create<LLCheckBoxCtrl>(params);
            box->setCommitCallback([onCommit](LLUICtrl* control, const LLSD&) { onCommit(control->getValue().asBoolean()); });
            addChild(box);
            return box;
        };
        gSavedSettings.setBOOL("RenderHighlightSelections", gSavedSettings.getBOOL("AeloEditOutlines"));
        mCheckOutlines = highlight("studio_highlight_outlines", "Outlines", "Outline selected and hovered objects",
            [](bool on) { gSavedSettings.setBOOL("AeloEditOutlines", on); gSavedSettings.setBOOL("RenderHighlightSelections", on); });
        mCheckBeam = highlight("studio_highlight_beam", "Beam", "Show the particle beam from your hand to what you edit",
            [](bool on) { gSavedSettings.setBOOL("ShowSelectionBeam", on); });
        mCheckTransparent = highlight("studio_highlight_transparent", "Transparent", "Tint invisible and transparent prims so you can find them",
            [](bool on)
            {
                if (LLDrawPoolAlpha::sShowDebugAlpha == on) return;
                LLDrawPoolAlpha::sShowDebugAlpha = on;
                // Invisible prims only build their batches while this is on.
                gPipeline.rebuildDrawInfo();
            });
        // Quick actions for the selection.
        {
            constexpr std::array labels{"Duplicate", "Delete", "Take copy", "Look at", "Align", "Deselect"};
            constexpr std::array hints{"Make a copy beside it (Ctrl+D)", "Delete the selection (Delete)",
                "Take a copy into your inventory", "Point the camera at the selection",
                "Line up or space out the objects you have picked", "Clear the selection"};
            const std::array<std::function<void()>, 6> actions{
                [] { if (LLSelectMgr::instance().canDuplicate()) LLSelectMgr::instance().duplicate(); },
                [] { if (enable_object_delete()) handle_object_delete(); },
                [] { if (enable_object_take_copy()) handle_take_copy(); },
                [] { handle_look_at_selection(LLSD("zoom")); },
                [] { LLFloaterReg::toggleInstance("aelo_align"); },
                [] { LLSelectMgr::instance().deselectAll(); }};
            for (S32 index = 0; index < 6; ++index)
            {
                const auto name = "studio_quick_" + std::to_string(index);
                auto action = actions[index];
                mQuick[index] = button(*this, name.c_str(), labels[index], LLRect(), hints[index], [action] { action(); });
            }
        }
        constexpr std::array tabLabels{"General", "Object", "Features", "Texture", "Content"};
        for (S32 index = 0; index < PANEL_COUNT; ++index)
        {
            const auto name = "studio_property_tab_" + std::to_string(index);
            mStudioTabs[index] = button(*this, name.c_str(), tabLabels[index], LLRect(),
                "Show this group of object properties.", [this, index] { mTab->selectTab(index); });
        }
    }

    // Only the open option group shows; the native tool code turns these on
    // again whenever the tool updates.
    void applyOptionVisibility(bool edit)
    {
        const bool showSnap = edit && mOpenEditOption == 0;
        const bool showStretch = edit && mOpenEditOption == 1;
        mCheckSnapToGrid->setVisible(showSnap);
        mComboGridMode->setVisible(showSnap);
        mBtnGridOptions->setVisible(showSnap);
        mCheckStretchUniform->setVisible(showStretch);
        if (mCheckStretchUniformLabel) mCheckStretchUniformLabel->setVisible(showStretch);
        mCheckStretchTexture->setVisible(showStretch);
        mCheckSelectIndividual->setVisible(false);
        mSelectionScope->setVisible(edit && mOpenEditOption == 2);
        const bool showHighlights = edit && mOpenEditOption == 3;
        for (auto* box : {mCheckOutlines, mCheckBeam, mCheckTransparent}) box->setVisible(showHighlights);
    }

    void updateNavigation()
    {
        const bool edit = mRadioGroupEdit->getVisible();
        const S32 transform = mRadioGroupEdit->getSelectedIndex();
        if (!mInspectInput)
        {
            constexpr std::array hints{"Drag an axis to move.", "Drag a ring to rotate.", "Drag a handle to resize.",
                "Click the face you want to edit."};
            const std::string hint = edit ? hints[llclamp(transform, 0, 3)] :
                mBtnFocus->getToggleState() ? "Alt-click to focus the camera." :
                mBtnMove->getToggleState() ? "Drag a movable object." :
                mBtnCreate->getToggleState() ? "Choose a shape, then click in the world." :
                mBtnLand->getToggleState() ? "Select an area to edit the land." : "Choose a tool. Ctrl+Alt+K searches commands.";
            if (mHint->getText() != hint) mHint->setText(hint);
        }
        for (S32 index = 0; index < S32(mTransformButtons.size()); ++index)
        {
            auto* control = mTransformButtons[index];
            control->setVisible(edit);
            control->setEnabled(mRadioGroupEdit->getEnabled());
            control->setToggleState(index == transform);
        }
        for (S32 index = 0; index < S32(mEditOptions.size()); ++index)
        {
            mEditOptions[index]->setVisible(edit);
            mEditOptions[index]->setToggleState(index == mOpenEditOption);
        }
        mEditLinked->setVisible(edit);
        mEditLinked->setEnabled(mCheckSelectIndividual->getEnabled());
        mEditLinked->setToggleState(mCheckSelectIndividual->get());
        applyOptionVisibility(edit);
        if (mCheckOutlines->get() != gSavedSettings.getBOOL("RenderHighlightSelections")) mCheckOutlines->set(gSavedSettings.getBOOL("RenderHighlightSelections"));
        if (mCheckBeam->get() != gSavedSettings.getBOOL("ShowSelectionBeam")) mCheckBeam->set(gSavedSettings.getBOOL("ShowSelectionBeam"));
        if (mCheckTransparent->get() != LLDrawPoolAlpha::sShowDebugAlpha) mCheckTransparent->set(LLDrawPoolAlpha::sShowDebugAlpha);
        {
            const bool any = gSavedSettings.getBOOL("RenderHighlightSelections") || gSavedSettings.getBOOL("ShowSelectionBeam") ||
                LLDrawPoolAlpha::sShowDebugAlpha;
            const std::string label = any ? "Highlights on" : "Highlights off";
            if (mHighlightSwitch->getLabelUnselected() != label) { mHighlightSwitch->setLabel(label); mHighlightSwitch->setLabelSelected(label); }
            mHighlightSwitch->setToggleState(any);
        }
        const S32 scopeIndex = transform == 3 ? 2 : mCheckSelectIndividual->get() ? 1 : 0;
        if (mSelectionScope->getCurrentIndex() != scopeIndex) mSelectionScope->setCurrentByIndex(scopeIndex);
        const bool properties = mTab->getVisible();
        {
            auto& manager = LLSelectMgr::instance();
            const bool any = !manager.getSelection()->isEmpty();
            const std::array<bool, 6> enabled{manager.canDuplicate(), enable_object_delete(), enable_object_take_copy(), any, any, any};
            for (S32 index = 0; index < 6; ++index)
            {
                mQuick[index]->setVisible(properties && !mCreatorInspector);
                mQuick[index]->setEnabled(enabled[index]);
            }
        }
        mSelectionSurface->setVisible(properties);
        mScopeCaption->setVisible(properties);
        const std::string scope = edit ? (transform == 3 ? "Face selection" :
            mCheckSelectIndividual->get() ? "Linked part selection" : "Object selection") : "Selection";
        if (scope != mScopeCaption->getText()) mScopeCaption->setText(scope);
        const S32 active = mTab->getCurrentPanelIndex();
        const bool volume = LLSelectMgr::instance().selectionAllPCode(LL_PCODE_VOLUME);
        for (S32 index = 0; index < PANEL_COUNT; ++index)
        {
            auto* control = mStudioTabs[index];
            control->setVisible(properties);
            control->setEnabled(index < PANEL_FEATURES || volume);
            control->setToggleState(index == active);
        }
    }

    void layoutWorkspace(S32 width, S32 height)
    {
        mPlaced.clear();
        unparkAll();
        if (mCreatorInspector) { layoutCreatorInspector(width, height); parkStrays(); return; }
        constexpr S32 margin = 16, gap = 8;
        const S32 usable = width - 2 * margin;
        const S32 top = height - llmax(28, getHeaderHeight() + 5);
        const auto row = [&](const auto& buttons, S32 left, S32 rowTop, S32 span, S32 rowHeight) {
            const S32 count = S32(buttons.size());
            for (S32 index = 0; index < count; ++index)
            {
                const S32 first = left + (span + gap) * index / count;
                const S32 last = left + (span + gap) * (index + 1) / count - gap;
                place(buttons[index], first, rowTop, last - first, rowHeight);
            }
        };
        // Header: find, undo, redo and More (classic edit, highlights, layout).
        place(mFind, margin, top, usable - 196, 30);
        place(mUndo, width - margin - 188, top, 56, 30);
        place(mRedo, width - margin - 126, top, 56, 30);
        place(mMore, width - margin - 64, top, 64, 30);
        for (auto* view : std::array<LLView*, 3>{mHighlightSwitch, mToolRailLayout, mClassic}) park(view);
        const auto tools = std::array{mBtnFocus, mBtnMove, mBtnEdit, mBtnCreate, mBtnLand};
        const S32 layout = mToolRailLayout->getValue().asInteger();
        const bool topRow = layout == 1;
        const S32 railWidth = topRow ? 0 : layout == 2 ? 44 : 82;
        const S32 railTop = top - 40;
        for (size_t index = 0; index < tools.size(); ++index)
        {
            auto* tool = tools[index];
            const std::string label = layout == 2 ? "" : toolLabels[index];
            if (const auto icon = tool->getImageOverlay())
                tool->setImageOverlay(icon->getName(), layout == 2 ? LLFontGL::HCENTER : LLFontGL::LEFT);
            tool->setLabel(label);
            tool->setLabelSelected(label);
            if (!topRow) place(tool, margin, railTop - S32(index) * 43, railWidth, 39);
        }
        if (topRow) row(tools, margin, railTop, usable, 40);

        const S32 inset = topRow ? 0 : railWidth + gap;
        const S32 body = topRow ? railTop - 48 : railTop;
        const S32 left = margin + inset + 10;
        const S32 inner = usable - inset - 20;
        const S32 half = inner / 2;
        place(mToolSurface, margin + inset, body, usable - inset, 143);
        mTextStatus->setMouseOpaque(false);
        place(mTextStatus, left, body - 4, inner, 14);
        place(mHint, left, body - 17, inner, 14);
        row(mTransformButtons, left, body - 34, inner, 25);
        // Native radio selection stays available to the tool controller. The
        // visible transform buttons dispatch through its original callbacks.
        park(mRadioGroupEdit);
        place(mRadioGroupFocus, left, body - 34, half, 76);
        place(mSliderZoom, left + half, body - 44, half, 21);
        place(mRadioGroupMove, left, body - 34, inner, 78);
        row(std::array<LLButton*, 5>{mEditOptions[0], mEditOptions[1], mEditOptions[2], mEditOptions[3], mEditLinked},
            left, body - 64, inner, 26);
        place(mCheckSnapToGrid, left, body - 100, 62, 23);
        place(mComboGridMode, left + 65, body - 100, llmin(116, inner - 158), 23);
        place(mBtnGridOptions, left + llmin(187, inner - 86), body - 100, 78, 23);
        place(mCheckStretchUniform, left, body - 101, half, 21);
        if (mCheckStretchUniformLabel) place(mCheckStretchUniformLabel, left + 22, body - 103, half - 22, 18);
        place(mCheckStretchTexture, left + half, body - 101, half, 21);
        place(mSelectionScope, left, body - 101, inner, 26);
        {
            const S32 third = inner / 3;
            place(mCheckOutlines, left, body - 101, third, 21);
            place(mCheckBeam, left + third, body - 101, third, 21);
            place(mCheckTransparent, left + 2 * third, body - 101, inner - 2 * third, 21);
        }

        const S32 createSpan = inner - 139;
        for (S32 index = 0; index < S32(mButtons.size()); ++index)
        {
            const S32 step = createSpan / 5;
            place(mButtons[index], left + (index % 5) * step, body - 34 - (index / 5) * 32,
                llmin(30, step - 3), 27);
        }
        place(mCheckSticky, left + createSpan + 4, body - 33, 134, 22);
        place(mCheckCopySelection, left + createSpan + 4, body - 53, 134, 22);
        place(mCheckCopyCenters, left + createSpan + 4, body - 77, 134, 22);
        place(mCheckCopyRotates, left + createSpan + 4, body - 101, 134, 22);
        place(mRadioGroupLand, left, body - 34, half, 105);
        place(mTextBulldozer, left + half, body - 33, half, 17);
        place(mTextDozerSize, left + half, body - 50, 64, 17);
        place(mSliderDozerSize, left + half + 67, body - 50, half - 67, 18);
        place(mTextDozerStrength, left + half, body - 72, 64, 17);
        place(mSliderDozerForce, left + half + 67, body - 72, half - 67, 18);
        place(mBtnApplyToSelection, left + half, body - 98, half, 26);

        const S32 selection = body - 151;
        const S32 selectionLeft = left;
        const S32 selectionWidth = inner;
        place(mSelectionSurface, margin + inset, selection, usable - inset, 80);
        row(mQuick, selectionLeft, selection - 48, selectionWidth, 26);
        place(mTextSelectionEmpty, selectionLeft, selection - 23, selectionWidth - 152, 20);
        const S32 faceWidth = 105;
        place(mTextSelectionCount, selectionLeft, selection - 21, selectionWidth - 152, 14);
        place(mTextSelectionFaces, selectionLeft, selection - 33, faceWidth, 14);
        place(mCostTextBorder, selectionLeft, selection - 46, selectionWidth, 0);
        place(mBtnLink, selectionLeft + selectionWidth - 144, selection - 9, 68, 24);
        place(mBtnUnlink, selectionLeft + selectionWidth - 70, selection - 9, 70, 24);
        place(mScopeCaption, selectionLeft, selection - 5, selectionWidth - 152, 18);
        const S32 propertyTabs = topRow ? selection - 86 : body - 252;
        row(mStudioTabs, margin, propertyTabs, usable, 32);

        const S32 viewportTop = propertyTabs - 39;
        place(mTab, margin - 4, viewportTop, usable + 8, llmax(80, viewportTop - 9));
        const S32 landTop = topRow ? selection : body - 219;
        place(mLandPanel, margin, landTop, usable, llmax(90, landTop - 10));
        for (auto& page : mPages)
        {
            // Hiding the native tab strip does not resize its existing panels.
            const LLRect tabs = mTab->getLocalRect();
            page.panel->setShape(LLRect(4, tabs.mTop, tabs.mRight - 4, 1));
            layoutPage(page, true);
        }
        for (auto* view : std::array<LLView*, 4>{mToolSurface, mSelectionSurface, mTab, mLandPanel}) mPlaced.push_back(view);
        parkStrays();
    }

    void layoutCreatorInspector(S32 width, S32 height)
    {
        if(mCreatorSurface)mCreatorSurface->setShape(getLocalRect());
        constexpr S32 margin = 16, gap = 8;
        const S32 usable = width - 2 * margin;
        const S32 top = height - llmax(28, getHeaderHeight() + 5);
        place(mFind, margin, top, usable - 84, 30);
        place(mClassic, width - margin - 72, top, 72, 30);
        // The mode dock owns these tools; retain the native controls and state
        // off-canvas so native shortcuts and callbacks continue to work.
        for (auto* view : std::array<LLView*, 14>{mToolRailLayout, mUndo, mRedo, mMore, mBtnFocus,
            mBtnMove, mBtnEdit, mBtnCreate, mBtnLand, mToolSurface, mHint, mTextStatus, mRadioGroupEdit, mHighlightSwitch})
            park(view);
        for (auto* view : mTransformButtons) park(view);
        for (auto* view : mEditOptions) park(view);
        park(mEditLinked);
        for (auto* view : mQuick) park(view);
        for (auto* view : std::array<LLView*, 3>{mCheckOutlines, mCheckBeam, mCheckTransparent}) park(view);
        for (auto* view : std::array<LLView*, 8>{mCheckSnapToGrid, mComboGridMode, mBtnGridOptions,
            mCheckStretchUniform, mCheckStretchTexture, mSelectionScope, mRadioGroupFocus, mRadioGroupMove})
            park(view);
        place(mSelectionSurface, margin, top - 40, usable, 64);
        place(mScopeCaption, margin + 10, top - 44, usable - 20, 20);
        place(mTextSelectionCount, margin + 10, top - 68, usable - 170, 18);
        place(mTextSelectionFaces, margin + 10, top - 88, usable - 170, 18);
        place(mTextSelectionEmpty, margin + 10, top - 68, usable - 20, 28);
        place(mBtnLink, width - margin - 150, top - 73, 68, 26);
        place(mBtnUnlink, width - margin - 76, top - 73, 76, 26);
        place(mCostTextBorder, margin, top - 106, usable, 1);
        constexpr std::array labels{"Identity", "Transform", "Features", "Appearance", "Content"};
        const S32 tabTop = top - 116;
        for (S32 index = 0; index < PANEL_COUNT; ++index)
        {
            const S32 left = margin + (index % 3) * (usable + gap) / 3;
            const S32 span = (usable + gap) / 3 - gap;
            mStudioTabs[index]->setLabel(labels[index]);
            place(mStudioTabs[index], left, tabTop - (index / 3) * 36, span, 30);
        }
        const S32 bodyTop = tabTop - 78;
        place(mTab, margin - 4, bodyTop, usable + 8, llmax(80, bodyTop - 12));
        place(mLandPanel, margin, bodyTop, usable, llmax(80, bodyTop - 12));
        for (auto& page : mPages)
        {
            const auto tabs = mTab->getLocalRect();
            page.panel->setShape(LLRect(4, tabs.mTop, tabs.mRight - 4, 1));
            layoutPage(page, true);
        }
        for (auto* view : std::array<LLView*, 4>{mCreatorSurface, mSelectionSurface, mTab, mLandPanel}) if (view) mPlaced.push_back(view);
    }

    // The viewer's own Build > Scripts > Reset Scripts, on what is picked.
    static void resetScripts()
    {
        if (const auto* action = LLUICtrl::CommitCallbackRegistry::getValue("Tools.SelectedScriptAction")) (*action)(nullptr, LLSD("reset"));
    }

    void preparePage(Page& page)
    {
        if (!page.content) return;
        // Resetting scripts sits where the scripts are listed.
        if (page.panel->getName() == "Contents" && !page.content->findChildView("button reset scripts", false))
            button(*page.content, "button reset scripts", "Reset scripts", LLRect(0, 23, 100, 0),
                "Reset every script in what you have picked", [] { resetScripts(); });
        page.controls.assign(page.content->getChildList()->begin(), page.content->getChildList()->end());
        for (auto* control : page.controls)
        {
            control->setFollowsNone();
            if (auto* spin = dynamic_cast<LLSpinCtrl*>(control))
            {
                const auto& key = spin->getName();
                if (key == "TexScaleU" || key == "bumpyScaleU" || key == "shinyScaleU" || key == "gltfTextureScaleU")
                    spin->setLabel(LLStringExplicit("Scale U"));
                else if (key == "TexScaleV" || key == "bumpyScaleV" || key == "shinyScaleV" || key == "gltfTextureScaleV")
                    spin->setLabel(LLStringExplicit("Scale V"));
                else if (key == "TexOffsetU" || key == "bumpyOffsetU" || key == "shinyOffsetU" || key == "gltfTextureOffsetU")
                    spin->setLabel(LLStringExplicit("Offset U"));
                else if (key == "TexOffsetV" || key == "bumpyOffsetV" || key == "shinyOffsetV" || key == "gltfTextureOffsetV")
                    spin->setLabel(LLStringExplicit("Offset V"));
                else if (key == "TexRot" || key == "bumpyRot" || key == "shinyRot" || key == "gltfTextureRotation")
                    spin->setLabel(LLStringExplicit("Angle (°)"));
                else if (key == "rptctrl" || key == "gltfRptctrl")
                    spin->setLabel(LLStringExplicit("Repeats/m"));
            }
        }
        const auto add = [&](const char* name) {
            page.sections.push_back({caption(*page.content, name, true), addSurface(*page.content)});
        };
        const auto& name = page.panel->getName();
        if (name == "General")
            for (auto title : {"Identity", "Ownership", "Interaction & sale", "Permissions"}) add(title);
        else if (name == "Object")
            for (auto title : {"Transform", "Object behavior", "Shape"}) add(title);
        else if (name == "Features")
            for (auto title : {"Physics", "Mesh & flexible path", "Light", "Reflection probe"}) add(title);
        else if (name == "Texture")
            for (auto title : {"Faces & UV preview", "Material & channel", "Mapping", "Surface appearance"}) add(title);
        else if (name == "Contents")
            add("Object inventory");
    }

    void layoutPage(Page& page, bool force = false)
    {
        if (!page.content || page.sections.empty()) return;
        const S32 width = page.scroll->getRect().getWidth() - AeloFormLayout::scrollbar_width - 2;
        if (width < 290) return;
        const auto visible = [](const LLView* view) { return view && view->getVisible(); };
        if (!force && page.width == width && page.visibility.size() == page.controls.size())
        {
            bool changed = false;
            for (size_t index = 0; index < page.controls.size(); ++index)
                if (page.visibility[index] != visible(page.controls[index]))
                {
                    changed = true;
                    break;
                }
            if (!changed) return;
            // Native panels can flip a control on and off while an object is
            // dragged; reflowing the whole sheet every frame was the lag.
            const F64 now = LLFrameTimer::getElapsedSeconds();
            if (now < page.nextReflow) return;
            page.nextReflow = now + .12;
        }
        page.width = width;
        page.visibility.clear();
        for (auto* control : page.controls) page.visibility.push_back(visible(control));
        // Lay out in top-relative coordinates, then translate once to the
        // document height. This keeps scroll position independent of reflow.
        constexpr S32 margin = 10, gap = 8;
        const S32 span = width - 2 * margin;
        S32 y = -4, sectionTop = y;
        size_t sectionIndex = 0;
        std::vector<LLView*> placed;
        placed.reserve(page.controls.size() + 2 * page.sections.size());
        const auto position = [&](LLView* control, S32 left, S32 top, S32 w, S32 h) {
            if (!control) return;
            place(control, left, top, w, h);
            if (std::find(placed.begin(), placed.end(), control) == placed.end()) placed.push_back(control);
        };
        const auto control = [&](const char* name) { return page.content->findChildView(name, false); };
        const auto start = [&] {
            sectionTop = y;
            position(page.sections[sectionIndex].title, margin, y - 7, span, 18);
            y -= 29;
        };
        const auto end = [&] {
            position(page.sections[sectionIndex++].surface, 0, sectionTop, width, sectionTop - y + 4);
            y -= 13;
        };
        const auto row = [&](std::initializer_list<LLView*> cells, S32 height, bool compact = false) {
            if (std::none_of(cells.begin(), cells.end(), visible)) return;
            const S32 count = compact ? S32(std::count_if(cells.begin(), cells.end(), visible)) : S32(cells.size());
            S32 index = 0;
            for (auto* cell : cells)
            {
                if (compact && !visible(cell)) continue;
                const S32 left = margin + (span + gap) * index / count;
                const S32 right = margin + (span + gap) * (++index) / count - gap;
                position(cell, left, y, right - left, height);
            }
            y -= height + 5;
        };
        const auto cells = [&](std::initializer_list<const char*> names, S32 height = 25) {
            if (std::none_of(names.begin(), names.end(), [&](const char* name) { return visible(control(name)); })) return;
            const S32 count = S32(names.size());
            S32 index = 0;
            for (auto name : names)
            {
                const S32 left = margin + (span + gap) * index / count;
                const S32 right = margin + (span + gap) * (++index) / count - gap;
                position(control(name), left, y, right - left, height);
            }
            y -= height + 5;
        };
        const auto form = [&](const char* label, const char* field, S32 labelWidth = 98, S32 height = 25) {
            if (!visible(control(label)) && !visible(control(field))) return;
            position(control(label), margin, y - 4, labelWidth, height - 4);
            position(control(field), margin + labelWidth + gap, y, span - labelWidth - gap, height);
            y -= height + 5;
        };
        const auto identity = [&](const char* label, const char* icon, const char* alternate, const char* field) {
            position(control(label), margin, y - 3, 86, 20);
            position(control(icon), margin + 87, y - 2, 20, 20);
            if (alternate) position(control(alternate), margin + 87, y - 2, 20, 20);
            position(control(field), margin + 113, y, span - 113, 24);
            y -= 29;
        };
        const auto& name = page.panel->getName();
        if (name == "General")
        {
            start();
            form("Name:", "Object Name");
            form("Description:", "Object Description");
            end();
            start();
            identity("Creator:", "Creator Icon", nullptr, "Creator Name");
            identity("Owner:", "Owner Icon", "Owner Group Icon", "Owner Name");
            position(control("Group:"), margin, y - 4, 86, 20);
            position(control("Group Name Proxy"), margin + 106, y - 3, span - 141, 22);
            position(control("button set group"), width - margin - 26, y, 26, 25);
            y -= 30;
            cells({"checkbox share with group", "button deed"});
            end();
            start();
            form("label click action", "clickaction");
            cells({"checkbox for sale", "Edit Cost", "sale type"});
            cells({"search_check"});
            end();
            start();
            if (auto* permissions = control("perms_build"))
            {
                constexpr S32 h = 194;
                permissions->setMouseOpaque(false);
                if (auto* box = dynamic_cast<LLPanel*>(permissions)) box->setBackgroundVisible(false);
                position(permissions, margin, y, span, h);
                const auto permission = [&](const char* key, S32 left, S32 top, S32 w, S32 height) {
                    place(permissions->findChildView(key, false), left, h - top, w, height);
                };
                permission("perm_modify", 0, 0, span, 31);
                permission("Anyone can:", 0, 32, span, 18);
                permission("checkbox allow everyone move", 0, 51, span / 2, 23);
                permission("checkbox allow everyone copy", span / 2, 51, span / 2, 23);
                permission("Next owner can:", 0, 78, span, 18);
                permission("checkbox next owner can modify", 0, 97, span / 3, 23);
                permission("checkbox next owner can copy", span / 3, 97, span / 3, 23);
                permission("checkbox next owner can transfer", 2 * span / 3, 97, span / 3, 23);
                constexpr std::array flags{"B:", "O:", "G:", "E:", "N:", "F:"};
                for (S32 index = 0; index < S32(flags.size()); ++index)
                    permission(flags[index], index % 3 * (span / 3), 130 + index / 3 * 21, span / 3, 19);
                y -= h + 7;
            }
            cells({"pathfinding_attrs_panel"}, 25);
            end();
        }
        else if (name == "Object")
        {
            start();
            constexpr std::array transformLabels{"label position", "label size", "label rotation"};
            constexpr std::array transformMenus{"clipboard_pos_btn", "clipboard_size_btn", "clipboard_rot_btn"};
            constexpr std::array transformFields{"Pos X", "Pos Y", "Pos Z", "Scale X", "Scale Y", "Scale Z",
                "Rot X", "Rot Y", "Rot Z"};
            for (size_t index = 0; index < transformLabels.size(); ++index)
            {
                position(control(transformLabels[index]), margin, y - 2, span - 31, 18);
                position(control(transformMenus[index]), width - margin - 24, y, 24, 18);
                y -= 23;
                cells({transformFields[index * 3], transformFields[index * 3 + 1], transformFields[index * 3 + 2]});
            }
            end();
            start();
            cells({"checkbox locked", "Physical Checkbox Ctrl"});
            cells({"Temporary Checkbox Ctrl", "Phantom Checkbox Ctrl"});
            end();
            start();
            if (visible(control("comboBaseType")) || visible(control("clipboard_obj_params_btn")))
            {
                position(control("comboBaseType"), margin, y, span - 38, 26);
                position(control("clipboard_obj_params_btn"), width - margin - 30, y, 30, 26);
                y -= 31;
            }
            cells({"text cut"}, 17);
            cells({"cut begin", "cut end"});
            cells({"text hollow", "text skew"}, 17);
            cells({"Scale 1", "Skew"});
            form("Hollow Shape", "hole", 118);
            cells({"text twist"}, 17);
            cells({"Twist Begin", "Twist End"});
            row({control("scale_taper"), control("scale_hole")}, 17, true);
            cells({"Taper Scale X", "Taper Scale Y"});
            cells({"text topshear"}, 17);
            cells({"Shear X", "Shear Y"});
            row({control("advanced_cut"), control("advanced_dimple"), control("advanced_slice")}, 17, true);
            cells({"Path Limit Begin", "Path Limit End"});
            cells({"text taper2"}, 17);
            cells({"Taper X", "Taper Y"});
            cells({"text radius delta", "text revolutions"}, 17);
            cells({"Radius Offset", "Revolutions"});
            if (visible(control("sculpt texture control")))
            {
                position(control("sculpt texture control"), margin, y, 145, 141);
                position(control("sculpt mirror control"), margin + 155, y - 4, span - 155, 24);
                position(control("sculpt invert control"), margin + 155, y - 33, span - 155, 24);
                position(control("label sculpt type"), margin + 155, y - 65, span - 155, 18);
                position(control("sculpt type control"), margin + 155, y - 86, span - 155, 25);
                y -= 147;
            }
            end();
        }
        else if (name == "Features")
        {
            start();
            if (visible(control("select_single")) || visible(control("edit_object")))
                row({control("select_single"), control("edit_object")}, 24, true);
            form("label physicsshapetype", "Physics Shape Type Combo Ctrl", 129);
            cells({"material"});
            cells({"Physics Gravity", "Physics Friction"});
            cells({"Physics Density"});
            cells({"Physics Restitution"});
            end();
            start();
            position(control("clipboard_features_params_btn"), width - margin - 25, sectionTop - 4, 25, 22);
            cells({"Animated Mesh Checkbox Ctrl", "Flexible1D Checkbox Ctrl"});
            cells({"FlexNumSections", "FlexGravity"});
            cells({"FlexFriction", "FlexWind"});
            cells({"FlexTension", "FlexForceX"});
            cells({"FlexForceY", "FlexForceZ"});
            end();
            start();
            position(control("clipboard_light_params_btn"), width - margin - 25, sectionTop - 4, 25, 22);
            position(control("Light Checkbox Ctrl"), margin, y, span - 131, 25);
            position(control("colorswatch"), width - margin - 121, y, 52, 49);
            position(control("light texture control"), width - margin - 59, y, 58, 49);
            y -= 55;
            cells({"Light Intensity", "Light FOV"});
            cells({"Light Radius", "Light Focus"});
            cells({"Light Falloff", "Light Ambiance"});
            end();
            start();
            cells({"Reflection Probe", "Probe Volume Type"});
            if (visible(control("Probe Dynamic"))) cells({"Probe Dynamic"});
            else form("Probe Update Label", "Probe Update Type", 128);
            cells({"Probe Ambiance", "Probe Near Clip"});
            end();
        }
        else if (name == "Texture")
        {
            start();
            row({mTexturePicker, mFaceStatus}, 26);
            if (visible(mFaces.front()))
            {
                if(mCreatorInspector)
                {
                    const S32 step=span/4;
                    for(S32 index=0;index<S32(mFaces.size());++index)
                        position(mFaces[index],margin+(index%4)*step,y-(index/4)*52,step-6,46);
                    y-=104;
                    row({mPreviousFaces,mNextFaces},25);
                }
                else
                {
                const S32 step = span / 10;
                for (size_t index = 0; index < mFaces.size(); ++index)
                    position(mFaces[index], margin + S32(index) * step, y, step - 3, 27);
                position(mPreviousFaces, margin + 8 * step, y, step - 3, 27);
                position(mNextFaces, margin + 9 * step, y, step - 3, 27);
                y -= 32;
                }
                row({mAllFaces, mInvertFaces}, 25);
            }
            if (visible(mUVPreview))
            {
                row({mUVPreview}, 123);
                row({mResetUV}, 25);
            }
            end();
            start();
            position(control("clipboard_texture_params_btn"), width - margin - 25, sectionTop - 4, 25, 22);
            form("label_matmedia", "combobox matmedia");
            if (mMaterialRadio) position(mMaterialRadio, -300, y, 150, 84);
            row({mMaterialChannels[0], mMaterialChannels[1], mMaterialChannels[2]}, 27);
            if (visible(control("radio_pbr_type"))) row({control("radio_pbr_type")}, 102);
            for (auto swatch : {"pbr_control", "texture control", "bumpytexture control", "shinytexture control"})
            {
                if (!visible(control(swatch))) continue;
                position(control(swatch), margin, y, 84, 92);
                if (std::string_view(swatch) == "pbr_control")
                {
                    position(control("pbr_from_inventory"), margin + 96, y, span - 96, 25);
                    position(control("edit_selected_pbr"), margin + 96, y - 29, span - 96, 25);
                    position(control("material_permissions_loading_label"), margin + 96, y - 29, span - 96, 25);
                    position(control("save_selected_pbr"), margin + 96, y - 58, span - 96, 25);
                }
                else
                {
                    constexpr std::array labels{"label alphamode", "label bumpiness", "label shininess"};
                    constexpr std::array fields{"combobox alphamode", "combobox bumpiness", "combobox shininess"};
                    for (size_t index = 0; index < labels.size(); ++index)
                    {
                        if (!visible(control(fields[index]))) continue;
                        position(control(labels[index]), margin + 96, y, span - 96, 19);
                        position(control(fields[index]), margin + 96, y - 22, span - 96, 25);
                    }
                }
                y -= 98;
            }
            form("label maskcutoff", "maskcutoff", 126);
            form("label glossiness", "glossiness", 126);
            form("label environment", "environment", 126);
            form("label shinycolor", "shinycolorswatch", 126, 46);
            if (visible(control("media_info")))
            {
                cells({"media_info"}, 26);
                cells({"add_media", "delete_media", "button align"});
            }
            end();
            start();
            form("tex gen", "combobox texgen");
            cells({"checkbox_sync_settings", "checkbox planar align"});
            cells({"button align textures"});
            constexpr const char* mapping[][2] = {
                {"TexScaleU", "TexScaleV"}, {"TexOffsetU", "TexOffsetV"}, {"TexRot", "rptctrl"},
                {"bumpyScaleU", "bumpyScaleV"}, {"bumpyOffsetU", "bumpyOffsetV"}, {"bumpyRot", nullptr},
                {"shinyScaleU", "shinyScaleV"}, {"shinyOffsetU", "shinyOffsetV"}, {"shinyRot", nullptr},
                {"gltfTextureScaleU", "gltfTextureScaleV"}, {"gltfTextureOffsetU", "gltfTextureOffsetV"},
                {"gltfTextureRotation", "gltfRptctrl"}
            };
            for (const auto& pair : mapping)
                if (pair[1]) cells({pair[0], pair[1]}); else cells({pair[0]});
            end();
            start();
            position(control("clipboard_color_params_btn"), width - margin - 25, sectionTop - 4, 25, 22);
            form("color label", "colorswatch", 115, 29);
            form("color trans", "ColorTrans", 115);
            form("glow label", "glow", 115);
            cells({"checkbox fullbright", "checkbox_hide_water"});
            end();
        }
        else if (name == "Contents")
        {
            start();
            cells({"button new script", "button new notecard"}, 28);
            cells({"button permissions", "button reset scripts", "button publish"}, 28);
            cells({"contents_filter"}, 28);
            cells({"contents_inventory"}, llmax(195, page.scroll->getRect().getHeight() - 147));
            end();
        }

        // Preserve any extra native controls supplied by the base viewer.
        // Decorative dividers and the media lookup browser stay outside the document.
        for (auto* extra : page.controls)
        {
            if (std::find(placed.begin(), placed.end(), extra) != placed.end()) continue;
            const auto& extraName = extra->getName();
            if (extraName == "title_media" || extraName == "object_horizontal" || extraName == "object_vertical")
                position(extra, -400, y, extra->getRect().getWidth(), extra->getRect().getHeight());
            else if (extra->getVisible())
            {
                const S32 height = llmax(19, extra->getRect().getHeight());
                position(extra, margin, y, span, height);
                y -= height + 5;
            }
        }
        const S32 height = -y + 3;
        const S32 oldTop = page.content->getRect().mTop;
        page.content->reshape(width, height, true);
        page.content->translate(0, oldTop - page.content->getRect().mTop);
        for (auto* view : placed) view->translate(0, height);
        page.scroll->getVisibleContentRect();
    }

    bool handleKeyHere(KEY key, MASK mask) override
    {
        if (mStudio && mask == MASK_CONTROL && (key == 'Z' || key == 'Y') &&
            !dynamic_cast<LLLineEditor*>(gFocusMgr.getKeyboardFocus()) && !dynamic_cast<LLTextEditor*>(gFocusMgr.getKeyboardFocus()))
        {
            auto& selection = LLSelectMgr::instance();
            if (key == 'Z' && selection.canUndo()) { selection.undo(); return true; }
            if (key == 'Y' && selection.canRedo()) { selection.redo(); return true; }
        }
        if (mStudio && !dynamic_cast<LLLineEditor*>(gFocusMgr.getKeyboardFocus()) && !dynamic_cast<LLTextEditor*>(gFocusMgr.getKeyboardFocus()))
        {
            auto& selection = LLSelectMgr::instance();
            if (mask == MASK_CONTROL && key == 'D' && selection.canDuplicate()) { selection.duplicate(); return true; }
            if (mask == MASK_NONE && key == KEY_DELETE && enable_object_delete()) { handle_object_delete(); return true; }
        }
        if (mFind && mFind->isInVisibleChain() && key == 'F' && mask == (MASK_CONTROL | MASK_SHIFT))
        {
            mFind->setFocus(true);
            return true;
        }
        return LLFloaterTools::handleKeyHere(key, mask);
    }

    void findProperty()
    {
        std::string term = mFind->getText();
        LLStringUtil::toLower(term);
        LLStringUtil::trim(term);
        if (term.empty()) return;
        struct Search { const char* keys; const char* tab; const char* control; };
        static constexpr Search properties[] = {
            {"name|description|permissions|sale", "General", nullptr},
            {"position", "Object", "Pos X"}, {"size|scale", "Object", "Scale X"},
            {"rotation", "Object", "Rot X"}, {"physics|phantom", "Object", nullptr},
            {"light|flexible|features", "Features", nullptr},
            {"texture|material", "Texture", "combobox matmedia"},
            {"face", "Texture", "studio_face_0"}, {"glow", "Texture", "glow"},
            {"transparency", "Texture", "ColorTrans"}, {"repeats|tiling", "Texture", "rptctrl"},
            {"offset", "Texture", "TexOffsetU"}, {"alpha", "Texture", "combobox alphamode"},
            {"content|scripts|inventory", "Contents", nullptr},
        };
        for (const auto& property : properties)
        {
            if (std::string_view(property.keys).find(term) == std::string_view::npos) continue;
            if (mTab->selectTabByName(property.tab))
            {
                mFind->setToolTip(LLStringExplicit("Find a build property. Ctrl+Shift+F while Edit Studio has focus."));
                auto* panel = mTab->getCurrentPanel();
                auto* scroll = panel ? panel->findChild<LLScrollContainer>("build_panel_scroll") : nullptr;
                if (scroll)
                {
                    scroll->goToTop();
                    auto* control = property.control ? panel->findChild<LLUICtrl>(property.control) : nullptr;
                    if (control && control->isInVisibleChain() && control->getParent())
                    {
                        scroll->getVisibleContentRect();
                        scroll->scrollToShowRect(control->getRect());
                        if (control->isInEnabledChain()) control->setFocus(true);
                    }
                }
            }
            else mFind->setToolTip(LLStringExplicit("This property is unavailable for the current selection."));
            return;
        }
        mFind->setToolTip(LLStringExplicit("No matching property. Try texture, glow, position, permissions or content."));
    }

    void addTextureTools(LLPanel& panel)
    {
        mTexture = &panel;
        mOffsetU = panel.findChild<LLSpinCtrl>("TexOffsetU");
        mOffsetV = panel.findChild<LLSpinCtrl>("TexOffsetV");
        {
            size_t index = 0;
            for (auto name : {"pbr_control", "texture control", "bumpytexture control", "shinytexture control"})
                mSwatches[index++] = panel.findChild<LLTextureCtrl>(name);
        }
        mMaterialRadio = panel.findChild<LLRadioGroup>("radio_material_type");
        const S32 y = panel.getRect().getHeight() - 5;
        if (mMaterialRadio)
        {
            constexpr std::array channels{"Diffuse", "Normal", "Specular"};
            for (S32 index = 0; index < S32(channels.size()); ++index)
            {
                const auto name = "studio_material_channel_" + std::to_string(index);
                mMaterialChannels[index] = button(panel, name.c_str(), channels[index], LLRect(),
                    "Switch the legacy texture channel.", [this, index] {
                        if (mMaterialRadio->setSelectedIndex(index))
                            mMaterialRadio->onCommit();
                    });
            }
            mMaterialRadio->setTabStop(false);
        }
        mTexturePicker = button(panel, "studio_texture_picker", "Choose texture…",
            LLRect(8, y, 134, y - 24), "Open the picker for the active texture or PBR material channel.", [this] {
                if (auto* swatch = activeSwatch()) swatch->showPicker(true);
            });
        LLTextBox::Params status;
        status.name("studio_face_status");
        status.rect(LLRect(141, y - 2, 283, y - 24));
        status.text_color(LLUIColorTable::instance().getColor("AurexaText"));
        mFaceStatus = LLUICtrlFactory::create<LLTextBox>(status);
        mFaceStatus->setFollows(FOLLOWS_TOP | FOLLOWS_LEFT);
        mFaceStatus->setWordWrap(true);
        panel.addChild(mFaceStatus);
        for (S32 i = 0; i < S32(mFaces.size()); ++i)
        {
            const S32 left = 8 + i * 30;
            const std::string name = "studio_face_" + std::to_string(i);
            mFaces[i] = button(panel, name.c_str(), "", LLRect(left, y - 31, left + 28, y - 61),
                "Select face. Shift-click to add or remove it.", [this, i] { chooseFace(mFacePage * 8 + i); });
        }
        mPreviousFaces = button(panel, "studio_faces_previous", "‹", LLRect(248, y - 31, 269, y - 61),
            "Previous eight faces.", [this] { mFacePage = llmax(0, mFacePage - 1); });
        mNextFaces = button(panel, "studio_faces_next", "›", LLRect(272, y - 31, 293, y - 61),
            "Next eight faces.", [this] { ++mFacePage; });
        mAllFaces = button(panel, "studio_faces_all", "All faces", LLRect(8, y - 66, 90, y - 91),
            "Select every face on this object.", [this] { selectFaceSet(false); });
        mInvertFaces = button(panel, "studio_faces_invert", "Invert", LLRect(95, y - 66, 177, y - 91),
            "Select the faces not currently selected.", [this] { selectFaceSet(true); });
        mResetUV = button(panel, "studio_uv_reset", "Center texture", LLRect(),
            "Set both offsets to zero for the selected diffuse face.", [this] {
                if (previewFace()) commitUVOffset(0.f, 0.f);
            });
        LLUICtrl::Params preview;
        preview.name("studio_uv_preview");
        preview.rect(LLRect(8, y - 100, 293, y - 182));
        preview.tool_tip("Drag to offset. In Creator Mode, drag the lower-right handle to scale or the top handle to rotate. Advanced PBR channels use the native controls below.");
        preview.mouse_opaque(true);
        mUVPreview = new UVPreview(preview, *this);
        mUVPreview->setFollows(FOLLOWS_TOP | FOLLOWS_LEFT);
        panel.addChild(mUVPreview);
    }

    LLTextureCtrl* activeSwatch() const
    {
        for (auto* ctrl : mSwatches)
            if (ctrl && ctrl->isInVisibleChain() && ctrl->isInEnabledChain()) return ctrl;
        return nullptr;
    }

    LLViewerObject* faceObject() const
    {
        auto selection = LLSelectMgr::instance().getSelection();
        if (selection->getObjectCount() != 1 || !mRadioGroupEdit->isInVisibleChain()) return nullptr;
        auto* object = selection->getFirstObject();
        return object && !object->isDead() && object->getVolume() && object->permModify() ? object : nullptr;
    }

    S32 previewFaceIndex() const
    {
        auto* object = faceObject();
        if (!object || mRadioGroupEdit->getValue().asString() != "radio select face") return -1;
        auto selection = LLSelectMgr::instance().getSelection();
        auto* node = selection->findNode(object);
        if (!node) return -1;
        S32 index = -1;
        for (S32 face = 0; face < object->getNumTEs() && face < SELECT_MAX_TES; ++face)
        {
            if (!node->isTESelected(face)) continue;
            if (index != -1) return -1;
            index = face;
        }
        return index;
    }

    const LLTextureEntry* previewFace() const
    {
        const S32 face = previewFaceIndex();
        if (face < 0 || gSavedSettings.getBOOL("SyncMaterialSettings")) return nullptr;
        const auto* offset = mOffsetU;
        if (!offset || !offset->isInVisibleChain() || !offset->isInEnabledChain()) return nullptr;
        const auto* entry = faceObject()->getTE(U8(face));
        return entry && !entry->getGLTFMaterial() && entry->getTexGen() == LLTextureEntry::TEX_GEN_DEFAULT ?
            entry : nullptr;
    }

    bool commitUVOffset(F32 u, F32 v)
    {
        auto* horizontal = mOffsetU;
        auto* vertical = mOffsetV;
        if (!horizontal || !vertical || !horizontal->isInEnabledChain() || !vertical->isInEnabledChain())
            return false;
        horizontal->forceSetValue(LLSD(u));
        vertical->forceSetValue(LLSD(v));
        horizontal->onCommit(); // The native diffuse callback commits both fields together.
        return true;
    }

    bool commitUVTransform(F32 u,F32 v,F32 scaleU,F32 scaleV,F32 rotation)
    {
        if(!previewFace())return false;
        const std::array<const char*,5> names{"TexOffsetU","TexOffsetV","TexScaleU","TexScaleV","TexRot"};
        const std::array<F32,5> values{u,v,llclamp(scaleU,-100.f,100.f),llclamp(scaleV,-100.f,100.f),std::remainder(rotation,2.f*F_PI)*RAD_TO_DEG};
        std::array<LLSpinCtrl*,5> fields{};
        for(size_t i=0;i<names.size();++i)
        {
            fields[i]=mTexture->findChild<LLSpinCtrl>(names[i]);
            if(!fields[i]||!fields[i]->isInEnabledChain()||!std::isfinite(values[i]))return false;
        }
        for(size_t i=0;i<fields.size();++i)fields[i]->forceSetValue(LLSD(values[i]));
        fields[0]->onCommit(); // Native callback sends the complete TE once.
        return true;
    }

    void updateFaceButtons()
    {
        if (mMaterialRadio)
            for (S32 index = 0; index < S32(mMaterialChannels.size()); ++index)
            {
                auto* channel = mMaterialChannels[index];
                channel->setVisible(mMaterialRadio->getVisible());
                channel->setEnabled(mMaterialRadio->getEnabled());
                channel->setToggleState(mMaterialRadio->getSelectedIndex() == index);
            }
        mTexturePicker->setEnabled(activeSwatch() != nullptr);
        auto* object = faceObject();
        const LLUUID id = object ? object->getID() : LLUUID::null;
        if (id != mFaceObject)
        {
            mFaceObject = id;
            mFacePage = 0;
        }
        const S32 count = object ? llmin(S32(object->getNumTEs()), S32(SELECT_MAX_TES)) : 0;
        mFacePage = llclamp(mFacePage, 0, llmax(0, (count - 1) / 8));
        auto selection = LLSelectMgr::instance().getSelection();
        const bool faceMode = mRadioGroupEdit->getValue().asString() == "radio select face";
        for (S32 i = 0; i < S32(mFaces.size()); ++i)
        {
            const S32 face = mFacePage * 8 + i;
            const auto* entry=face<count?object->getTE(U8(face)):nullptr;
            const LLUUID asset=mCreatorInspector&&entry?entry->getID():LLUUID::null;
            if(asset!=mFaceThumbnailIDs[i])
            {
                mFaceThumbnailIDs[i]=asset;
                if(asset.notNull())mFaces[i]->setImageOverlay(asset);
                else mFaces[i]->setImageOverlay(std::string{});
            }
            mFaces[i]->setEnabled(face < count);
            mFaces[i]->setVisible(count > 0);
            const std::string label = face < count ? std::to_string(face + 1) : "–";
            if (mFaces[i]->getLabelUnselected() != label) mFaces[i]->setLabel(label);
            mFaces[i]->setToggleState(face < count && faceMode && selection->contains(object, face));
        }
        mPreviousFaces->setVisible(count > 0);
        mNextFaces->setVisible(count > 0);
        mPreviousFaces->setEnabled(mFacePage > 0);
        mNextFaces->setEnabled((mFacePage + 1) * 8 < count);
        mAllFaces->setVisible(count > 0);
        mInvertFaces->setVisible(count > 0);
        mAllFaces->setEnabled(count > 0);
        mInvertFaces->setEnabled(count > 0 && faceMode);
        const bool showUV = previewFace() != nullptr;
        mUVPreview->setVisible(showUV);
        mResetUV->setVisible(showUV);
        const std::string status = count ? std::to_string(count) + (count == 1 ? " face · pick to edit" : " faces · pick to edit") :
            "Select one editable object";
        if (mFaceStatus->getText() != status) mFaceStatus->setText(status);
    }

    void chooseFace(S32 face)
    {
        auto* object = faceObject();
        if (!object || face < 0 || face >= object->getNumTEs() || face >= SELECT_MAX_TES) return;
        auto& manager = LLSelectMgr::instance();
        if (mRadioGroupEdit->getValue().asString() == "radio select face" &&
            gKeyboard && (gKeyboard->currentMask(true) & MASK_SHIFT))
        {
            if (manager.getSelection()->contains(object, face)) manager.remove(object, face);
            else manager.addAsIndividual(object, face);
        }
        else
        {
            LLPointer<LLViewerObject> keepAlive(object);
            mRadioGroupEdit->setValue("radio select face");
            mRadioGroupEdit->onCommit();
            if (!keepAlive->isDead() && keepAlive->permModify() &&
                mRadioGroupEdit->getValue().asString() == "radio select face")
            {
                manager.deselectAll();
                manager.selectObjectOnly(keepAlive.get(), face);
            }
        }
        dirty();
    }

    void selectFaceSet(bool invert)
    {
        LLPointer<LLViewerObject> object(faceObject());
        if (!object) return;
        auto& manager = LLSelectMgr::instance();
        auto selection = manager.getSelection();
        std::array<S32, SELECT_MAX_TES> chosen{};
        S32 count = 0;
        for (S32 face = 0; face < object->getNumTEs() && face < SELECT_MAX_TES; ++face)
            if (!invert || !selection->contains(object.get(), face)) chosen[count++] = face;
        mRadioGroupEdit->setValue("radio select face");
        mRadioGroupEdit->onCommit();
        if (object->isDead() || !object->permModify() ||
            mRadioGroupEdit->getValue().asString() != "radio select face") return;
        manager.deselectAll();
        if (count)
        {
            manager.selectObjectOnly(object.get(), chosen[0]);
            if (manager.getSelection()->contains(object.get()))
                for (S32 i = 1; i < count; ++i) manager.addAsIndividual(object.get(), chosen[i]);
        }
        dirty();
    }

};

#endif
