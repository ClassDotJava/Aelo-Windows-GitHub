// SPDX-License-Identifier: LGPL-2.1-only
// Included in WildCard. The names saved with a hand are presentation only.
// A played card always resolves through the fixed tool list below.
class Hud;
class Dealer final : public LLPanel
{
    using Picks=std::vector<S32>;
    enum Page : S32 { Combine, Library, Hands, Pockets, Sleeve, Pages };
    enum More : S32 { Light=handSize, Friends, Atlas, Graphics, Tools };
    static_assert(Tools==Animals);
    static constexpr S32 slots=10,handsShown=4,windowsShown=4;
    static constexpr F32 heroX=97.f; // where a new card is made
    // A later one lies on top of an earlier one.
    enum Button : S32 {
        Tab=0, Exit=Pages, Clear, Back, Faces=Back+Backs, Look, Previous, Next, Primary, Secondary, Surprise, Joker,
        Pick, Slot=Pick+Tools, Ace=Slot+slots, Remove, Quick, Hare, Trick, Total
    };
    enum Suggestion : S32 { Browse, Mail, Purchases, Rewear, Lighting, Crowd, Suggestions };
    struct Play { std::string title; Picks tools; LLSD look; };
    struct Setup {
        std::string title;
        std::array<S32,handSize> order{};
        std::vector<const RPToolCatalog::Tool*> pins;
        S32 back=0,hand=0;
        bool dark=false;
    };
    static constexpr S32 maxPlays=24,maxHands=12;
    static constexpr const char* storage="AeloWildCardLibrary";
    static constexpr const char* pages[]={"Combine","My deck","Hands","Pockets","Sleeve"};
    static constexpr const char* names[]={"Inventory","Outfits","Camera","Chat","Places","Sky","People","Map","Graphics"};
    static constexpr const char* commands[]={"classic_inventory","appearance","snapshot","chat","places","aurexa_environment","people","map","aurexa_graphics"};
    static constexpr const char* scenes[]={"Dressing Room","Photo Studio","The Social","Styling Room","Voyager","Cinema","Wild Mix"};
    static constexpr const char* suggestions[]={"Combine","Messages","Received","Last outfit","Lighting","Flow"};
    static constexpr const char* tricks[]={"Mix two cards","Unread messages","What people gave you","Your last outfit","A favorite light","Dance flow"};
    Hud& h;
    LLUUID owner,previousOutfit,currentOutfit;
    std::vector<Play> library;
    std::vector<Setup> saved;
    std::vector<Pocket::Loose> loose;
    Picks chosen;
    LLSD undo;
    // from is the first card on the sheet, chip the one that shows its marks.
    S32 page=none,seen=Combine,from=0,chip=none,ace=Camera,featured=0,tip=Browse,trick=Browse,sure=none;
    S32 hoverID=none,dragging=none,dragX=0,dragY=0,px=0,py=0;
    F32 start=0.f,inkAt=-9.f,flyAt=-9.f,spinAt=-9.f,turned=0.f;
    F64 suggestAt=0.,confirmUntil=0.,outfitUntil=0.,lightingUntil=0.,noticeUntil=0.;
    bool revealPending=false,keep=true,rare=false,shown=false,landed=true,spun=true;
    std::string notice,draftName;
    Play flying;
    LLButton* buttons[Total]{};
    LLLineEditor* field=nullptr;
    LLRect zones[Total]{};
    F32 heat[Total]{};
    // The painted table: its middle, and how large one unit of its plan is.
    F32 bx=0.f,by=0.f,bs=1.f;
    Spring open{12.f,.58f},join{14.f,.5f},bump{17.f,.28f},flip{12.f,.6f},fool{10.f,.42f},quick{14.f,.4f},rise{11.f,.6f};
    static bool contains(const Picks& ids,S32 id);
    static S32 recipe(const Picks& ids);
    static std::string summary(const Picks& ids);
    static std::string clean(std::string text);
    static bool remembers(const Picks& ids);
    void loadLibrary();
    void persist();
    void leave(bool removePopup=true);
    void onTopLost() override {leave(false);}
    void arrange();
    void cancel();
    void selectPage(S32 next,S32 position=0);
    void choose(Picks ids);
    void reveal(bool first);
    void press(S32 id);
    void message(const std::string& s);
    void saveEntry();
    void removeEntry(S32 item);
    void useHand(S32 item);
    void suggest();
    void joker(S32 which);
    void surprise();
    void useAce();
    bool made() const {return chosen.size()>=2 && !revealPending;}
    S32 available() const;
    S32 perSheet() const {return page==Library?slots:handsShown;}
    S32 target(S32 x,S32 y) const;
    std::string aceName(S32 value) const;
    Picks aceTools(S32 value) const;
    LLSD capture(const Picks& ids) const;
    void apply(const LLSD& look);
    void launch(Play play);
    // Where things lie on the table. Drawing and clicking share these.
    Spot board() const;
    LLRect zone(F32 x,F32 y,F32 w,F32 h) const;
    LLVector2 pickAt(S32 i) const;
    LLVector2 slotAt(S32 i) const;
    LLVector2 quickAt() const;
    void action(const Spot& p,S32 id,const std::string& text,F32 x,F32 y,F32 w,bool on=false,F32 px_=15.f);
    void chips(const Spot& p,S32 item,F32 x,F32 y,bool star);
    void paintTable();
    void paintMix(const Spot& p);
    void paintDeck(const Spot& p);
    void paintHands(const Spot& p);
    void paintPockets(const Spot& p);
    void paintSleeve(const Spot& p);
    void fan(const Spot& p,F32 x,F32 y,F32 k,const Setup& setup,F32 hot,S32 card,S32 layer);
    void paintQuick();
    void paintFlight();
public:
    Dealer(const LLPanel::Params& params,Hud& hud);
    void enter(S32 next=Combine,S32 first=none,S32 second=none);
    bool active() const {return page!=none;}
    // How far up the table reaches while it is out.
    F32 crest() const {return by+246.f*bs;}
    F32 out() const {return llclamp(open.x,0.f,1.f);}
    void sleep();
    void tick(bool fresh,bool covered,F32 elapsed);
    S32 tool(S32 id) const;
    bool handles(S32 x,S32 y) const {return active() || target(x,y)!=none;}
    bool key(KEY code,MASK mask,bool repeated);
    bool handleMouseDown(S32 x,S32 y,MASK mask) override;
    bool handleMouseUp(S32 x,S32 y,MASK mask) override;
    bool handleHover(S32 x,S32 y,MASK mask) override;
    bool handleDoubleClick(S32 x,S32 y,MASK mask) override;
    bool handleRightMouseDown(S32 x,S32 y,MASK mask) override;
    bool handleScrollWheel(S32 x,S32 y,S32 clicks) override;
    void onMouseCaptureLost() override {dragging=none;LLPanel::onMouseCaptureLost();}
    void draw() override;
};
