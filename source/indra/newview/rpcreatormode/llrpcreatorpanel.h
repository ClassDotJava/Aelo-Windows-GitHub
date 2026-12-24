/** Creator Mode's one panel: textures, names, arranging, packing and every other tool. LGPL-2.1-only. */
#pragma once
#include "llrpcreatordraw.h"
#include "llrpcreatorrack.h"
#include "llrpcreatorupload.h"
#include "llrphudlayout.h"

class LLColorSwatchCtrl;
class LLLineEditor;
class LLRPCreatorPanel;

// What the panel and the stage ask of the workspace that holds them.
class LLRPCreatorScreen
{
public:
    virtual ~LLRPCreatorScreen() = default;
    virtual const RPHudLayout::CreatorLayout& areas() const = 0;
    virtual bool full() const = 0;                // the complete editor is open in the panel's place
    virtual void setFull(bool on) = 0;
    virtual const std::string& hand() const = 0;  // "move", "rotate" or "scale" while you place things by hand
    virtual void setHand(const std::string& id) = 0;
    virtual LLRPCreatorPanel& panel() = 0;
};

// Daylight or night for your eyes only, put back when you leave.
namespace RPCreatorSky
{
enum class Look { AsItIs, Daylight, Night };
Look now();
void show(Look look);
void restore();
}

// The plain render for your eyes only: no shadows, glow or effects. Nothing
// of it is saved, and all of it is put back when you leave.
namespace RPCreatorFlat
{
bool on();
void keep(); // every frame of Creator Mode
void restore();
}

class LLRPCreatorPanel final : public LLRPCreatorPane
{
public:
    enum class Tab { Textures, Names, Arrange, Pack };
    enum class Open { None, Outfits, Tools, Upload };
    using Cell = LLRPCreatorRack::Cell;
    using Cells = LLRPCreatorRack::Cells;
    using Rigs = LLRPCreatorRack::Rigs;

    void build();
    Tab tab() const { return mTab; }
    void show(Tab tab);
    void show(Open open);
    Open open() const { return mOpen; }
    bool wall() const { return mOpen == Open::None && mTab == Tab::Arrange && mShop; }
    void showWall() { mShop = true; show(Tab::Arrange); }

    const Rigs& only() const { return mRigs; } // what you put on goes on these. None means all of them
    S32 column() const { return mColumn; }
    void choose(S32 part, S32 colour, bool add);
    void chooseColour(S32 colour);
    void chooseRig(S32 rig);
    std::string describe(const Cells& cells) const;
    // Shown on the clothes while a texture is held over them; gone when you move on.
    void tryOn(const LLUUID& item, const Cells& cells, const Rigs& rigs);

    bool handleDragAndDrop(S32 x, S32 y, MASK mask, bool drop, EDragAndDropType type, void* data,
                           EAcceptance* accept, std::string& tooltip) override;

protected:
    void paint() override;
    void press(const std::string& id) override;
    void twice(const std::string& id) override;
    void slide(const std::string& id, F32 value, bool first, bool done) override;
    bool carry(const std::string& id) override;

private:
    struct Choice { std::string id, label, hint; bool on = false; LLUUID dot; bool dotted = false; };
    S32 width() const { return getRect().getWidth(); }
    S32 left() const;
    S32 right() const;
    void header();
    void footer();
    S32 welcome(S32 y);
    S32 textures(S32 y);
    S32 rigs(S32 y);
    S32 chosenRigs(S32 y);
    S32 sheet(S32 y);
    S32 tiles(S32 y);
    S32 adjust(S32 y);
    S32 names(S32 y);
    S32 arrange(S32 y);
    S32 wallTools(S32 y);
    S32 pack(S32 y);
    S32 photos(S32 y); // the rack's own product pictures
    S32 outfits(S32 y);
    S32 tools(S32 y);
    S32 uploads(S32 y);
    S32 zone(S32 y, bool roomy);
    S32 fileRow(S32 y, const LLRPCreatorUpload::File& file);
    void bottom(const LLRect& area); // the button that always stays in reach
    void uploadBottom(S32 y);
    S32 foot() const;                // the room that button needs
    void held();                     // files are over the viewer
    void stand(bool join);

    S32 heading(S32 y, const std::string& label, const std::string& link = std::string(), const std::string& id = std::string(),
                const std::string& hint = std::string());
    S32 words(S32 y, const std::string& text);
    S32 segments(S32 y, const std::string& id, const std::vector<std::string>& labels, S32 chosen, const std::vector<std::string>& hints = {});
    S32 chips(S32 y, const std::vector<Choice>& list);
    S32 big(S32 y, const std::string& id, const std::string& label, bool main, bool enabled = true, const std::string& hint = std::string());
    S32 note(S32 y, const std::string& text, const std::string& id, const std::string& label, const std::string& hint = std::string(),
             const std::string& other = std::string(), const std::string& otherLabel = std::string(), const std::string& otherHint = std::string());
    S32 measure(S32 y, const std::string& label, const std::string& id, F32 value, const std::string& hint = std::string());
    S32 tick(S32 y, const std::string& id, const std::string& label, bool on, const std::string& right, const std::string& hint);
    void between(const LLRect& box, const std::string& id, const std::vector<std::string>& labels, S32 chosen, const std::vector<std::string>& hints);
    S32 option(S32 y, const std::string& id, const std::string& label, bool on, const std::string& hint = std::string());
    void square(const LLRect& box, const Cell& cell, const LLRPCreatorRack::Look& look);
    F32 able(const std::string& id, bool on) { return ease("able" + id, on ? 1.f : 0.f); }
    void dot(S32 x, S32 y, S32 size, const LLUUID& picture) const;
    void field(const LLRect& box, const std::string& key, const std::string& value, const std::string& empty, const std::string& hint = std::string(),
               bool plain = false);

    void type(const std::string& key, const std::string& text);
    void search(const LLRect& box, const std::string& key, const std::string& value, const std::string& empty);
    void cross(const LLRect& box, const std::string& key, F32 here);
    void finishTyping(bool keep);
    void live(const std::string& key, const std::string& text);
    void typed(const std::string& key, const std::string& text);
    void sortTiles();
    void tidy(); // drops squares that are no longer on the sheet
    std::string selected() const { return describe(mCells); }

    LLLineEditor* mType = nullptr;
    LLColorSwatchCtrl* mPicker = nullptr;
    std::string mTyping, mTypingWas;
    LLRect mTypeBox, mBody;
    bool mTypeSeen = false, mTypeNew = false;
    U32 mNews = 0; // how often the upload list got something new
    F64 mTypeSince = 0.;

    Tab mTab = Tab::Textures;
    Open mOpen = Open::None;
    S32 mColumn = 0;
    Rigs mRigs;
    Cells mCells;
    std::string mOutfit;
    bool mAdjust = false, mShop = false;
    bool mAll = false; // looking through your whole inventory for one
    std::string mFind, mTool;
    std::vector<std::pair<LLRect, Cell>> mSquares;
    // A square turns from its old texture into its new one.
    struct Worn { LLUUID now, was; bool material = false, wasMaterial = false; LLColor4 tint, wasTint; AeloMotion::Spring turn; };
    std::map<Cell, Worn> mWorn;
    Rigs mWornRigs;
    std::map<std::string, S32> mSegment; // where each switch last stood
    AeloMotion::Spring mStick;
    bool mPainted = false;
    // What the Upload button says right now. A click only counts for exactly that.
    S32 mAskFiles = 0;
    S64 mAskPrice = 0;
    F64 mAskSince = 0.;

    struct Tile { size_t index = 0; std::string tag; }; // its place in the library, and the rig it is made for
    std::vector<Tile> mTiles;
    S32 mAdded = -1; // the column the last + Colour made
    size_t mOwnTiles = 0; // the first ones belong to this outfit
    std::string mTileStamp;
    LLUUID mTry;
    Cells mTryCells;
    Rigs mTryRigs;
    U32 mTryFrame = 0;

    std::vector<LLRPCreatorRack::Row> mRows;
    S32 mCounts[3] = {0, 0, 0};
    F64 mRowsAt = 0.;
    U64 mRowsStamp = 0;

    S32 mFrom = 0;
    F32 mGap = .25f;
    std::string mBy[3] = {"0", "0", "0"};
    std::string mGroup;
};
