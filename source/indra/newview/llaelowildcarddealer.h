// SPDX-License-Identifier: LGPL-2.1-only
// Included in WildCard. The names saved with a hand are presentation only.
// A played card always resolves through the fixed tool list below.
class Hud;
class Dealer final : public LLPanel
{
    using Picks=std::vector<S32>;
    enum Page : S32 { Combine, Library, Hands, Pockets, Sleeve, Pages };
    enum More : S32 { Light=handSize, Friends, Atlas, Graphics, Tools };
    enum Button : S32 {
        Tab=0, Exit=Pages, Faces, Back, Previous, Next, Primary, Secondary, Remove, Clear,
        Pick, Quick=Pick+Tools, Trick, Edge, Total
    };
    enum Suggestion : S32 { Browse, Mail, Purchases, Rewear, Lighting, Crowd };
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
    Hud& h;
    Table suits{"aurexa/signature/wildcard-suits.png"};
    Table art{"aurexa/signature/wildcard-sleight.png"};
    LLUUID owner,previousOutfit,currentOutfit;
    std::vector<Play> library;
    std::vector<Setup> saved;
    Picks chosen;
    LLSD undo;
    S32 page=none,index=0,ace=Camera,featured=0,tip=Browse,oldTip=Browse;
    S32 hoverID=none,dragging=none,dragX=0,dragY=0,px=0,py=0;
    F32 start=0.f,inkAt=-1.f,played=-1.f,flipped=-1.f;
    F64 suggestAt=0.,confirmUntil=0.,assignAt=0.,outfitUntil=0.,lightingUntil=0.;
    F32 sleeveAt=-1.f;
    bool revealPending=false;
    bool confirm=false,rare=false,shown=false;
    std::string notice,draftName;
    F64 noticeUntil=0.;
    LLButton* buttons[Total]{};
    LLLineEditor* field=nullptr;
    LLRect zones[Total]{};
    F32 heat[Total]{};
    S32 head=0,rail=0,mid=0,form=0,formW=0;
    F32 face=0.f;
    static bool contains(const Picks& ids,S32 id);
    static S32 recipe(const Picks& ids);
    static std::string summary(const Picks& ids);
    static std::string clean(std::string text);
    void loadLibrary();
    void persist();
    void leave(bool removePopup=true);
    void onTopLost() override {leave(false);}
    void arrange();
    void cancel();
    void selectPage(S32 next,S32 position=0);
    void choose(Picks ids);
    void press(S32 id);
    void message(const std::string& s);
    void saveEntry();
    void removeEntry();
    void useHand();
    void deal();
    void suggest();
    void joker();
    void useAce();
    S32 available() const;
    S32 target(S32 x,S32 y) const;
    std::string aceName(S32 value) const;
    LLSD capture(const Picks& ids) const;
    void apply(const LLSD& look);
    void launch(Play play);
    void action(S32 id,const std::string& text,bool primary=false);
    void drawFelt();
    void drawCard(S32 kind,S32 value,Card c,F32 phase=1.f,F32 shine=0.f);
    void flourish(const Card& card,F32 t);
    void paintMix();
    void paintPage();
    void paintRail();
    void handCard(S32 slot,const Card& card,const Setup* savedHand=nullptr);
    std::string handCaption(S32 slot) const;
    void paintQuick();
public:
    Dealer(const LLPanel::Params& params,Hud& hud);
    void enter(S32 next=Combine,S32 first=none,S32 second=none);
    bool active() const {return page!=none;}
    void sleep();
    void tick(bool fresh,bool covered,F32 elapsed);
    S32 tool(S32 id) const;
    bool handles(S32 x,S32 y) const {return active() || target(x,y)!=none;}
    bool key(KEY code,MASK mask,bool repeated);
    bool handleMouseDown(S32 x,S32 y,MASK mask) override;
    bool handleMouseUp(S32 x,S32 y,MASK mask) override;
    bool handleHover(S32 x,S32 y,MASK mask) override;
    bool handleDoubleClick(S32 x,S32 y,MASK mask) override;
    bool handleScrollWheel(S32 x,S32 y,S32 clicks) override;
    void onMouseCaptureLost() override {dragging=none;LLPanel::onMouseCaptureLost();}
    void draw() override;
};
