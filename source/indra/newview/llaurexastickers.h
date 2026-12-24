/** Profile sticker editing and bounded atlas rendering. LGPL-2.1-only. */
#pragma once
#include "llfloater.h"
#include "lluiimage.h"
#include <array>
#include <functional>
#include <span>
class LLAurexaStickerGrid;
namespace AurexaStickers {
inline constexpr size_t placementLimit = 12;
inline constexpr size_t freePlacementLimit = 30;
enum class Layer { Legacy, Behind, Top, Foreground };
bool freePlacement();
std::array<LLRect,placementLimit> bannerZones(const LLRect& banner);
void clearEditorTarget(LLView*);
void registerItems(const LLSD&);bool isSticker(const std::string&);LLUIImagePtr image(const std::string&,bool animate=true,int variant=0);
void draw(const LLUUID&,LLView*,std::span<const LLRect> safeZones={},Layer=Layer::Legacy,
          std::span<const LLRect> protectedAreas={});
bool mouseDown(const LLUUID&,LLView*,S32,S32,MASK);bool hover(LLView*,S32,S32);bool mouseUp(LLView*);
void begin(const std::string& item);void open(const std::string& item="");void load();void save();void discard();void close();void add(const std::string&,int variant=0);void remove();void layer(int direction);
LLSD items();LLSD placements();LLSD selection();void change(const LLSD&);void select(S32);std::string status();bool editing();
LLSD library(const std::string& search="",const std::string& category="all");
void undo();void redo();void copy();void paste();void flip(bool horizontal);void favorite(const std::string&);
void preview(const LLSD&,LLView*,S32,S32);void dropPreview();
void cancelPreview();
// The shop has not answered yet; what you own and placed is here; it differs from what was saved.
bool waiting();bool ready();bool unsaved();
}
class LLFloaterAurexaStickers final:public LLFloater {
public:explicit LLFloaterAurexaStickers(const LLSD& key):LLFloater(key){}bool postBuild() override;void onOpen(const LLSD&) override;void onClose(bool) override;void draw() override;
bool handleKeyHere(KEY key,MASK mask) override;
private:void refresh() override;void fields();void filter();std::string mSignature,mFilter;F64 mSearchAt=0.;LLAurexaStickerGrid* mGrid=nullptr;
};
