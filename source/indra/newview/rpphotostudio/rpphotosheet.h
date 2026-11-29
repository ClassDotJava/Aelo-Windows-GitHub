/** Photo Studio tool pages, drawn natively. LGPL-2.1-only.
 *
 * Each page (Lens & focus, Frame, Light, Looks, Scenes, Subjects and the
 * Graphics drawer) is a short list of cards: sliders, steppers, switches,
 * chip choices, preset tiles and buttons. Every control reads and writes the
 * classic widget it stands for and commits it the same way, so behaviour,
 * restore and RLV checks are unchanged. Text fields, the subject list and the
 * preview stay real widgets, placed inside the cards. */
#pragma once
#include "llpanel.h"
#include "v4color.h"
#include <functional>
#include <string>
#include <utility>
#include <vector>

class LLUICtrl;
namespace RPPhotoStudio
{
struct SheetRow
{
    enum Kind { Section, Note, Buttons, Toggle, Slider, Stepper, Chips, Tiles, Widget };
    Kind kind = Note;
    std::string label;            // title, caption or note text
    std::vector<std::string> ids; // the classic widgets this row drives
    std::vector<std::string> names; // button labels, chip labels (empty: from the list's items)
    float low = 0.f, high = 1.f, step = .01f;
    int digits = 2;
    std::string unit;
    int height = 0;               // Widget rows: the real widget's height
    bool primary = false;         // Buttons: the first is the main action
    std::string apply;            // Chips/Tiles: a button pressed after choosing
    std::vector<LLColor4> colors; // Tiles: one swatch per tile
};

class Sheet final : public LLPanel
{
public:
    using Find = std::function<LLUICtrl*(const std::string&)>;
    Sheet(std::vector<SheetRow> rows, Find find);
    // Lays the page out for this width; returns its height. Kept widgets are
    // placed; every other classic widget on the page is hidden (restore() undoes it).
    int arrange(int width);
    void restore();
    void draw() override;
    bool handleMouseDown(S32 x, S32 y, MASK mask) override;
    bool handleMouseUp(S32 x, S32 y, MASK mask) override;
    bool handleHover(S32 x, S32 y, MASK mask) override;

    // The pages.
    static std::vector<SheetRow> page(const std::string& name);

private:
    struct Hit
    {
        LLRect rect;
        std::function<void(S32 x, bool down)> press; // x for sliders; down false on drag
        bool drag = false, hold = false;
    };
    LLUICtrl* find(const std::string& id) const { return mFind ? mFind(id) : nullptr; }
    void set(const std::string& id, const LLSD& value);
    void press(const std::string& id);

    struct Placed { LLRect rect; int row = -1; };
    std::vector<SheetRow> mRows;
    std::vector<LLRect> mRowRects, mCards;
    Hit mGrab;
    bool mGrabbing = false;
    Find mFind;
    std::vector<Hit> mHits;
    std::vector<std::pair<LLHandle<LLView>, bool>> mHidden; // hidden classic widgets and whether they were visible
    int mWidth = 0, mActive = -1;
    F64 mNextRepeat = 0.;
};
}
