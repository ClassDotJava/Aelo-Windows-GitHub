    // SPDX-License-Identifier: LGPL-2.1-only
    // ------------------------------------------------------------ Moments
    // Stories, quotes, places and landmarks, shared with friends on Aelo.
    // Part of LLFloaterAeloPhone::Impl in llaelophone.cpp. The numbers are
    // those of design/aelo-phone/moments-concept.html. What is shown comes
    // from AeloMoments (llaelomoments.h), and who sees what is decided by the
    // Aelo server, never here.
    using Moment = AeloMoments::Moment;
    using Kind = AeloMoments::Kind;
    enum MomentsTab { FeedTab, PlacesTab, ActivityTab, YouTab };
    enum class Sheet { None, New, More, Report };
    struct Step
    {
        Page page = Page::None;
        std::string moment;
        LLUUID person;
    };
    struct Laid
    {
        F32 scale = 0.f, px = 0.f;
        std::vector<std::string> lines;
    };
    struct MomentsView
    {
        S32 tab = FeedTab, placeTab = 0;
        F32 feed = 0.f, row = 0.f, places = 0.f, activity = 0.f, you = 0.f, other = 0.f, moment = 0.f, list = 0.f;
        bool finding = false;                       // the search box is over the feed
        std::string focus, filter;                  // the moment that is open, and the place your grid is narrowed to
        LLUUID person;
        std::vector<Step> trail;                    // the pages Back goes through

        // What is being written.
        AeloMoments::Draft draft;
        std::string words, reply, about;
        bool withPlace = false, shooting = false, editing = false, erasing = false, joining = false;
        F64 nextHere = 0.;
        std::vector<AeloMoments::Landmark> landmarks;
        LLUUID opening;

        // What lies over the pages: a sheet, and the story being watched.
        Sheet sheet = Sheet::None, shown = Sheet::None;
        std::string sheetFor;
        AeloMotion::Spring up, story;
        bool watching = false;
        std::vector<AeloMoments::Ring> reel;
        size_t ring = 0, at = 0;
        F32 played = 0.f;

        std::map<std::string, Laid> laid;           // words broken into lines, kept while they show
    };
    MomentsView mo;
    F32 viewTop = 0.f, viewEnd = ScreenH;           // a list's part of the screen: nothing outside it is pressed

    // ------------------------------------------------ small pieces
    static std::string joined(const std::string& a, const std::string& b) { return a.empty() ? b : b.empty() ? a : a + " \xC2\xB7 " + b; }
    static std::string trimmedWords(std::string words)
    {
        LLStringUtil::trim(words);
        return words;
    }
    static std::string age(S32 at)
    {
        const S32 gone = llmax(0, S32(time_corrected()) - at);
        if (gone < 60) return "now";
        if (gone < 3600) return llformat("%dm", gone / 60);
        if (gone < 86400) return llformat("%dh", gone / 3600);
        if (gone < 7 * 86400) return llformat("%dd", gone / 86400);
        return whenText(at);
    }
    static const char* reach(AeloMoments::Audience audience)
    {
        return audience == AeloMoments::Audience::Close ? "Close friends" : audience == AeloMoments::Audience::Everyone ? "Everyone" : "Friends";
    }
    static AeloMoments::Audience nextReach(AeloMoments::Audience audience) { return AeloMoments::Audience((S32(audience) + 1) % 3); }
    std::string nameOf(const LLUUID& id) const { return id == gAgentID ? me : displayName(id, "Loading..."); }
    std::string first(const LLUUID& id) const
    {
        const std::string name = nameOf(id);
        return name.substr(0, name.find(' '));
    }
    // How many were there, while that is still news.
    static std::string crowd(const Moment& m)
    {
        if (m.place.people <= 0 || S32(time_corrected()) - m.created > 900) return std::string();
        return llformat("%d here", m.place.people);
    }
    // An answer that may come once the phone is gone.
    AeloMoments::Done later(std::function<void(const std::string&)> run)
    {
        return [handle = self->getHandle(), run = std::move(run)](const std::string& trouble) { if (handle.get()) run(trouble); };
    }
    void press(F32 x, F32 y, F32 w, F32 h, std::function<void()> run)
    {
        const F32 from = llmax(y, viewTop), to = llmin(y + h, viewEnd);
        if (to - from > 2.f) c.hit(x, from, w, to - from, std::move(run));
    }
    bool showing(F32 y, F32 h) const { return y + h > viewTop && y < viewEnd; }

    // A picture that fills its box, cut at the sides or at the top and bottom.
    void photo(LLTexture* texture, F32 shape, F32 x, F32 y, F32 w, F32 h, F32 r)
    {
        if (!texture || c.alpha <= .004f) return;
        const F32 box = w / h, u = shape > box ? box / shape : 1.f, v = shape > box ? 1.f : shape / box;
        const LLColor4 tint(1.f, 1.f, 1.f, c.alpha);
        AurexaProfileDraw::rounded(c.rect(x, y, w, h), c.L(r), tint, tint, texture,
            LLRectf(.5f - u * .5f, .5f + v * .5f, .5f + u * .5f, .5f - v * .5f));
    }
    // The painted backgrounds of a quote.
    void ground(S32 back, F32 x, F32 y, F32 w, F32 h, F32 r)
    {
        const S32 at = llclamp(back, 0, AeloMoments::Photo - 1);
        c.box(x, y, w, h, r, rgb(0x24242b));
        c.art(1750.f + F32(at % 2) * 148.f, 1170.f + F32(at / 2) * 148.f, 140.f, 140.f, x, y, w, h, 1.f, r);
    }
    void land(const AeloMoments::Place& place, F32 x, F32 y, F32 w, F32 h, F32 r)
    {
        c.box(x, y, w, h, r, rgb(0x1d3b4a), rgb(0x12303a));
        if (hidesPlace()) return;
        if (auto* picture = AeloMoments::map(place)) photo(picture, 1.f, x, y, w, h, r);
    }
    // A moment's picture, or its place on the map.
    void sight(const Moment& m, F32 x, F32 y, F32 w, F32 h, F32 r)
    {
        F32 shape = 1.f;
        auto* texture = m.picture ? AeloMoments::picture(m.id, shape) : nullptr;
        if (texture) photo(texture, shape, x, y, w, h, r);
        else if (!m.picture && !m.place.empty()) land(m.place, x, y, w, h, r);
        else c.box(x, y, w, h, r, rgb(0x2a2a33), rgb(0x1c1c22));
    }
    // The ring round someone's picture, bright while there is something new.
    void halo(const LLUUID& avatar, F32 cx, F32 cy, F32 r, bool bright)
    {
        if (bright && !c.atlas) c.disc(cx, cy, r, rgb(0x9b8cff), rgb(0xf29cc4));
        else if (bright) c.art(1898.f, 1466.f, 140.f, 140.f, cx - r, cy - r, r * 2.f, r * 2.f, 1.f, r);
        else c.disc(cx, cy, r, rgb(0x3a3a42));
        c.disc(cx, cy, r - 3.f, Black);
        c.portrait(avatar, nameOf(avatar), cx, cy, r - 6.f);
    }
    F32 chipWide(const std::string& words, F32 px, bool marked) { return c.measure(words, px, true) + (marked ? 40.f : 24.f) * px / 12.5f; }
    // A dark label over a picture. mark: 1 a pin, 2 a green dot.
    void chip(const std::string& words, F32 x, F32 y, F32 h, F32 px, S32 mark, F32 most = 0.f)
    {
        const F32 k = px / 12.5f, full = chipWide(words, px, mark == 1) + (mark == 2 ? 13.f * k : 0.f), w = most > 0.f ? llmin(full, most) : full;
        c.box(x, y, w, h, h * .5f, rgb(0x0c0c10, .66f));
        const F32 lead = mark == 1 ? 29.f * k : mark == 2 ? 25.f * k : 12.f * k;
        if (mark == 1) c.glyph(AeloIcons::Icon::Pin, x + 17.f * k, y + h * .5f, 15.f * k, Accent);
        if (mark == 2) c.disc(x + 15.5f * k, y + h * .5f, 3.5f * k, Green);
        c.text(words, x + lead, y + h * .5f, px, Ink, true, 0, w - lead - 7.f * k);
    }
    // A key to press: filled for the main one, soft for the other.
    void key(const std::string& words, F32 x, F32 y, F32 w, F32 h, bool filled, std::function<void()> run, S32 mark = 0, F32 px = 14.f)
    {
        if (filled) c.box(x, y, w, h, h * .5f, rgb(0x868dff), rgb(0x5b5fee));
        else c.box(x, y, w, h, h * .5f, rgb(0x2a2a31));
        const LLColor4& tint = filled ? Ink : Accent;
        const F32 wide = c.measure(words, px, true) + (mark ? 24.f : 0.f), lead = x + (w - wide) * .5f;
        if (mark == 1) c.glyph(AeloIcons::Icon::Pin, lead + 8.5f, y + h * .5f, 17.f, tint);
        if (mark == 2) c.sign(Sign::Plus, lead + 8.5f, y + h * .5f, 17.f, tint);
        c.text(words, lead + (mark ? 24.f : 0.f), y + h * .5f, px, tint, true);
        press(x, y, w, h, std::move(run));
    }
    void group(F32 y, S32 rows)
    {
        c.box(20.f, y, 350.f, F32(rows) * 52.f, 16.f, Tile);
        for (S32 i = 1; i < rows; ++i) c.box(36.f, y + F32(i) * 52.f, 334.f, .7f, 0.f, Line);
    }
    void heading(const char* words, F32 y) { c.text(words, 34.f, y, 12.f, Muted, true); }
    // A row that shows a choice and moves to the next when pressed.
    void choice(const std::string& label, const std::string& value, F32 y, AeloIcons::Icon icon, std::function<void()> run)
    {
        const F32 lead = icon == AeloIcons::Icon::None ? 36.f : 66.f;
        if (icon != AeloIcons::Icon::None) c.glyph(icon, 46.f, y + 26.f, 20.f, Accent);
        c.text(label, lead, y + 26.f, 16.f, Ink);
        if (!value.empty()) c.text(value, 336.f, y + 26.f, 16.f, Muted, false, 2);
        c.glyph(AeloIcons::Icon::Forward, 347.f, y + 26.f, 14.f, Muted);
        press(20.f, y, 350.f, 52.f, std::move(run));
    }
    void switched(const std::string& label, bool on, F32 y, AeloIcons::Icon icon, std::function<void()> run)
    {
        if (icon != AeloIcons::Icon::None) c.glyph(icon, 46.f, y + 26.f, 20.f, Accent);
        c.text(label, icon == AeloIcons::Icon::None ? 36.f : 66.f, y + 26.f, 16.f, Ink);
        c.toggle(304.f, y + 11.f, on);
        press(20.f, y, 350.f, 52.f, std::move(run));
    }
    // The three-way switch at the top of a list.
    void segments(const char* const (&names)[3], S32 on, F32 y, std::function<void(S32)> run)
    {
        c.box(20.f, y, 350.f, 34.f, 10.f, Tile);
        c.box(22.f + F32(on) * 115.3f, y + 2.f, 115.3f, 30.f, 8.f, rgb(0x47474f));
        for (S32 i = 0; i < 3; ++i)
        {
            c.text(names[i], 79.7f + F32(i) * 115.3f, y + 17.f, 14.f, Ink, on == i, 1);
            c.hit(20.f + F32(i) * 116.7f, y, 116.6f, 34.f, [this, i, run] { tap(); run(i); });
        }
    }
    // Words broken into lines once, for as long as they are on screen.
    const Laid& lay(const std::string& id, const std::string& words, F32 most, S32 type, std::initializer_list<F32> sizes, F32 tall)
    {
        if (mo.laid.size() > 240) mo.laid.clear();
        Laid& laid = mo.laid[id];
        if (laid.scale == c.s) return laid;
        laid.scale = c.s;
        for (const F32 px : sizes)
        {
            laid.px = px;
            laid.lines = c.wrap(words, px, most, type);
            if (F32(laid.lines.size()) * px * 1.2f <= tall) break;
        }
        return laid;
    }
    void lines(const Laid& laid, F32 x, F32 top, F32 step, const LLColor4& color, S32 type = Plain, S32 align = 0, bool lifted = false) const
    {
        for (size_t i = 0; i < laid.lines.size(); ++i)
            c.text(laid.lines[i], x, top + step * (F32(i) + .5f), laid.px, color, type, align, 0.f, lifted);
    }
    // One line of typing. The window's one field is laid over it once the page
    // has come to rest; until then the words are painted here.
    void typeBox(std::string& words, const std::string& label, F32 x, F32 y, F32 w, S32 most, std::function<void()> enter)
    {
        if (fieldFor != Field::Words || typed.words != &words)
            c.text(words.empty() ? label : words, x, y, 15.f, words.empty() ? Muted : Ink, false, 0, w);
        if (c.live) type = Typing{&words, label, x, y, w, most, false, std::move(enter)};
    }
    // Empties what is being typed, in the field too.
    void wipe(std::string& words)
    {
        words.clear();
        if (say && fieldFor == Field::Words && typed.words == &words) say->clear();
    }

    // ------------------------------------------------ moving about
    void go(Page to, const std::string& moment = std::string(), const LLUUID& who = LLUUID::null)
    {
        if (pushed != Page::None) mo.trail.push_back({pushed, mo.focus, mo.person});
        if (to == Page::Moment)
        {
            mo.focus = moment;
            mo.moment = 0.f;
            wipe(mo.reply);
            AeloMoments::replies(moment);
        }
        else if (to == Page::Person)
        {
            mo.person = who;
            mo.other = 0.f;
            AeloMoments::person(who);
        }
        mo.list = 0.f;
        sought.clear();
        pushed = to;
    }
    // One step back inside Moments, or false when the app itself is left.
    bool momentsBack()
    {
        if (mo.sheet != Sheet::None) { mo.sheet = Sheet::None; return true; }
        if (mo.watching) { mo.watching = false; return true; }
        if (pushed == Page::None) return false;
        if (pushed == Page::Compose) AeloMoments::dropShot();
        mo.opening.setNull();
        if (mo.trail.empty()) pushed = Page::None;
        else
        {
            const Step step = mo.trail.back();
            mo.trail.pop_back();
            pushed = step.page;
            if (step.page == Page::Person && step.person != mo.person) AeloMoments::person(step.person);
            if (step.page == Page::Moment && step.moment != mo.focus) AeloMoments::replies(step.moment);
            mo.focus = step.moment;
            mo.person = step.person;
        }
        return true;
    }
    void leaveMoments()
    {
        mo.sheet = mo.shown = Sheet::None;
        mo.up.snap(0.f);
        mo.story.snap(0.f);
        mo.watching = mo.finding = mo.editing = mo.erasing = false;
        mo.trail.clear();
        mo.opening.setNull();
        AeloMoments::dropShot();
    }
    void tab(S32 to)
    {
        mo.tab = to;
        mo.finding = mo.editing = false;
        mo.filter.clear();
        sought.clear();
        if (to == FeedTab) AeloMoments::refresh();
        else if (to == PlacesTab) AeloMoments::places(AeloMoments::Tab(mo.placeTab));
        else if (to == ActivityTab) AeloMoments::activity();
        else AeloMoments::person(gAgentID);
    }
    void openPerson(const LLUUID& id)
    {
        if (id == gAgentID)
        {
            mo.trail.clear();
            pushed = Page::None;
            tab(YouTab);
        }
        else go(Page::Person, std::string(), id);
    }
    void openMoment(const Moment& m)
    {
        tap();
        if (m.kind != Kind::Story) { go(Page::Moment, m.id); return; }
        mo.reel = {AeloMoments::Ring{m.owner, {m}}};
        watchFrom(0, 0);
    }
    void openStory(const LLUUID& owner)
    {
        mo.reel = AeloMoments::store().rings;
        for (size_t i = 0; i < mo.reel.size(); ++i)
            if (mo.reel[i].owner == owner) { watchFrom(i, unseen(mo.reel[i])); return; }
    }
    static size_t unseen(const AeloMoments::Ring& ring)
    {
        for (size_t i = 0; i < ring.moments.size(); ++i)
            if (!ring.moments[i].seen) return i;
        return 0;
    }
    void watchFrom(size_t ring, size_t at)
    {
        mo.ring = ring;
        mo.at = at;
        mo.played = 0.f;
        wipe(mo.reply);      // what was being written was for the one before
        mo.watching = true;
    }
    void turnStory(bool onward)
    {
        if (!mo.watching || mo.ring >= mo.reel.size()) return;
        if (onward && mo.at + 1 < mo.reel[mo.ring].moments.size()) watchFrom(mo.ring, mo.at + 1);
        else if (onward && mo.ring + 1 < mo.reel.size()) watchFrom(mo.ring + 1, unseen(mo.reel[mo.ring + 1]));
        else if (onward) mo.watching = false;
        else if (mo.at > 0) watchFrom(mo.ring, mo.at - 1);
        else if (mo.ring > 0) watchFrom(mo.ring - 1, 0);
        else mo.played = 0.f;
    }
    void more(const std::string& id)
    {
        mo.sheet = Sheet::More;
        mo.sheetFor = id;
    }
    void visit(const AeloMoments::Place& place)
    {
        tap();
        note("Going to " + place.name());
        AeloMoments::go(place, later([this](const std::string& trouble) { if (!trouble.empty()) note(trouble); }));
    }

    // ------------------------------------------------ the feed
    void tabs()
    {
        c.box(0.f, 700.f, ScreenW, 80.f, 0.f, Black % 0.f, Black % .92f);     // a list fades out behind the bar
        c.box(0.f, 780.f, ScreenW, 64.f, 0.f, Black % .92f, Black);
        c.box(14.f, 758.f, 362.f, 64.f, 32.f, rgb(0x2b2b34, .97f), rgb(0x22222a, .97f));
        const struct { AeloIcons::Icon icon; const char* label; } keys[] = {{AeloIcons::Icon::Home, "Feed"}, {AeloIcons::Icon::Map, "Places"},
            {AeloIcons::Icon::None, ""}, {AeloIcons::Icon::Bell, "Activity"}, {AeloIcons::Icon::Profile, "You"}};
        c.hit(14.f, 758.f, 362.f, 64.f, [] {});
        for (S32 i = 0; i < 5; ++i)
        {
            const F32 x = 57.f + F32(i) * 69.f;
            if (i == 2)
            {
                if (!c.atlas) c.disc(x, 790.f, 24.f, rgb(0x9b8cff), rgb(0xf29cc4));
                c.art(1898.f, 1466.f, 140.f, 140.f, x - 24.f, 766.f, 48.f, 48.f, 1.f, 24.f);
                c.sign(Sign::Plus, x, 790.f, 26.f, Ink);
                c.hit(x - 30.f, 758.f, 60.f, 64.f, [this] { tap(); mo.sheet = Sheet::New; });
                continue;
            }
            const S32 which = i > 2 ? i - 1 : i;
            const LLColor4& tint = mo.tab == which ? Ink : Muted;
            c.glyph(keys[i].icon, x, 783.f, 23.f, tint);
            c.text(keys[i].label, x, 805.f, 10.5f, tint, false, 1);
            if (which == ActivityTab && AeloMoments::store().unread > 0 && mo.tab != which)
            {
                c.disc(x + 11.f, 774.f, 8.f, Red);
                c.text(AeloMoments::store().unread > 9 ? std::string("9+") : llformat("%d", AeloMoments::store().unread), x + 11.f, 774.f, 10.f, Ink, true, 1);
            }
            c.hit(x - 32.f, 758.f, 64.f, 64.f, [this, which] { tap(); tab(which); });
        }
    }
    void rings(F32 top)
    {
        const auto& s = AeloMoments::store();
        const bool own = !s.rings.empty() && s.rings.front().owner == gAgentID;
        const size_t count = s.rings.size() + (own ? 0 : 1);
        mo.row = llclamp(mo.row, 0.f, llmax(0.f, F32(count) * 77.f + 19.f - ScreenW));
        ringsWheel = &mo.row;
        ringsTop = llmax(top, viewTop);
        ringsEnd = top + 96.f;
        for (size_t i = 0; i < count; ++i)
        {
            const F32 cx = 48.f + F32(i) * 77.f - mo.row;
            if (cx < -40.f || cx > ScreenW + 40.f) continue;
            const bool adds = !own && i == 0;
            const LLUUID who = adds ? gAgentID : s.rings[i - (own ? 0 : 1)].owner;
            const bool bright = !adds && who != gAgentID && s.rings[i - (own ? 0 : 1)].fresh();
            halo(who, cx, top + 32.f, 32.f, bright || (own && i == 0));
            if (adds)
            {
                c.disc(cx + 19.f, top + 55.f, 13.5f, Black);
                c.disc(cx + 19.f, top + 55.f, 11.f, Accent);
                c.sign(Sign::Plus, cx + 19.f, top + 55.f, 14.f, Ink);
            }
            c.text(who == gAgentID ? std::string("Your story") : first(who), cx, top + 76.f, 11.5f, bright ? Ink : Muted, false, 1, 74.f);
            press(cx - 36.f, top - 4.f, 72.f, 92.f, [this, adds, who]
            {
                tap();
                if (adds) compose(Kind::Story);
                else openStory(who);
            });
        }
    }
    // The words of a quote on its background, as large as they fit.
    void quoteCard(const Moment& m, F32 x, F32 y, F32 w, F32 h, F32 r, const Laid& laid)
    {
        if (m.back == AeloMoments::Photo && m.picture)
        {
            sight(m, x, y, w, h, r);
            c.box(x, y, w, h, r, Black % .42f);
        }
        else ground(m.back, x, y, w, h, r);
        const F32 step = laid.px * 1.2f, tall = F32(laid.lines.size()) * step, under = m.place.empty() ? 0.f : 22.f;
        const F32 top = y + (h - tall - under) * .5f;
        lines(laid, x + w * .5f, top, step, Ink, m.face + 1, 1);
        if (under > 0.f) c.text("at " + m.place.name(), x + w * .5f, top + tall + 14.f, 13.f, Ink % .85f, false, 1, w - 30.f);
    }
    const Laid& quoteLines(const Moment& m, F32 most, F32 tall)
    {
        return lay(m.id, "\xE2\x80\x9C" + m.words + "\xE2\x80\x9D", most, m.face + 1, {21.f, 18.f, 16.f}, tall);
    }
    // A post. Returns how tall it is; nothing is drawn of one that is out of sight.
    F32 post(const Moment& m, F32 y)
    {
        const bool quote = m.kind == Kind::Quote;
        const Laid& words = quote ? quoteLines(m, 306.f, 190.f) : lay(m.id, m.words, 326.f, Plain, {15.f}, 400.f);
        const F32 said = quote || m.words.empty() ? 0.f : F32(words.lines.size()) * 20.f + 8.f;
        const F32 body = quote ? llmax(m.back == AeloMoments::Photo ? 190.f : 124.f, F32(words.lines.size()) * words.px * 1.2f + (m.place.empty() ? 40.f : 62.f))
            : m.kind == Kind::Story ? 420.f : 150.f;
        const bool going = m.place.teleport && !quote, keeping = m.place.save && !quote;
        const F32 keys = going || keeping ? 48.f : 0.f, tall = 60.f + said + body + keys + 39.f;
        if (!showing(y, tall)) return tall;

        c.box(20.f, y, 350.f, tall, 20.f, Tile);
        c.portrait(m.owner, nameOf(m.owner), 51.f, y + 31.f, 19.f);
        const std::string who = nameOf(m.owner);
        const F32 wide = llmin(c.measure(who, 15.f, true) + 1.f, quote ? 240.f : 128.f);
        c.text(who, 80.f, y + 22.f, 15.f, Ink, true, 0, wide);
        if (m.kind == Kind::Place)
        {
            c.text("is at", 84.f + wide, y + 22.f, 15.f, Muted);
            const F32 lead = 89.f + wide + c.measure("is at", 15.f);
            c.text(m.place.name(), lead, y + 22.f, 15.f, Ink, true, 0, 328.f - lead);
        }
        else if (m.kind == Kind::Landmark) c.text("recommends a place", 84.f + wide, y + 22.f, 15.f, Muted, false, 0, 244.f - wide);
        c.text(m.held ? std::string("Being checked by Aelo") : joined(age(m.created), reach(m.audience)), 80.f, y + 41.f, 12.5f, m.held ? rgb(0xf6c453) : Muted);
        c.sign(Sign::More, 346.f, y + 31.f, 24.f, Muted);
        const LLUUID owner = m.owner;
        const std::string id = m.id;
        const Moment kept = m;
        press(26.f, y + 8.f, 290.f, 46.f, [this, owner] { tap(); openPerson(owner); });
        press(326.f, y + 10.f, 40.f, 42.f, [this, id] { tap(); more(id); });

        F32 at = y + 60.f;
        if (said > 0.f)
        {
            lines(words, 32.f, at, 20.f, Ink);
            at += said;
        }
        if (quote) quoteCard(m, 32.f, at, 326.f, body, 16.f, words);
        else
        {
            sight(m, 32.f, at, 326.f, body, 16.f);
            if (!m.place.empty())
            {
                const std::string busy = crowd(m);
                const F32 room = busy.empty() ? 310.f : 300.f - chipWide(busy, 12.5f, false) - 13.f;
                chip(joined(m.place.name(), m.place.parcel.empty() ? std::string() : m.place.region), 40.f, at + body - 38.f, 30.f, 12.5f, 1, room);
                if (!busy.empty()) chip(busy, 350.f - chipWide(busy, 12.5f, false) - 13.f, at + body - 38.f, 30.f, 12.5f, 2);
            }
        }
        if (pushed != Page::Moment) press(32.f, at, 326.f, body, [this, kept] { openMoment(kept); });
        at += body;
        if (keys > 0.f)
        {
            at += 10.f;
            const F32 half = going && keeping ? 158.f : 326.f;
            if (going) key("Teleport", 32.f, at, half, 38.f, true, [this, kept] { visit(kept.place); }, 1);
            if (keeping) key(m.place.saved ? "Saved" : "Save landmark", going ? 200.f : 32.f, at, half, 38.f, false, [this, kept] { keep(kept); });
            at += 38.f;
        }
        // Likes, and what was said.
        const LLColor4 heart = m.liked ? rgb(0xf29cc4) : Muted;
        c.sign(m.liked ? Sign::HeartOn : Sign::Heart, 42.f, at + 20.f, 21.f, heart);
        c.text(llformat("%d", m.likes), 58.f, at + 20.f, 13.5f, heart);
        c.glyph(AeloIcons::Icon::Chat, 104.f, at + 20.f, 19.f, Muted);
        c.text(llformat("%d", m.replies), 119.f, at + 20.f, 13.5f, Muted);
        if (!m.mine) press(28.f, at + 2.f, 54.f, 36.f, [this, kept] { tap(); AeloMoments::like(kept); });
        if (pushed != Page::Moment) press(88.f, at + 2.f, 60.f, 36.f, [this, id] { tap(); go(Page::Moment, id); });
        return tall;
    }
    void keep(const Moment& m)
    {
        tap();
        note(m.place.saved ? "No longer saved" : "Saved to Places");
        AeloMoments::save(m);
    }
    bool matches(const Moment& m) const
    {
        if (query.empty()) return true;
        std::string all = nameOf(m.owner) + " " + m.words + " " + m.place.region + " " + m.place.parcel;
        LLStringUtil::toLower(all);
        return all.find(query) != std::string::npos;
    }
    void feedTab()
    {
        const auto& s = AeloMoments::store();
        const bool finding = mo.finding;
        const F32 top = finding ? 164.f : 112.f;
        viewTop = top;
        viewEnd = 812.f;
        std::vector<const Moment*> mine, all;
        for (const auto& one : s.posts)
            if (matches(one)) mine.push_back(&one);
        for (const auto& one : s.everyone)
            if (matches(one)) all.push_back(&one);
        {
            const LLLocalClipRect clip(c.rect(0.f, top, ScreenW, ScreenH - top));
            // Last frame's height serves: a post's own height is known only once its words are laid out.
            F32 y = scrolled(mo.feed, top, 750.f, feedTall);
            const F32 start = y;
            if (!finding)
            {
                rings(y + 6.f);
                y += 110.f;
            }
            else y += 6.f;
            for (const auto* one : mine) y += post(*one, y) + 10.f;
            if (!all.empty())
            {
                c.text("Everyone on Aelo", 20.f, y + 20.f, 19.f, Ink, true);
                y += 40.f;
                for (const auto* one : all) y += post(*one, y) + 10.f;
            }
            if (mine.empty() && all.empty())
            {
                c.text(finding ? "Nothing by that name" : "Nothing here yet", 195.f, y + 150.f, 19.f, Ink, true, 1);
                c.text(finding ? "Try a name, a place or a word." : "Post a quote, a picture or where you are.", 195.f, y + 180.f, 15.f, Muted, false, 1, 340.f);
                if (!finding) key("New moment", 115.f, y + 208.f, 160.f, 40.f, true, [this] { tap(); mo.sheet = Sheet::New; }, 2);
                y += 260.f;
            }
            feedTall = y - start + 10.f;
        }
        viewTop = 0.f;
        c.text("Moments", 20.f, 83.f, 34.f, Ink, true);
        c.glyph(finding ? AeloIcons::Icon::Close : AeloIcons::Icon::Search, 358.f, 83.f, finding ? 20.f : 24.f, Ink);
        c.hit(338.f, 63.f, 40.f, 40.f, [this]
        {
            tap();
            mo.finding = !mo.finding;
            mo.feed = 0.f;
            sought.clear();
            if (say && fieldFor == Field::Search) say->clear();
        });
        if (finding) searchBox(118.f);
        else if (!s.trouble.empty()) c.text(s.trouble, 330.f, 85.f, 12.5f, Muted, false, 2, 150.f);
        tabs();
    }

    // ------------------------------------------------ places
    void placesTab()
    {
        static const char* const names[3] = {"Friends", "Popular", "Saved"};
        c.text("Places", 20.f, 83.f, 34.f, Ink, true);
        segments(names, mo.placeTab, 118.f, [this](S32 to)
        {
            mo.placeTab = to;
            mo.places = 0.f;
            AeloMoments::places(AeloMoments::Tab(to));
        });
        const auto& s = AeloMoments::store();
        const auto& list = s.places[mo.placeTab];
        viewTop = 158.f;
        viewEnd = 812.f;
        if (list.empty())
        {
            if (!s.placesKnown[mo.placeTab]) c.text("Loading", 195.f, 400.f, 15.f, Muted, false, 1);
            else if (mo.placeTab == 2) quiet("No saved places", "Press Save on a place to keep it here.");
            else quiet("No places yet", mo.placeTab ? "Nobody shared one with everyone." : "Places your friends share show here.");
        }
        else
        {
            const LLLocalClipRect clip(c.rect(0.f, viewTop, ScreenW, ScreenH - viewTop));
            const F32 top = scrolled(mo.places, 164.f, 750.f, F32(list.size()) * 162.f);
            for (size_t i = 0; i < list.size(); ++i)
            {
                const Moment& m = list[i];
                const F32 y = top + F32(i) * 162.f;
                if (!showing(y, 152.f)) continue;
                c.box(20.f, y, 350.f, 152.f, 18.f, Tile);
                sight(m, 20.f, y, 350.f, 96.f, 18.f);
                c.box(20.f, y + 78.f, 350.f, 18.f, 0.f, Tile % 0.f, Tile);
                if (const std::string busy = crowd(m); !busy.empty()) chip(busy, 362.f - chipWide(busy, 12.f, false) - 12.5f, y + 8.f, 26.f, 12.f, 2);
                const Moment kept = m;
                const bool goes = m.place.teleport, keeps = m.place.save || m.place.saved;
                const F32 room = 326.f - (goes ? 96.f : 0.f) - (keeps ? 72.f : 0.f);
                c.text(m.place.name(), 32.f, y + 114.f, 16.f, Ink, true, 0, room);
                c.portrait(m.owner, nameOf(m.owner), 41.f, y + 136.f, 9.f);
                c.text(joined(m.place.parcel.empty() ? std::string() : m.place.region, "from " + first(m.owner)), 56.f, y + 136.f, 12.f, Muted, false, 0, room - 18.f);
                press(20.f, y, 350.f, 152.f, [this, kept] { openMoment(kept); });
                F32 right = 360.f;
                if (keeps)
                {
                    right -= 66.f;
                    key(m.place.saved ? "Saved" : "Save", right, y + 107.f, 66.f, 34.f, false, [this, kept] { keep(kept); }, 0, 13.5f);
                    right -= 6.f;
                }
                if (goes) key("Teleport", right - 88.f, y + 107.f, 88.f, 34.f, true, [this, kept] { visit(kept.place); }, 0, 13.5f);
            }
        }
        viewTop = 0.f;
        tabs();
    }

    // ------------------------------------------------ activity
    static std::string told(const AeloMoments::Event& event, const Moment* m)
    {
        const std::string what = !m ? "moment" : m->kind == Kind::Quote ? "quote" : m->kind == Kind::Story ? "story" : "place";
        if (event.what == AeloMoments::Event::What::Reply) return "Replied: " + event.words;
        return (event.what == AeloMoments::Event::What::Seen ? "Saw your " : "Liked your ") + what;
    }
    void activityTab()
    {
        c.text("Activity", 20.f, 83.f, 34.f, Ink, true);
        const auto& s = AeloMoments::store();
        viewTop = 112.f;
        viewEnd = 812.f;
        if (s.events.empty())
        {
            if (!s.eventsKnown) c.text("Loading", 195.f, 400.f, 15.f, Muted, false, 1);
            else quiet("Nothing new", "Likes and replies show here.");
        }
        else
        {
            const LLLocalClipRect clip(c.rect(0.f, viewTop, ScreenW, ScreenH - viewTop));
            const F32 top = scrolled(mo.activity, 116.f, 750.f, F32(s.events.size()) * 66.f);
            for (size_t i = 0; i < s.events.size(); ++i)
            {
                const auto& event = s.events[i];
                const F32 y = top + F32(i) * 66.f;
                if (!showing(y, 66.f)) continue;
                const Moment* m = AeloMoments::find(event.moment);
                c.portrait(event.avatar, nameOf(event.avatar), 44.f, y + 33.f, 22.f);
                c.disc(60.f, y + 48.f, 10.f, Black);
                if (event.what == AeloMoments::Event::What::Like) c.sign(Sign::HeartOn, 60.f, y + 48.f, 15.f, rgb(0xf29cc4));
                else if (event.what == AeloMoments::Event::What::Reply) c.glyph(AeloIcons::Icon::Chat, 60.f, y + 48.f, 13.f, Accent);
                else c.glyph(AeloIcons::Icon::View, 60.f, y + 48.f, 13.f, Green);
                const F32 room = m ? 212.f : 270.f;
                const std::string who = nameOf(event.avatar);
                const F32 wide = llmin(c.measure(who, 15.5f, true) + 1.f, room - 40.f);
                c.text(who, 80.f, y + 23.f, 15.5f, Ink, true, 0, wide);
                c.text(age(event.at), 88.f + wide, y + 23.f, 13.f, Faint);
                c.text(told(event, m), 80.f, y + 44.f, 14.f, Muted, false, 0, room);
                if (m) square(*m, 318.f, y + 9.f, 52.f, 48.f, 9.f, false);
                c.box(80.f, y + 65.5f, 310.f, .7f, 0.f, Line);
                if (m)
                {
                    const Moment kept = *m;
                    press(76.f, y, 314.f, 66.f, [this, kept] { openMoment(kept); });
                }
                const LLUUID id = event.avatar;
                press(0.f, y, 76.f, 66.f, [this, id] { tap(); openPerson(id); });
            }
        }
        viewTop = 0.f;
        tabs();
    }

    // ------------------------------------------------ you, and other people
    // One square of the grid.
    void square(const Moment& m, F32 x, F32 y, F32 w, F32 h, F32 r, bool labelled)
    {
        if (m.kind == Kind::Quote)
        {
            if (m.back == AeloMoments::Photo && m.picture)
            {
                sight(m, x, y, w, h, r);
                c.box(x, y, w, h, r, Black % .42f);
            }
            else ground(m.back, x, y, w, h, r);
            if (!labelled)
            {
                c.sign(Sign::Quote, x + w * .5f, y + h * .5f, 24.f, Ink);
                return;
            }
            const Laid& laid = lay("#" + m.id, "\xE2\x80\x9C" + m.words + "\xE2\x80\x9D", w - 16.f, m.face + 1, {12.5f, 11.f}, h - 14.f);
            const size_t most = size_t(llmax(1.f, (h - 14.f) / (laid.px * 1.2f))), count = llmin(laid.lines.size(), most);
            const F32 step = laid.px * 1.2f, top = y + (h - F32(count) * step) * .5f;
            for (size_t i = 0; i < count; ++i) c.text(laid.lines[i], x + w * .5f, top + step * (F32(i) + .5f), laid.px, Ink, m.face + 1, 1);
            return;
        }
        sight(m, x, y, w, h, r);
        if (labelled && m.kind != Kind::Story && !m.place.empty()) chip(m.place.name(), x + 5.f, y + h - 27.f, 22.f, 10.f, 1, w - 10.f);
        if (labelled && m.kind == Kind::Story) c.glyph(AeloIcons::Icon::Clock, x + w - 14.f, y + 14.f, 15.f, Ink);
    }
    void count(S32 value, const char* words, F32& x, F32 y)
    {
        const std::string number = llformat("%d", value);
        c.text(number, x, y, 13.f, Ink, true);
        x += c.measure(number, 13.f, true) + 4.f;
        c.text(words, x, y, 13.f, Muted);
        x += c.measure(words, 13.f) + 14.f;
    }
    void personView(const AeloMoments::Person& p, bool own, F32& offset)
    {
        viewTop = own ? 54.f : 98.f;
        viewEnd = 812.f;
        // Your places, as round pictures: pressing one narrows the grid to it.
        std::vector<const Moment*> spots, grid;
        if (own)
            for (const auto& one : p.moments)
                if (!one.place.empty() && spots.size() < 4 && std::none_of(spots.begin(), spots.end(),
                    [&one](const Moment* other) { return other->place.name() == one.place.name(); })) spots.push_back(&one);
        for (const auto& one : p.moments)
            if (!own || mo.filter.empty() || one.place.name() == mo.filter) grid.push_back(&one);
        const F32 head = own ? 0.f : 44.f, keeps = spots.empty() ? 0.f : 108.f, rows = F32((grid.size() + 2) / 3);
        {
            const LLLocalClipRect clip(c.rect(0.f, viewTop, ScreenW, ScreenH - viewTop));
            const F32 y = scrolled(offset, viewTop, own ? 750.f : 824.f, 178.f + keeps + llmax(1.f, rows) * 118.f + head * .2f) - viewTop + head;
            bool story = false;
            for (const auto& ring : AeloMoments::store().rings) story = story || (ring.owner == p.avatar && (own || ring.fresh()));
            halo(p.avatar, 61.f, y + 111.f, 41.f, story);
            const LLUUID id = p.avatar;
            press(20.f, y + 70.f, 82.f, 82.f, [this, id] { tap(); openStory(id); });
            c.text(nameOf(p.avatar), 118.f, y + 84.f, 23.f, Ink, true, 0, own ? 206.f : 252.f);
            if (own && mo.editing)
            {
                c.box(112.f, y + 98.f, 258.f, 26.f, 8.f, Tile);
                typeBox(mo.about, "A line about you", 120.f, y + 111.f, 242.f, 80, [this] { aboutDone(); });
            }
            else c.text(p.about.empty() && own ? std::string("Say a line about yourself") : p.about, 118.f, y + 111.f, 13.5f, p.about.empty() ? Faint : Muted,
                false, 0, 252.f);
            F32 x = 118.f;
            count(S32(p.moments.size()), p.moments.size() == 1 ? "moment" : "moments", x, y + 135.f);
            count(p.places, p.places == 1 ? "place" : "places", x, y + 135.f);
            if (own) count(p.friends, p.friends == 1 ? "friend" : "friends", x, y + 135.f);
            if (own)
            {
                key("New moment", 20.f, y + 176.f, 198.f, 38.f, true, [this] { tap(); mo.sheet = Sheet::New; }, 2);
                key(mo.editing ? "Done" : "Edit profile", 228.f, y + 176.f, 142.f, 38.f, false, [this]
                {
                    tap();
                    if (mo.editing) { aboutDone(); return; }
                    mo.about = AeloMoments::store().you.about;
                    mo.editing = true;
                });
            }
            else
            {
                key("Message", 20.f, y + 176.f, 170.f, 38.f, true, [this, id] { tap(); messageTo(id, nameOf(id)); });
                key("Profile", 200.f, y + 176.f, 170.f, 38.f, false, [this, id] { tap(); LLAvatarActions::showProfile(id); });
            }
            for (size_t i = 0; i < spots.size(); ++i)
            {
                const std::string name = spots[i]->place.name();
                const F32 cx = 55.f + F32(i) * 88.f;
                const bool on = mo.filter == name;
                c.disc(cx, y + 265.f, 33.f, on ? Accent : rgb(0x3a3a42));
                c.disc(cx, y + 265.f, 31.f, Black);
                if (spots[i]->kind == Kind::Quote || (!spots[i]->picture && spots[i]->kind == Kind::Story)) land(spots[i]->place, cx - 28.f, y + 237.f, 56.f, 56.f, 28.f);
                else sight(*spots[i], cx - 28.f, y + 237.f, 56.f, 56.f, 28.f);
                c.text(name, cx, y + 311.f, 11.5f, on ? Ink : Muted, on, 1, 82.f);
                press(cx - 40.f, y + 230.f, 80.f, 92.f, [this, name] { tap(); mo.filter = mo.filter == name ? std::string() : name; });
            }
            const F32 from = y + 232.f + keeps;
            for (size_t i = 0; i < grid.size(); ++i)
            {
                const F32 gx = 20.f + F32(i % 3) * 118.f, gy = from + F32(i / 3) * 118.f;
                if (!showing(gy, 114.f)) continue;
                square(*grid[i], gx, gy, 114.f, 114.f, 6.f, true);
                const Moment kept = *grid[i];
                press(gx, gy, 114.f, 114.f, [this, kept] { openMoment(kept); });
            }
            if (grid.empty()) c.text(p.known ? own ? "What you post shows here." : "Nothing you can see yet." : "Loading", 195.f, from + 60.f, 15.f, Muted, false, 1);
        }
        viewTop = 0.f;
    }
    void aboutDone()
    {
        mo.editing = false;
        const std::string words = trimmedWords(mo.about);
        if (words != AeloMoments::store().you.about) AeloMoments::about(words);
    }
    void youTab()
    {
        personView(AeloMoments::store().you, true, mo.you);
        if (mo.you < 30.f)
        {
            c.glyph(AeloIcons::Icon::Settings, 358.f, 72.f - mo.you, 24.f, Ink);
            c.hit(338.f, 52.f, 40.f, 40.f, [this] { tap(); mo.erasing = false; go(Page::Privacy); });
        }
        tabs();
    }

    // ------------------------------------------------ first time, and the app
    void welcome()
    {
        c.appIcon(Moments, 155.f, 132.f, 80.f);
        c.text("Moments", 195.f, 250.f, 30.f, Ink, true, 1);
        c.text("Stories, quotes and places, with friends.", 195.f, 282.f, 15.f, Muted, false, 1, 340.f);
        const struct { AeloIcons::Icon icon; const char* first; const char* second; } says[] = {
            {AeloIcons::Icon::People, "Friends see what you post", "Choose close friends or everyone instead"},
            {AeloIcons::Icon::Pin, "Your place stays yours", "It goes along only when you say so"},
            {AeloIcons::Icon::Clock, "Stories go after 24 hours", "Aelo keeps the rest until you remove it"}};
        for (S32 i = 0; i < 3; ++i)
        {
            const F32 y = 326.f + F32(i) * 84.f;
            c.box(20.f, y, 350.f, 74.f, 18.f, Tile);
            c.disc(56.f, y + 37.f, 20.f, Accent % .16f);
            c.glyph(says[i].icon, 56.f, y + 37.f, 22.f, Accent);
            c.text(says[i].first, 90.f, y + 27.f, 16.f, Ink, true, 0, 270.f);
            c.text(says[i].second, 90.f, y + 49.f, 13.f, Muted, false, 0, 270.f);
        }
        key(mo.joining ? "One moment" : "Start", 20.f, 610.f, 350.f, 50.f, true, [this]
        {
            if (mo.joining) return;
            tap();
            mo.joining = true;
            AeloMoments::join(later([this](const std::string& trouble)
            {
                mo.joining = false;
                if (!trouble.empty()) note(trouble);
            }));
        }, 0, 16.f);
        c.text("Your words and pictures are kept on Aelo's server.", 195.f, 684.f, 12.5f, Faint, false, 1, 350.f);
    }
    void momentsApp()
    {
        viewTop = 0.f;
        viewEnd = ScreenH;
        const auto& s = AeloMoments::store();
        if (hidesNames() || !AeloMoments::signedIn() || !s.known)
        {
            c.text("Moments", 20.f, 83.f, 34.f, Ink, true);
            if (hidesNames()) quiet("Hidden right now", "Names are restricted for the moment.");
            else if (!AeloMoments::signedIn())
            {
                quiet("Sign in to Aelo", "Moments needs your Aelo account.");
                key("Open the Shop to sign in", 80.f, 440.f, 230.f, 40.f, true, [this] { tap(); launch(Shop); });
            }
            else if (!s.trouble.empty()) quiet("Can't open Moments", s.trouble);
            else c.text("Loading", 195.f, 400.f, 15.f, Muted, false, 1);
            return;
        }
        if (!s.me.joined) { welcome(); return; }
        if (mo.tab == PlacesTab) placesTab();
        else if (mo.tab == ActivityTab) activityTab();
        else if (mo.tab == YouTab) youTab();
        else feedTab();
    }

    // ------------------------------------------------ one moment, with what was said
    void momentPage()
    {
        const Moment* m = AeloMoments::find(mo.focus);
        viewTop = 98.f;
        viewEnd = 766.f;
        if (!m)
        {
            backBar("Back");
            quiet("This moment is gone", "It was removed, or it has ended.");
            return;
        }
        const auto& s = AeloMoments::store();
        const std::string id = m->id;
        const bool mine = m->mine;
        {
            const LLLocalClipRect clip(c.rect(0.f, 98.f, ScreenW, 670.f));
            const F32 top = scrolled(mo.moment, 104.f, 766.f, momentTall);
            F32 y = top;
            y += post(*m, y) + 18.f;
            const bool ours = s.repliesFor == id;
            if (ours && s.replies.empty() && s.repliesKnown)
            {
                c.text("No replies yet", 195.f, y + 24.f, 15.f, Muted, false, 1);
                y += 50.f;
            }
            if (ours)
                for (const auto& one : s.replies)
                {
                    const Laid& laid = lay("@" + one.id, one.words, 270.f, Plain, {15.f}, 1000.f);
                    const F32 tall = 26.f + F32(laid.lines.size()) * 20.f + 12.f;
                    if (showing(y, tall))
                    {
                        const LLUUID who = one.avatar;
                        c.portrait(who, nameOf(who), 40.f, y + 18.f, 17.f);
                        const std::string name = nameOf(who);
                        const F32 wide = llmin(c.measure(name, 14.f, true) + 1.f, 200.f);
                        c.text(name, 68.f, y + 10.f, 14.f, Ink, true, 0, wide);
                        c.text(age(one.at), 76.f + wide, y + 10.f, 12.5f, Faint);
                        lines(laid, 68.f, y + 20.f, 20.f, Ink % .92f);
                        if (one.mine || mine)
                        {
                            const std::string reply = one.id;
                            c.glyph(AeloIcons::Icon::Close, 358.f, y + 11.f, 13.f, Faint);
                            press(342.f, y - 6.f, 34.f, 34.f, [this, reply] { tap(); AeloMoments::unreply(reply); });
                        }
                        press(16.f, y - 2.f, 48.f, 40.f, [this, who] { tap(); openPerson(who); });
                    }
                    y += tall;
                }
            momentTall = y - top + 8.f;
        }
        viewTop = 0.f;
        viewEnd = ScreenH;
        backBar("Back");
        c.text(m->kind == Kind::Quote ? "Quote" : m->kind == Kind::Story ? "Story" : "Place", 195.f, 68.f, 17.f, Ink, true, 1);
        c.box(12.f, 780.f, 324.f, 38.f, 19.f, Ink % .2f);
        c.box(13.f, 781.f, 322.f, 36.f, 18.f, rgb(0x0c0c10));
        typeBox(mo.reply, "Reply", 28.f, 799.f, 296.f, 200, [this] { sendReply(); });
        c.disc(360.f, 799.f, 17.f, rgb(0x868dff), rgb(0x5b5fee));
        c.glyph(AeloIcons::Icon::Upload, 360.f, 799.f, 19.f, Ink);
        c.hit(343.f, 782.f, 34.f, 34.f, [this] { tap(); sendReply(); });
    }
    // To the story being watched, or to the moment that is open.
    void sendReply()
    {
        const Moment* m = mo.watching ? watched() : AeloMoments::find(mo.focus);
        const std::string words = trimmedWords(mo.reply);
        if (!m || words.empty()) return;
        const bool story = mo.watching;
        AeloMoments::reply(*m, words, later([this, story](const std::string& trouble)
        {
            if (!trouble.empty()) note(trouble);
            else if (story) note("Sent");
        }));
        wipe(mo.reply);
    }

    // ------------------------------------------------ writing one
    void compose(Kind kind)
    {
        const bool hidden = hidesPlace() || AeloMoments::store().me.place == AeloMoments::Share::Never;
        if (kind == Kind::Place && hidden)
        {
            note(hidesPlace() ? "Your place is hidden right now" : "Privacy says never share your place");
            return;
        }
        mo.sheet = Sheet::None;
        const auto audience = mo.draft.audience;
        mo.draft = AeloMoments::Draft();
        mo.draft.kind = kind;
        mo.draft.audience = audience;
        mo.draft.savable = AeloMoments::store().me.save;
        wipe(mo.words);
        mo.withPlace = AeloMoments::store().me.place == AeloMoments::Share::Friends && !hidden;
        mo.shooting = false;
        AeloMoments::dropShot();
        if (kind == Kind::Landmark)
        {
            mo.landmarks = AeloMoments::landmarks();
            go(Page::Landmarks);
            return;
        }
        mo.draft.place = AeloMoments::here();
        go(Page::Compose);
        if (kind == Kind::Story) shoot(AeloMoments::Shape::Tall);
        else if (kind == Kind::Place) shoot(AeloMoments::Shape::Wide);
    }
    void shoot(AeloMoments::Shape shape)
    {
        if (mo.shooting) return;
        mo.shooting = true;
        AeloMoments::shoot(shape, later([this](const std::string& trouble)
        {
            mo.shooting = false;
            if (!trouble.empty()) note(trouble);
            else if (mo.draft.kind == Kind::Quote) mo.draft.back = AeloMoments::Photo;
        }));
    }
    void publish()
    {
        if (AeloMoments::posting() || mo.shooting) return;
        AeloMoments::Draft sent = mo.draft;
        sent.words = trimmedWords(mo.words);
        F32 shape = 1.f;
        const bool shot = AeloMoments::shot(shape) != nullptr;
        if (sent.kind == Kind::Quote && sent.words.empty()) { note("Write something first"); return; }
        if (sent.kind == Kind::Story && !shot) { note("Take a picture first"); return; }
        if (sent.kind == Kind::Quote && sent.back != AeloMoments::Photo) AeloMoments::dropShot();
        const bool placed = sent.kind == Kind::Place || sent.kind == Kind::Landmark;
        if (placed && sent.place.empty()) { note("That place is hidden right now"); return; }
        if (!placed && (!mo.withPlace || hidesPlace())) sent.place = AeloMoments::Place();
        const bool story = sent.kind == Kind::Story;
        AeloMoments::post(sent, later([this, story](const std::string& trouble)
        {
            if (!trouble.empty()) { note(trouble); return; }
            note(story ? "Your story is up" : "Posted");
            if (pushed != Page::Compose) return;
            mo.trail.clear();
            pushed = Page::None;
            mo.tab = FeedTab;
            mo.feed = 0.f;
        }));
    }
    void composeBar(const char* words)
    {
        c.text("Cancel", 18.f, 74.f, 16.f, Accent);
        c.hit(6.f, 54.f, 76.f, 40.f, [this] { back(); });
        c.text(words, 195.f, 74.f, 17.f, Ink, true, 1);
        const bool busy = AeloMoments::posting();
        const F32 w = busy ? 88.f : 64.f;
        const Fade fade(c, busy || mo.shooting ? .55f : 1.f);
        c.box(372.f - w, 58.f, w, 32.f, 16.f, rgb(0x868dff), rgb(0x5b5fee));
        c.text(busy ? "Posting" : "Post", 372.f - w * .5f, 74.f, 14.5f, Ink, true, 1);
        c.hit(372.f - w, 54.f, w + 12.f, 40.f, [this] { tap(); publish(); });
    }
    void audienceRow(F32 y, bool icon)
    {
        choice("Who sees it", reach(mo.draft.audience), y, icon ? AeloIcons::Icon::Profile : AeloIcons::Icon::None,
            [this] { tap(); mo.draft.audience = nextReach(mo.draft.audience); });
    }
    void placeSwitch(F32 y)
    {
        switched("Add where I am", mo.withPlace && !hidesPlace(), y, AeloIcons::Icon::Pin, [this]
        {
            tap();
            if (hidesPlace() || AeloMoments::store().me.place == AeloMoments::Share::Never)
            {
                note(hidesPlace() ? "Your place is hidden right now" : "Privacy says never share your place");
                return;
            }
            mo.withPlace = !mo.withPlace;
            mo.draft.place = AeloMoments::here();
        });
    }
    void quotePage(F64 now)
    {
        composeBar("Quote");
        // The words go straight onto the card: the field that takes them is out
        // of sight, and the card shows them, and where you are in them.
        F32 shape = 1.f;
        auto* shot = AeloMoments::shot(shape);
        const S32 behind = mo.draft.back, look = mo.draft.face + 1;
        c.shadow(20.f, 112.f, 350.f, 350.f, .8f);
        if (behind == AeloMoments::Photo && shot)
        {
            photo(shot, shape, 20.f, 112.f, 350.f, 350.f, 26.f);
            c.box(20.f, 112.f, 350.f, 350.f, 26.f, Black % .42f);
        }
        else ground(behind, 20.f, 112.f, 350.f, 350.f, 26.f);
        const bool blank = mo.words.empty();
        const std::string quoted = "\xE2\x80\x9C" + (blank ? std::string("Write something") : mo.words) + "\xE2\x80\x9D";
        F32 px = 30.f;
        std::vector<std::string> laid;
        std::vector<size_t> starts;
        for (const F32 size : {30.f, 26.f, 22.f, 19.f})
        {
            px = size;
            laid = c.wrap(quoted, px, 290.f, look, &starts);
            if (F32(laid.size()) * px * 1.17f <= 262.f) break;
        }
        const F32 step = px * 1.17f, tall = F32(laid.size()) * step, top = 280.f - tall * .5f;
        for (size_t i = 0; i < laid.size(); ++i) c.text(laid[i], 195.f, top + step * (F32(i) + .5f), px, Ink % (blank ? .55f : 1.f), look, 1);
        if (say && fieldFor == Field::Words && typed.words == &mo.words && say->hasFocus() && std::fmod(now, 1.06) < .6)
        {
            const size_t at = blank ? 1 : size_t(llmax(0, say->getCursor())) + 1;
            size_t line = 0;
            while (line + 1 < starts.size() && starts[line + 1] <= at) ++line;
            const LLWString wide = utf8str_to_wstring(laid[line]);
            const F32 before = c.measure(wstring_to_utf8str(wide.substr(0, at - llmin(at, starts[line]))), px, look);
            c.box(195.f - c.measure(laid[line], px, look) * .5f + before - 1.f, top + step * F32(line) + step * .12f, 2.f, step * .76f, 1.f, Ink);
        }
        const std::string place = mo.withPlace && !hidesPlace() ? " \xC2\xB7 at " + mo.draft.place.name() : std::string();
        c.text(me + place, 195.f, top + tall + 21.f, 14.f, Ink % .85f, false, 1, 300.f);
        c.text(llformat("%d", 200 - S32(utf8str_to_wstring(mo.words).size())), 354.f, 446.f, 11.5f, Ink % .6f, false, 2);
        if (c.live) type = Typing{&mo.words, std::string(), 60.f, 458.f, 270.f, 200, true, {}};
        c.hit(20.f, 112.f, 350.f, 350.f, [this] { if (say) { say->setFocus(true); say->setCursorToEnd(); } });

        for (S32 i = 0; i <= AeloMoments::Photo; ++i)
        {
            const F32 cx = 43.f + F32(i) * 59.f, cy = 505.f;
            const bool on = i == behind;
            if (on)
            {
                c.disc(cx, cy, 28.f, Ink);
                c.disc(cx, cy, 25.5f, Black);
            }
            else c.disc(cx, cy, 24.f, Ink % .2f);
            if (i < AeloMoments::Photo) ground(i, cx - 23.f, cy - 23.f, 46.f, 46.f, 23.f);
            else if (shot) photo(shot, shape, cx - 23.f, cy - 23.f, 46.f, 46.f, 23.f);
            else
            {
                c.disc(cx, cy, 23.f, rgb(0x2a2a31));
                c.glyph(AeloIcons::Icon::Photo, cx, cy, 21.f, Accent);
            }
            c.hit(cx - 28.f, cy - 28.f, 56.f, 56.f, [this, i, taken = shot != nullptr]
            {
                tap();
                if (i == AeloMoments::Photo && !taken) shoot(AeloMoments::Shape::Square);
                else mo.draft.back = i;
            });
        }
        const char* const looks[] = {"Bold", "Serif", "Light", "Script"};
        F32 x = 20.f;
        for (S32 i = 0; i < 4; ++i)
        {
            const F32 w = c.measure(looks[i], 14.f, i + 1) + 26.f;
            c.box(x, 544.f, w, 34.f, 17.f, mo.draft.face == i ? rgb(0x47474f) : Tile);
            c.text(looks[i], x + w * .5f, 561.f, 14.f, Ink, i + 1, 1);
            c.hit(x, 540.f, w, 42.f, [this, i] { tap(); mo.draft.face = i; });
            x += w + 8.f;
        }
        group(598.f, 3);
        placeSwitch(598.f);
        choice(shot ? "Take the picture again" : "Put a picture behind it", mo.shooting ? "Taking" : "", 650.f, AeloIcons::Icon::Photo,
            [this] { tap(); shoot(AeloMoments::Shape::Square); });
        audienceRow(702.f, true);
    }
    void caption(F32 y, const char* label)
    {
        c.box(20.f, y, 350.f, 48.f, 16.f, Tile);
        typeBox(mo.words, label, 36.f, y + 24.f, 318.f, 200, [this] { publish(); });
    }
    void storyPage()
    {
        composeBar("Story");
        F32 shape = .46f;
        auto* shot = AeloMoments::shot(shape);
        c.shadow(84.f, 112.f, 222.f, 480.f, .8f);
        c.box(84.f, 112.f, 222.f, 480.f, 26.f, rgb(0x24242b));
        if (shot) photo(shot, shape, 84.f, 112.f, 222.f, 480.f, 26.f);
        else c.text(mo.shooting ? "Taking the picture" : "No picture yet", 195.f, 352.f, 14.f, Muted, false, 1);
        const std::string again = shot ? "Retake" : "Take a picture";
        chip(again, 195.f - chipWide(again, 13.f, false) * .5f, 548.f, 32.f, 13.f, 0);
        c.hit(84.f, 500.f, 222.f, 92.f, [this] { tap(); shoot(AeloMoments::Shape::Tall); });
        caption(606.f, "Say something about it");
        group(666.f, 2);
        placeSwitch(666.f);
        audienceRow(718.f, true);
        c.text("It fades after 24 hours.", 195.f, 786.f, 12.5f, Muted, false, 1);
    }
    void placePage()
    {
        const bool saved = mo.draft.kind == Kind::Landmark;
        composeBar(saved ? "Landmark" : "Where I am");
        const auto& place = mo.draft.place;
        if (place.empty() || (!saved && hidesPlace())) { quiet("Your place is hidden", "It is never shared while it is restricted."); return; }
        land(place, 20.f, 112.f, 350.f, 176.f, 22.f);
        // The map picture is one region across, and the box shows its middle band.
        const F32 dx = 20.f + unit(F32(place.x) / 256.f) * 350.f;
        const F32 dy = llclamp(200.f - (F32(place.y) / 256.f - .5f) * 350.f, 126.f, 274.f);
        c.disc(dx, dy, 19.f, Accent % .28f);
        c.disc(dx, dy, 12.f, Ink);
        c.disc(dx, dy, 9.f, Accent);
        chip(llformat("%d, %d, %d", place.x, place.y, place.z), 30.f, 248.f, 30.f, 12.5f, 0);
        c.text(place.name(), 22.f, 319.f, 24.f, Ink, true, 0, 346.f);
        const std::string at = place.parcel.empty() ? std::string("Second Life") : place.region;
        c.text(at, 22.f, 346.f, 14.f, Muted, false, 0, 200.f);
        if (!saved && place.people > 0)
        {
            const F32 dot = 34.f + llmin(200.f, c.measure(at, 14.f));
            c.disc(dot, 346.f, 3.5f, Green);
            c.text(llformat("%d %s here", place.people, place.people == 1 ? "person" : "people"), dot + 11.f, 346.f, 14.f, Muted);
        }
        if (saved)
        {
            caption(372.f, "Say something about it");
            group(440.f, 2);
            switched("Friends can save it", mo.draft.savable, 440.f, AeloIcons::Icon::None, [this] { tap(); mo.draft.savable = !mo.draft.savable; });
            audienceRow(492.f, false);
            return;
        }
        F32 shape = 1.f;
        auto* shot = AeloMoments::shot(shape);
        c.box(20.f, 372.f, 350.f, 76.f, 16.f, Tile);
        c.box(30.f, 382.f, 56.f, 56.f, 12.f, rgb(0x2a2a31));
        if (shot) photo(shot, shape, 30.f, 382.f, 56.f, 56.f, 12.f);
        else c.glyph(AeloIcons::Icon::Photo, 58.f, 410.f, 24.f, Accent);
        c.text(mo.shooting ? "Taking a picture" : shot ? "Picture added" : "No picture", 98.f, 401.f, 15.f, Ink, true);
        c.text(shot ? "Taken from your view just now" : "The map shows instead", 98.f, 421.f, 13.f, Muted, false, 0, 200.f);
        c.text(shot ? "Retake" : "Add", 354.f, 398.f, 14.f, Accent, true, 2);
        c.hit(290.f, 372.f, 80.f, shot ? 38.f : 76.f, [this] { tap(); shoot(AeloMoments::Shape::Wide); });
        if (shot)
        {
            c.text("Remove", 354.f, 424.f, 14.f, Muted, false, 2);
            c.hit(290.f, 410.f, 80.f, 38.f, [this] { tap(); AeloMoments::dropShot(); });
        }
        caption(460.f, "Say something about it");
        heading("SHOW FOR", 535.f);
        const char* const stays[] = {"1 hour", "Until I leave", "24 hours"};
        F32 x = 20.f;
        for (S32 i = 0; i < 3; ++i)
        {
            const F32 w = c.measure(stays[i], 14.f, true) + 26.f;
            const bool on = S32(mo.draft.stay) == i;
            if (on) c.box(x, 550.f, w, 36.f, 18.f, rgb(0x868dff), rgb(0x5b5fee));
            else c.box(x, 550.f, w, 36.f, 18.f, Tile);
            c.text(stays[i], x + w * .5f, 568.f, 14.f, Ink, true, 1);
            c.hit(x, 546.f, w, 44.f, [this, i] { tap(); mo.draft.stay = AeloMoments::Stay(i); });
            x += w + 8.f;
        }
        group(604.f, 3);
        switched("Friends can teleport to me", mo.draft.teleport, 604.f, AeloIcons::Icon::None, [this] { tap(); mo.draft.teleport = !mo.draft.teleport; });
        switched("Attach a landmark", mo.draft.teleport && mo.draft.savable, 656.f, AeloIcons::Icon::None, [this]
        {
            tap();
            if (!mo.draft.teleport) mo.draft.teleport = mo.draft.savable = true;
            else mo.draft.savable = !mo.draft.savable;
        });
        audienceRow(708.f, false);
        c.text("Your place is never shared while it is hidden or restricted.", 195.f, 780.f, 12.5f, Muted, false, 1, 350.f);
    }
    void composePage(F64 now)
    {
        // Where you are stays true while you write.
        if ((mo.draft.kind == Kind::Place || mo.withPlace) && mo.draft.kind != Kind::Landmark && now >= mo.nextHere)
        {
            mo.nextHere = now + 1.;
            mo.draft.place = AeloMoments::here();
        }
        if (mo.draft.kind == Kind::Quote) quotePage(now);
        else if (mo.draft.kind == Kind::Story) storyPage();
        else placePage();
    }
    void landmarksPage()
    {
        backBar("Back");
        c.text("Landmark", 195.f, 68.f, 17.f, Ink, true, 1);
        searchBox(104.f);
        std::vector<const AeloMoments::Landmark*> list;
        for (const auto& one : mo.landmarks)
            if (query.empty() || one.find.find(query) != std::string::npos) list.push_back(&one);
        if (list.empty())
        {
            quiet(query.empty() ? "No landmarks yet" : "No landmark by that name", query.empty() ? "Landmarks in your inventory show here." : "Try fewer letters.");
            return;
        }
        viewTop = 150.f;
        viewEnd = 824.f;
        const LLLocalClipRect clip(c.rect(0.f, 150.f, ScreenW, 674.f));
        const F32 top = scrolled(mo.list, 150.f, 824.f, F32(list.size()) * 56.f);
        for (size_t i = 0; i < list.size(); ++i)
        {
            const F32 y = top + F32(i) * 56.f;
            if (!showing(y, 56.f)) continue;
            const LLUUID item = list[i]->item;
            c.box(20.f, y + 9.f, 38.f, 38.f, 11.f, rgb(0xf6c453), rgb(0xf08a3c));
            c.glyph(AeloIcons::Icon::Pin, 39.f, y + 28.f, 21.f, Ink);
            c.text(list[i]->name, 72.f, y + 28.f, 15.5f, Ink, false, 0, mo.opening == item ? 210.f : 276.f);
            if (mo.opening == item) c.text("Opening", 366.f, y + 28.f, 13.f, Muted, false, 2);
            else c.glyph(AeloIcons::Icon::Forward, 366.f, y + 28.f, 14.f, Faint);
            c.box(72.f, y + 55.5f, 318.f, .7f, 0.f, Line);
            press(0.f, y, ScreenW, 56.f, [this, item]
            {
                tap();
                mo.opening = item;
                AeloMoments::open(item, [this, item, handle = self->getHandle()](const AeloMoments::Place& place, const std::string& trouble)
                {
                    if (!handle.get() || mo.opening != item || pushed != Page::Landmarks) return;
                    mo.opening.setNull();
                    if (!trouble.empty()) { note(trouble); return; }
                    mo.draft.place = place;
                    go(Page::Compose);
                });
            });
        }
        viewTop = 0.f;
        viewEnd = ScreenH;
    }

    // ------------------------------------------------ who sees what
    void privacyPage()
    {
        backBar("You");
        c.text("Privacy", 195.f, 68.f, 17.f, Ink, true, 1);
        const auto& s = AeloMoments::store().me;
        heading("WHO SEES MY MOMENTS", 119.f);
        group(134.f, 3);
        const struct { const char* label; AeloMoments::Audience is; } sees[] = {{"Friends", AeloMoments::Audience::Friends},
            {"Close friends only", AeloMoments::Audience::Close}, {"Everyone on Aelo", AeloMoments::Audience::Everyone}};
        for (S32 i = 0; i < 3; ++i)
        {
            const F32 y = 134.f + F32(i) * 52.f;
            const auto is = sees[i].is;
            c.text(sees[i].label, 36.f, y + 26.f, 16.f, Ink);
            if (s.audience == is) c.sign(Sign::Tick, 344.f, y + 26.f, 22.f, Accent);
            c.hit(20.f, y, 350.f, 52.f, [this, is] { tap(); AeloMoments::choose(is); mo.draft.audience = is; });
        }
        c.text("Choose", 318.f, 212.f, 14.f, Accent, false, 2);
        c.hit(254.f, 187.f, 74.f, 50.f, [this] { tap(); AeloMoments::friends(); go(Page::Close); });
        heading("WHERE I AM", 319.f);
        group(334.f, 3);
        const char* const shares[] = {"Ask me each time", "Always, for friends", "Never"};
        for (S32 i = 0; i < 3; ++i)
        {
            const F32 y = 334.f + F32(i) * 52.f;
            c.text(shares[i], 36.f, y + 26.f, 16.f, Ink);
            if (S32(s.place) == i) c.sign(Sign::Tick, 344.f, y + 26.f, 22.f, Accent);
            c.hit(20.f, y, 350.f, 52.f, [this, i] { tap(); AeloMoments::choose(AeloMoments::Share(i)); });
        }
        heading("ALSO", 519.f);
        group(534.f, 3);
        switched("Friends can save my landmarks", s.save, 534.f, AeloIcons::Icon::None, [this, on = s.save] { tap(); AeloMoments::choose("save", !on); });
        switched("Replies go to Messages", s.messages, 586.f, AeloIcons::Icon::None, [this, on = s.messages] { tap(); AeloMoments::choose("messages", !on); });
        switched("Show when I viewed a story", s.seen, 638.f, AeloIcons::Icon::None, [this, on = s.seen] { tap(); AeloMoments::choose("seen", !on); });
        c.text("People you blocked never see your moments, and you", 195.f, 710.f, 12.5f, Muted, false, 1, 350.f);
        c.text("never see theirs. A post you remove is gone for everyone.", 195.f, 727.f, 12.5f, Muted, false, 1, 350.f);
        group(748.f, 1);
        c.text(mo.erasing ? "Press again to delete everything" : "Delete all my moments", 195.f, 774.f, 16.f, Red, mo.erasing, 1);
        c.hit(20.f, 748.f, 350.f, 52.f, [this]
        {
            tap();
            if (!mo.erasing) { mo.erasing = true; return; }
            mo.erasing = false;
            AeloMoments::erase(later([this](const std::string& trouble)
            {
                if (!trouble.empty()) { note(trouble); return; }
                mo.trail.clear();
                pushed = Page::None;
                mo.tab = FeedTab;
                note("Everything was deleted");
            }));
        });
    }
    void closePage()
    {
        backBar("Privacy");
        c.text("Close friends", 195.f, 68.f, 17.f, Ink, true, 1);
        searchBox(104.f);
        const auto& s = AeloMoments::store();
        std::vector<std::pair<std::string, AeloMoments::Friend>> list;
        for (const auto& one : s.friends)
        {
            const Friend* known = findFriend(one.avatar);
            if (known && wanted(*known)) list.push_back({known->name, one});
        }
        std::sort(list.begin(), list.end(), [](const auto& a, const auto& b) { return LLStringUtil::compareInsensitive(a.first, b.first) < 0; });
        if (list.empty())
        {
            if (!s.friendsKnown) c.text("Loading", 195.f, 400.f, 15.f, Muted, false, 1);
            else if (!query.empty()) quiet("Nobody by that name", "Try fewer letters.");
            else quiet("No friends on Aelo yet", "Friends who use Aelo show here.");
            return;
        }
        viewTop = 150.f;
        viewEnd = 824.f;
        const LLLocalClipRect clip(c.rect(0.f, 150.f, ScreenW, 674.f));
        const F32 top = scrolled(mo.list, 150.f, 824.f, F32(list.size()) * 58.f);
        for (size_t i = 0; i < list.size(); ++i)
        {
            const F32 y = top + F32(i) * 58.f;
            if (!showing(y, 58.f)) continue;
            const auto one = list[i].second;
            c.portrait(one.avatar, list[i].first, 42.f, y + 29.f, 20.f);
            c.text(list[i].first, 76.f, y + 29.f, 16.f, Ink, false, 0, 250.f);
            c.disc(354.f, y + 29.f, 13.f, one.close ? Accent : rgb(0x47474f));
            if (one.close) c.sign(Sign::Tick, 354.f, y + 29.f, 17.f, Ink);
            else c.disc(354.f, y + 29.f, 11.f, Black);
            c.box(76.f, y + 57.5f, 314.f, .7f, 0.f, Line);
            press(0.f, y, ScreenW, 58.f, [this, one] { tap(); AeloMoments::closeFriend(one.avatar, !one.close); });
        }
        viewTop = 0.f;
        viewEnd = ScreenH;
    }
    void momentsPage(F64 now)
    {
        viewTop = 0.f;
        viewEnd = ScreenH;
        if (hidesNames())
        {
            backBar("Back");
            quiet("Hidden right now", "Names are restricted for the moment.");
        }
        else if (page == Page::Compose) composePage(now);
        else if (page == Page::Landmarks) landmarksPage();
        else if (page == Page::Moment) momentPage();
        else if (page == Page::Person)
        {
            const auto& other = AeloMoments::store().other;
            if (other.avatar == mo.person) personView(other, false, mo.other);
            backBar("Back");
        }
        else if (page == Page::Privacy) privacyPage();
        else closePage();
        viewTop = 0.f;
        viewEnd = ScreenH;
    }

    // ------------------------------------------------ over the pages
    bool covered() const { return shown == Moments && (mo.watching || mo.sheet != Sheet::None); }
    Moment* watched()
    {
        return mo.ring < mo.reel.size() && mo.at < mo.reel[mo.ring].moments.size() ? &mo.reel[mo.ring].moments[mo.at] : nullptr;
    }
    void storyView()
    {
        const F32 show = ease(mo.story.value);
        if (show <= .01f) return;
        Moment* m = watched();
        if (!m) { mo.watching = false; return; }
        const Fade fade(c, show);
        const Shift rise(c, 0.f, (1.f - show) * 60.f);
        c.live = mo.watching && show > .9f && mo.sheet == Sheet::None;
        F32 shape = 1.f;
        auto* texture = AeloMoments::picture(m->id, shape);
        c.box(0.f, -60.f, ScreenW, ScreenH + 60.f, 0.f, Black);
        if (texture) photo(texture, shape, 0.f, 0.f, ScreenW, ScreenH, Corner);
        else c.text("Loading", 195.f, 422.f, 15.f, Muted, false, 1);
        c.box(0.f, 0.f, ScreenW, 186.f, 0.f, Black % .6f, Black % 0.f);
        c.box(0.f, 472.f, ScreenW, 372.f, 0.f, Black % 0.f, Black % .84f);

        // It plays on once its picture is here, and waits while you hold it, write or choose.
        const auto& all = mo.reel[mo.ring].moments;
        if (texture && mo.watching && show > .9f)
        {
            if (!m->seen && !m->mine)
            {
                AeloMoments::seen(*m);
                m->seen = true;
            }
            if (!down && mo.sheet == Sheet::None && mo.reply.empty()) mo.played += AeloMotion::frameSeconds() / 6.f;
        }
        const F32 w = (362.f - 5.f * F32(all.size() - 1)) / F32(all.size());
        for (size_t i = 0; i < all.size(); ++i)
        {
            const F32 x = 14.f + F32(i) * (w + 5.f), done = i < mo.at ? 1.f : i == mo.at ? unit(mo.played) : 0.f;
            c.box(x, 56.f, w, 3.f, 1.5f, Ink % .35f);
            if (done > 0.f) c.box(x, 56.f, w * done, 3.f, 1.5f, Ink);
        }
        // What the server last said of it: the copy being watched keeps its place in the row.
        const Moment* known = AeloMoments::find(m->id);
        const Moment kept = known ? *known : *m;
        const LLUUID owner = kept.owner;
        const std::string name = nameOf(owner), id = kept.id;
        c.hit(0.f, 118.f, 130.f, 540.f, [this] { turnStory(false); });
        c.hit(130.f, 118.f, 260.f, 540.f, [this] { turnStory(true); });
        c.portrait(owner, name, 34.f, 90.f, 18.f);
        const F32 wide = llmin(c.measure(name, 15.f, true) + 1.f, 190.f);
        c.text(name, 62.f, 90.f, 15.f, Ink, true, 0, wide);
        c.text(age(kept.created), 72.f + wide, 90.f, 13.f, Ink % .7f);
        c.hit(12.f, 68.f, 270.f, 44.f, [this, owner] { tap(); mo.watching = false; openPerson(owner); });
        c.sign(Sign::More, 318.f, 90.f, 26.f, Ink);
        c.hit(298.f, 70.f, 40.f, 40.f, [this, id] { tap(); more(id); });
        c.glyph(AeloIcons::Icon::Close, 360.f, 90.f, 22.f, Ink);
        c.hit(340.f, 70.f, 40.f, 40.f, [this] { tap(); mo.watching = false; });

        const bool where = !kept.place.empty();
        if (!kept.words.empty())
        {
            const Laid& laid = lay("*" + id, kept.words, 350.f, Bold, {19.f, 17.f}, 150.f);
            lines(laid, 20.f, (where ? 694.f : 756.f) - F32(laid.lines.size()) * 24.f, 24.f, Ink, Bold, 0, true);
        }
        if (where)
        {
            c.box(16.f, 708.f, 358.f, 48.f, 24.f, rgb(0x2a2a32, .86f), rgb(0x16161c, .86f));
            c.glyph(AeloIcons::Icon::Pin, 40.f, 732.f, 20.f, Accent);
            const std::string busy = crowd(kept);
            const F32 room = kept.place.teleport ? 188.f : 300.f;
            c.text(kept.place.name(), 59.f, 724.f, 14.5f, Ink, true, 0, room);
            c.text(joined(kept.place.parcel.empty() ? std::string("Second Life") : kept.place.region, busy), 59.f, 741.f, 12.f, Muted, false, 0, room);
            if (kept.place.teleport) key("Teleport", 266.f, 714.f, 102.f, 36.f, true, [this, kept] { mo.watching = false; visit(kept.place); });
        }
        if (kept.mine)
        {
            c.sign(Sign::HeartOn, 34.f, 793.f, 22.f, rgb(0xf29cc4));
            c.text(llformat("%d", kept.likes), 50.f, 793.f, 15.f, Ink);
            c.glyph(AeloIcons::Icon::Chat, 100.f, 793.f, 20.f, Ink);
            c.text(llformat("%d", kept.replies), 116.f, 793.f, 15.f, Ink);
            c.text(reach(kept.audience), 372.f, 793.f, 13.5f, Muted, false, 2);
            c.hit(84.f, 772.f, 70.f, 42.f, [this, id] { tap(); mo.watching = false; go(Page::Moment, id); });
        }
        else
        {
            c.box(16.f, 772.f, 306.f, 42.f, 21.f, Ink % .5f);
            c.box(17.2f, 773.2f, 303.6f, 39.6f, 19.8f, rgb(0x17171d));
            typeBox(mo.reply, "Reply to " + first(owner), 33.f, 793.f, 238.f, 200, [this] { sendReply(); });
            if (!mo.reply.empty())
            {
                c.disc(300.f, 793.f, 16.f, rgb(0x868dff), rgb(0x5b5fee));
                c.glyph(AeloIcons::Icon::Upload, 300.f, 793.f, 18.f, Ink);
                c.hit(280.f, 773.f, 40.f, 40.f, [this] { tap(); sendReply(); });
            }
            c.sign(kept.liked ? Sign::HeartOn : Sign::Heart, 350.f, 793.f, 30.f, kept.liked ? rgb(0xf29cc4) : Ink);
            c.hit(330.f, 772.f, 42.f, 42.f, [this, kept] { tap(); AeloMoments::like(kept); });
        }
        if (mo.played >= 1.f) turnStory(true);
    }
    // A row of a sheet.
    void offer(const char* words, F32 y, const LLColor4& color, std::function<void()> run)
    {
        c.text(words, 195.f, y + 27.f, 17.f, color, false, 1);
        c.hit(20.f, y, 350.f, 54.f, std::move(run));
    }
    void sheets()
    {
        const F32 up = ease(mo.up.value);
        if (up <= .01f || mo.shown == Sheet::None) return;
        const Moment* subject = AeloMoments::find(mo.sheetFor);
        const bool mine = subject && subject->mine;
        const F32 tall = mo.shown == Sheet::New ? 520.f : mo.shown == Sheet::Report ? 330.f : mine ? 140.f : 248.f;
        c.live = mo.sheet != Sheet::None && up > .9f;
        {
            const Fade fade(c, up);
            c.box(0.f, 0.f, ScreenW, ScreenH, Corner, Black % .62f);
        }
        c.hit(0.f, 0.f, ScreenW, ScreenH, [this] { mo.sheet = Sheet::None; });
        const Shift rise(c, 0.f, ScreenH - tall * up);
        c.box(0.f, 0.f, ScreenW, tall + 60.f, 34.f, rgb(0x17171c));
        c.box(175.f, 10.f, 40.f, 5.f, 2.5f, rgb(0x4a4a54));
        c.hit(0.f, 0.f, ScreenW, tall, [] {});
        const std::string id = mo.sheetFor;
        if (mo.shown == Sheet::New)
        {
            c.text("New moment", 22.f, 46.f, 21.f, Ink, true);
            const struct { AeloIcons::Icon icon; const char* name; const char* first; const char* second; U32 upper, lower; Kind kind; } kinds[] = {
                {AeloIcons::Icon::Photo, "Story", "A picture from your", "view, for 24 hours", 0x868dff, 0xf29cc4, Kind::Story},
                {AeloIcons::Icon::None, "Quote", "Words on a card", "you style", 0xff9a62, 0xf2578f, Kind::Quote},
                {AeloIcons::Icon::Pin, "Where I am", "Your place, with a", "teleport", 0x34d27b, 0x2aa7c9, Kind::Place},
                {AeloIcons::Icon::Map, "Landmark", "A place from your", "inventory", 0xf6c453, 0xf08a3c, Kind::Landmark}};
            for (S32 i = 0; i < 4; ++i)
            {
                const auto& one = kinds[i];
                const F32 x = 20.f + F32(i % 2) * 181.f, y = 76.f + F32(i / 2) * 144.f;
                const Fade dim(c, one.kind == Kind::Place && hidesPlace() ? .45f : 1.f);
                c.box(x, y, 169.f, 132.f, 20.f, rgb(0x24242b));
                c.box(x + 14.f, y + 14.f, 44.f, 44.f, 14.f, rgb(one.upper), rgb(one.lower));
                if (one.icon == AeloIcons::Icon::None) c.sign(Sign::Quote, x + 36.f, y + 36.f, 28.f, Ink);
                else c.glyph(one.icon, x + 36.f, y + 36.f, 25.f, Ink);
                c.text(one.name, x + 14.f, y + 78.f, 16.5f, Ink, true);
                c.text(one.first, x + 14.f, y + 98.f, 12.5f, Muted, false, 0, 145.f);
                c.text(one.second, x + 14.f, y + 114.f, 12.5f, Muted, false, 0, 145.f);
                const Kind kind = one.kind;
                c.hit(x, y, 169.f, 132.f, [this, kind] { tap(); compose(kind); });
            }
            group(368.f, 1);
            audienceRow(368.f, false);
            c.text("Stories fade after 24 hours. Posts stay until removed.", 195.f, 444.f, 12.5f, Muted, false, 1, 352.f);
        }
        else if (mo.shown == Sheet::More)
        {
            if (mine)
            {
                group(38.f, 1);
                offer("Remove it for everyone", 37.f, Red, [this, id]
                {
                    tap();
                    mo.sheet = Sheet::None;
                    AeloMoments::remove(id, later([this, id](const std::string& trouble)
                    {
                        note(trouble.empty() ? std::string("Removed") : trouble);
                        if (!trouble.empty()) return;
                        if (const Moment* m = watched(); m && m->id == id) mo.watching = false;
                        if (pushed == Page::Moment && mo.focus == id) momentsBack();
                    }));
                });
                return;
            }
            const LLUUID owner = subject ? subject->owner : LLUUID::null;
            group(38.f, 3);
            offer("View profile", 37.f, Ink, [this, owner] { tap(); mo.sheet = Sheet::None; if (owner.notNull()) LLAvatarActions::showProfile(owner); });
            offer("Send a message", 89.f, Ink, [this, owner]
            {
                tap();
                mo.sheet = Sheet::None;
                mo.watching = false;
                if (owner.notNull()) messageTo(owner, nameOf(owner));
            });
            offer("Report", 141.f, Red, [this] { mo.sheet = Sheet::Report; tap(); });
        }
        else
        {
            c.text("What is wrong with it?", 195.f, 44.f, 18.f, Ink, true, 1);
            group(72.f, 4);
            const struct { const char* words; const char* reason; } reasons[] = {{"It feels unsafe or cruel", "unsafe"}, {"It belongs in an adult place", "adult"},
                {"It is spam or a scam", "spam"}, {"Something else", "other"}};
            for (S32 i = 0; i < 4; ++i)
            {
                const char* reason = reasons[i].reason;
                offer(reasons[i].words, 71.f + F32(i) * 52.f, Ink, [this, id, reason]
                {
                    tap();
                    mo.sheet = Sheet::None;
                    AeloMoments::report(id, reason, later([this, id](const std::string& trouble)
                    {
                        note(trouble.empty() ? std::string("Thank you. Aelo will look at it") : trouble);
                        if (!trouble.empty()) return;
                        if (const Moment* m = watched(); m && m->id == id) mo.watching = false;
                        if (pushed == Page::Moment && mo.focus == id) momentsBack();
                    }));
                });
            }
        }
    }
    void momentsOver()
    {
        AeloMotion::step(mo.story, mo.watching ? 1.f : 0.f, AeloMotion::Feel{280.f, 32.f});
        if (mo.sheet != Sheet::None) mo.shown = mo.sheet;
        AeloMotion::step(mo.up, mo.sheet != Sheet::None ? 1.f : 0.f, AeloMotion::Feel{300.f, 32.f});
        if (mo.sheet == Sheet::None && mo.up.value < .01f) mo.shown = Sheet::None;
        viewTop = 0.f;
        viewEnd = ScreenH;
        storyView();
        sheets();
    }
