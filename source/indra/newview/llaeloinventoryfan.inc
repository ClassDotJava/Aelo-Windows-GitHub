/** What floats above the windows while you drag from the inventory: folders
 * that fan out beside each other, as deep as you need, and the card you carry.
 * SPDX-License-Identifier: LGPL-2.1-only
 *
 * Rest on a folder and a panel slides out with what is inside. Rest on one of
 * its folders and the next one follows. Let go anywhere in a panel to drop it
 * there. Every drop still goes through the folder's own rules (offer()).
 * Included by llaeloinventoryflow.cpp. One of these serves every window. */
class LLFloaterAeloInventoryFlow::Fan final : public LLView
{
public:
    // Made when first needed; the screen owns it from then on.
    static Fan* get(bool make = true)
    {
        static LLHandle<LLView> made;
        if (auto* view = made.get()) return static_cast<Fan*>(view);
        auto* screen = make && gViewerWindow ? gViewerWindow->getRootView() : nullptr;
        if (!screen) return nullptr;
        LLView::Params p;
        p.name = "aelo_inventory_fan";
        p.rect = screen->getLocalRect();
        p.mouse_opaque = false;
        p.visible = false;
        auto* fan = new Fan(p);
        fan->setFollowsAll();
        screen->addChild(fan);
        made = fan->getHandle();
        return fan;
    }

    // Something from this window is being dragged.
    void carry(LLFloaterAeloInventoryFlow* window, const uuid_vec_t& ids)
    {
        wake(window);
        mPanels.clear();
        mIds = ids;
        mName = window->naming(ids);
        mPicture = LLUUID::null;
        mKind = AeloItemIcons::Picture::Folder;
        if (const auto* object = gInventory.getObject(ids.front())) mPicture = object->getThumbnailUUID();
        if (const auto* item = gInventory.getItem(ids.front())) mKind = AeloItemDraw::pictureOf(item);
        S32 x = 0, y = 0;
        LLUI::getInstance()->getMousePositionLocal(this, &x, &y);
        mCard.start(F32(x), F32(y));
        mSize.snap(AeloMotion::reduced() ? 1.f : 0.f);
        mCarrying = true;
        mLanded = false;
    }
    static bool carrying(const LLUUID& id)
    {
        const auto* fan = get(false);
        return fan && fan->mCarrying && std::find(fan->mIds.begin(), fan->mIds.end(), id) != fan->mIds.end();
    }
    static bool carryingFrom(const LLFloaterAeloInventoryFlow* window)
    {
        const auto* fan = get(false);
        return fan && fan->mCarrying && fan->mOwner.get() == window;
    }
    // The folder in this window that has a panel open beside it.
    static bool opened(const LLFloaterAeloInventoryFlow* window, const LLUUID& id)
    {
        const auto* fan = get(false);
        return fan && !fan->mPanels.empty() && fan->mPanels.front().folder == id && fan->mOwner.get() == window;
    }

    // Called by a window while something is held over it. `from` is where the
    // folder is in that window; no folder means the pointer is somewhere else.
    static void over(LLFloaterAeloInventoryFlow* window, const LLUUID& folder = {}, const LLRect& from = {}, bool tree = false)
    {
        static LLCachedControl<bool> wanted(gSavedSettings, "AeloInventoryFan", true);
        auto* fan = get(folder.notNull() && wanted());
        if (!fan || (folder.isNull() && !fan->getVisible())) return;
        if (folder.notNull()) fan->wake(window);
        Over now;
        if (folder.notNull() && wanted())
        {
            now.folder = folder;
            now.tree = tree;
            window->localRectToScreen(from, &now.from);
            fan->screenRectToLocal(now.from, &now.from);
        }
        fan->mOver = now;
        fan->mOverAge = 0;
    }

    bool handleDragAndDrop(S32 x, S32 y, MASK mask, bool drop, EDragAndDropType type, void* cargo, EAcceptance* accept, std::string& tip) override
    {
        *accept = ACCEPT_NO;
        auto* window = mOwner.get();
        const S32 level = panelAt(x, y);
        if (!window || level < 0) return false;
        auto& panel = mPanels[size_t(level)];
        const S32 index = leafAt(panel, x, y);
        const bool inside = index >= 0 && panel.leaves[size_t(index)].folder;
        const LLUUID folder = inside ? panel.leaves[size_t(index)].id : panel.folder;
        mOver = Over();
        mOver.level = level;
        mOverAge = 0;
        if (inside)
        {
            mOver.folder = folder;
            mOver.from = leafBox(panel, index);
            mOver.from.mLeft = panel.box.mLeft;
            mOver.from.mRight = panel.box.mRight - 2;
        }
        const LLUUID id = drop && type != DAD_PERSON ? static_cast<LLInventoryObject*>(cargo)->getUUID() : LLUUID::null;
        if (window->offer(folder, mask, drop, type, cargo, accept, tip) && drop)
        {
            // It lights up where it landed for a moment.
            if (inside) panel.fresh.insert(folder);
            else if (const auto* object = gInventory.getObject(id); object && object->getParentUUID() == folder) panel.fresh.insert(id);
            panel.readAt = 0.;
            panel.target = 0.f;
            mLanded = true;
        }
        return true;
    }

    void draw() override
    {
        auto* window = mOwner.get();
        if (!window || window->isMinimized() || !window->isInVisibleChain()) { mPanels.clear(); mLeaving.clear(); mCarrying = false; setVisible(false); return; }
        const F64 now = LLFrameTimer::getElapsedSeconds();
        const F32 dt = llclamp(F32(now - mLast), .001f, .05f);
        mLast = now;
        S32 x = 0, y = 0;
        LLUI::getInstance()->getMousePositionLocal(this, &x, &y);
        const bool dragging = LLToolDragAndDrop::getInstance()->hasMouseCapture();
        if (dragging) follow(*window, x, y, now, dt);
        else if (mDragging) finish(now);
        mDragging = dragging;
        for (size_t i = 0; i < mPanels.size(); ++i)
            if (mPanels[i].closeAt > 0. && now > mPanels[i].closeAt) { closeFrom(i); break; }

        const AeloInventoryFan::Look look = window->look();
        const F32 time = Isoline::phase(true);
        for (auto it = mLeaving.begin(); it != mLeaving.end();)
        {
            AeloMotion::step(it->shown, 0.f, AeloMotion::snappy);
            if (it->shown.value < .02f) { it = mLeaving.erase(it); continue; }
            drawPanel(look, *it++, -1, now, time);
        }
        for (size_t i = 0; i < mPanels.size(); ++i)
        {
            auto& panel = mPanels[i];
            AeloMotion::step(panel.shown, 1.f, AeloMotion::gentle);
            AeloMotion::step(panel.over, dragging && mOver.level == S32(i) && mOver.folder.isNull() ? 1.f : 0.f, AeloMotion::snappy);
            AeloMotion::step(panel.scroll, panel.target, AeloMotion::snappy);
            if (now > panel.readAt) read(panel, now);
            drawPanel(look, panel, S32(i), now, time);
        }
        AeloMotion::step(mSize, mCarrying ? 1.f : 0.f, mCarrying ? AeloMotion::gentle : AeloMotion::snappy);
        if (!mIds.empty() && mSize.value > .02f)
        {
            if (mCarrying) mCard.move(F32(x), F32(y), dt, AeloMotion::reduced());
            const F32 shown = llclamp(mSize.value, 0.f, 1.f);
            AeloInventoryFan::carriedCard(look, mCard.x, mCard.y, mCard.lean, mKind, thumbnail(mPicture), mName, mIds.size() > 1, .86f + .14f * shown, shown);
        }
        else if (!mCarrying) mIds.clear();
        if (!dragging && mPanels.empty() && mLeaving.empty() && mIds.empty()) setVisible(false);
    }

    // The picture of a thing, when it has one that has loaded.
    static LLViewerFetchedTexture* thumbnail(const LLUUID& id)
    {
        if (id.isNull()) return nullptr;
        auto* picture = LLViewerTextureManager::getFetchedTexture(id, FTT_DEFAULT, true, LLGLTexture::BOOST_UI);
        if (picture) picture->addTextureStats(256.f * 256.f);
        return picture && picture->hasGLTexture() ? picture : nullptr;
    }

private:
    explicit Fan(const LLView::Params& p) : LLView(p) {}

    struct Leaf
    {
        LLUUID id;
        AeloItemIcons::Picture kind = AeloItemIcons::Picture::Folder;
        std::string name, note;
        bool folder = false;
    };
    struct Panel
    {
        LLUUID folder;
        std::string name, note;
        LLRect from, box;
        bool left = false;
        std::vector<Leaf> leaves;
        std::set<LLUUID> fresh;
        F32 target = 0.f;
        F64 readAt = 0., closeAt = 0.;
        AeloMotion::Spring shown, over, scroll;
    };
    struct Over
    {
        S32 level = -1; // the panel the pointer is in, -1 for the window
        LLUUID folder;
        LLRect from;
        bool tree = false;
    };

    void wake(LLFloaterAeloInventoryFlow* window)
    {
        if (mOwner.get() != window)
        {
            mPanels.clear();
            mLeaving.clear();
            mOwner = window->getDerivedHandle<LLFloaterAeloInventoryFlow>();
        }
        if (getVisible()) return;
        setVisible(true);
        mLast = LLFrameTimer::getElapsedSeconds();
        mDwell = AeloInventoryFan::Dwell();
        if (getParent()) getParent()->sendChildToFront(this);
    }

    // Opens, scrolls and closes panels as the pointer goes.
    void follow(LLFloaterAeloInventoryFlow& window, S32 x, S32 y, F64 now, F32 dt)
    {
        // The drag says where it is every frame. Without word, it has left.
        if (++mOverAge > 3) mOver = Over();
        const size_t next = size_t(mOver.level + 1);
        LLUUID folder = mOver.folder;
        // Nothing goes into itself.
        for (const auto& id : mIds) if (mCarrying && folder.notNull() && within(folder, id)) folder.setNull();
        const bool ahead = next < mPanels.size(), open = ahead && mPanels[next].folder == folder;
        mDwell.move(F32(x), dt, ahead ? (mPanels[next].left ? -1 : 1) : 0);
        unsigned long long key = 0;
        if (folder.notNull()) { memcpy(&key, folder.mData, sizeof(key)); key |= 1; }
        if (mDwell.rested(mOver.level, key, ahead && folder.notNull() && !open, now))
        {
            if (!open) fan(window, next, folder, now);
        }
        else if (key == 0)
        {
            const F64 left = now - mDwell.since;
            if (mOver.level >= 0 && ahead && left > .5) closeFrom(next);
            if (mOver.level < 0 && !mPanels.empty() && left > .7) closeFrom(0);
        }
        if (mOver.level < 0 || size_t(mOver.level) >= mPanels.size()) return;
        // A long panel moves along near its ends.
        auto& panel = mPanels[size_t(mOver.level)];
        const LLRect list = listBox(panel);
        const S32 most = llmax(0, S32(panel.leaves.size()) * AeloInventoryFan::leafTall - list.getHeight());
        if (most > 0 && list.pointInRect(x, y))
        {
            if (y < list.mBottom + 24) panel.target += dt * 260.f;
            else if (y > list.mTop - 24) panel.target -= dt * 260.f;
            panel.target = llclamp(panel.target, 0.f, F32(most));
        }
    }

    void fan(LLFloaterAeloInventoryFlow& window, size_t level, const LLUUID& folder, F64 now)
    {
        closeFrom(level);
        if (level > 8) return;
        if (level == 0) mFromTree = mOver.tree;
        Panel panel;
        panel.folder = folder;
        panel.from = mOver.from;
        if (auto* category = gInventory.getCategory(folder)) category->fetch();
        read(panel, now);
        panel.left = level > 0 && mPanels[level - 1].left;
        place(panel);
        mPanels.push_back(std::move(panel));
        static LLCachedControl<bool> along(gSavedSettings, "AeloInventoryFollow", false);
        if (along() && mFromTree && window.browsing()) window.enter(folder, true);
    }

    void place(Panel& panel)
    {
        const LLRect screen = getLocalRect();
        const auto put = AeloInventoryFan::beside({F32(panel.from.mLeft), F32(panel.from.mTop), F32(panel.from.mRight), F32(panel.from.mBottom)},
            F32(AeloInventoryFan::panelWide), F32(AeloInventoryFan::panelTall(S32(panel.leaves.size()))),
            {F32(screen.mLeft), F32(screen.mTop), F32(screen.mRight), F32(screen.mBottom)}, panel.left);
        panel.left = put.left;
        panel.box.set(ll_round(put.box.left), ll_round(put.box.top), ll_round(put.box.right), ll_round(put.box.bottom));
    }

    // What is inside, folders first. It is read again now and then, because
    // it may still be on its way.
    void read(Panel& panel, F64 now)
    {
        panel.readAt = now + .3;
        const auto* category = gInventory.getCategory(panel.folder);
        if (!category) return;
        const size_t before = panel.leaves.size();
        panel.leaves.clear();
        panel.name = panel.folder == root() ? std::string("All folders") : category->getName();
        const auto folders = foldersIn(panel.folder, panel.folder == root());
        const auto items = itemsIn(panel.folder);
        const auto count = [](const LLUUID& id)
        {
            const auto& index = shared().index;
            const auto at = index.at.find(id);
            return at != index.at.end() ? index.sizes[size_t(at->second)] : 0;
        };
        const auto add = [&](const LLViewerInventoryItem* item, bool fresh)
        {
            panel.leaves.push_back({item->getUUID(), AeloItemDraw::pictureOf(item), item->getName(), fresh ? std::string("New") : dateOf(item), false});
        };
        for (const auto* item : items) if (panel.fresh.count(item->getUUID())) add(item, true);
        for (const auto* each : folders)
        {
            if (mCarrying && std::find(mIds.begin(), mIds.end(), each->getUUID()) != mIds.end()) continue;
            const S32 inside = count(each->getUUID());
            panel.leaves.push_back({each->getUUID(), AeloItemIcons::Picture::Folder, each->getName(),
                panel.fresh.count(each->getUUID()) ? std::string("In here") : inside > 0 ? AeloPayNote::grouped(inside) : std::string(), true});
        }
        const size_t most = folders.empty() ? 5 : 2;
        size_t shown = 0, rest = 0;
        for (const auto* item : items)
        {
            if (panel.fresh.count(item->getUUID()) || (mCarrying && std::find(mIds.begin(), mIds.end(), item->getUUID()) != mIds.end())) continue;
            if (shown < most) { add(item, false); ++shown; }
            else ++rest;
        }
        if (rest) panel.leaves.push_back({LLUUID::null, AeloItemIcons::Picture::Count, "and " + AeloPayNote::grouped(S32(rest)) + " more", {}, false});
        const size_t all = folders.size() + items.size();
        panel.note = category->getVersion() == LLViewerInventoryCategory::VERSION_UNKNOWN ? std::string("\xE2\x80\xA6") :
            all ? AeloPayNote::grouped(S32(all)) : std::string("empty");
        if (before != panel.leaves.size() && !panel.box.isEmpty())
        {
            // It grows downwards, so nothing under the pointer moves.
            const S32 bottom = panel.box.mTop - AeloInventoryFan::panelTall(S32(panel.leaves.size()));
            panel.box.mBottom = bottom;
            if (bottom < 6) panel.box.translate(0, 6 - bottom);
        }
    }

    void closeFrom(size_t level)
    {
        while (mPanels.size() > level) { mLeaving.push_back(std::move(mPanels.back())); mPanels.pop_back(); }
    }

    // Let go, or cancelled. Panels fold away one after another.
    void finish(F64 now)
    {
        mCarrying = false;
        mOver = Over();
        for (size_t i = 0; i < mPanels.size(); ++i)
            mPanels[i].closeAt = now + (mLanded ? 1.15 : .02) + .06 * F64(mPanels.size() - 1 - i);
        mLanded = false;
    }

    LLRect listBox(const Panel& panel) const
    {
        return LLRect(panel.box.mLeft + 7, panel.box.mTop - AeloInventoryFan::panelHead - AeloInventoryFan::panelSlot,
            panel.box.mRight - 7, panel.box.mBottom + AeloInventoryFan::panelFoot);
    }
    LLRect leafBox(const Panel& panel, S32 index) const
    {
        const LLRect list = listBox(panel);
        const S32 top = list.mTop + ll_round(panel.scroll.value) - index * AeloInventoryFan::leafTall;
        return LLRect(list.mLeft, top, list.mRight, top - AeloInventoryFan::leafTall + 2);
    }
    S32 leafAt(const Panel& panel, S32 x, S32 y) const
    {
        const LLRect list = listBox(panel);
        if (!list.pointInRect(x, y)) return -1;
        const S32 index = (list.mTop + ll_round(panel.scroll.value) - y) / AeloInventoryFan::leafTall;
        return index >= 0 && index < S32(panel.leaves.size()) ? index : -1;
    }
    S32 panelAt(S32 x, S32 y) const
    {
        for (size_t i = mPanels.size(); i-- > 0;)
            if (mPanels[i].closeAt <= 0. && mPanels[i].box.pointInRect(x, y)) return S32(i);
        return -1;
    }

    void drawPanel(const AeloInventoryFan::Look& look, const Panel& panel, S32 level, F64 now, F32 time)
    {
        const F32 shown = llclamp(panel.shown.value, 0.f, 1.f), away = 1.f - shown;
        const F32 side = F32(panel.left ? panel.box.mRight : panel.box.mLeft), way = panel.left ? 1.f : -1.f;
        const AeloInventoryFan::Turned turned(side, F32(panel.box.mTop - 24), level < 0 ? 0.f : way * 5.f * away,
            1.f - .08f * away, 1.f - .08f * away, level < 0 ? 0.f : way * 14.f * away);
        AeloInventoryFan::panel(look, panel.box, panel.name, panel.note, panel.over.value, shown, time);
        const LLRect list = listBox(panel);
        const bool longer = S32(panel.leaves.size()) * AeloInventoryFan::leafTall > list.getHeight();
        LLLocalClipRect clip(list, longer && level >= 0);
        for (size_t i = 0; i < panel.leaves.size(); ++i)
        {
            const LLRect box = leafBox(panel, S32(i));
            if (box.mBottom > list.mTop || box.mTop < list.mBottom) continue;
            const auto& leaf = panel.leaves[i];
            if (leaf.id.isNull()) { AeloRPDraw::text(leaf.name, box.mLeft + 37, box.getCenterY(), look.c.muted % shown, false, box.getWidth() - 46); continue; }
            const bool aimed = leaf.folder && level >= 0 && ((mOver.level == level && mOver.folder == leaf.id) ||
                (size_t(level + 1) < mPanels.size() && mPanels[size_t(level + 1)].folder == leaf.id));
            AeloInventoryFan::leaf(look, box, leaf.kind, leaf.name, leaf.note, aimed ? 1.4f : 0.f, panel.fresh.count(leaf.id) != 0, shown);
        }
    }

    LLHandle<LLFloaterAeloInventoryFlow> mOwner;
    std::vector<Panel> mPanels, mLeaving;
    Over mOver;
    S32 mOverAge = 0;
    AeloInventoryFan::Dwell mDwell;
    AeloInventoryFan::Carried mCard;
    AeloMotion::Spring mSize;
    uuid_vec_t mIds;
    std::string mName;
    LLUUID mPicture;
    AeloItemIcons::Picture mKind = AeloItemIcons::Picture::Folder;
    bool mCarrying = false, mDragging = false, mLanded = false, mFromTree = false;
    F64 mLast = 0.;
};
