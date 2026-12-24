/** Small avatar pictures for redesign lists. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llaeloavatarportrait.h"
#include "llfloateraurexarp.h" // AeloRPDraw
#include "llaurexaprofiledraw.h"
#include "llaurexashop.h"
#include "llaurexaglass.h"
#include "llavatariconctrl.h"
#include "llavatarpropertiesprocessor.h"
#include "llframetimer.h"
#include "llstring.h"
#include "llviewertexture.h"
#include "rpsocial.h"
#include <map>

namespace
{
struct Entry
{
    LLUUID image;
    LLPointer<LLViewerFetchedTexture> texture;
    F64 asked = -1.e9, touched = 0.;
    bool known = false, waiting = false;
};
std::map<LLUUID, Entry> sEntries;

S32 waiting()
{
    S32 count = 0;
    const F64 now = LLFrameTimer::getElapsedSeconds();
    for (auto& [id, entry] : sEntries)
    {
        if (entry.waiting && now - entry.asked > 30.) entry.waiting = false; // no reply; try again later
        if (entry.waiting) ++count;
    }
    return count;
}

// One shared listener: profile replies fill in the picture ids.
class Listener final : public LLAvatarPropertiesObserver
{
public:
    void processProperties(void* data, EAvatarProcessorType type) override
    {
        if ((type != APT_PROPERTIES && type != APT_PROPERTIES_LEGACY) || !data) return;
        const auto* avatar = static_cast<const LLAvatarData*>(data);
        const auto found = sEntries.find(avatar->avatar_id);
        if (found == sEntries.end()) return;
        if (LLAvatarPropertiesProcessor::instanceExists())
            LLAvatarPropertiesProcessor::getInstance()->removeObserver(avatar->avatar_id, this);
        found->second.known = true;
        found->second.waiting = false;
        found->second.image = avatar->image_id;
        found->second.texture = nullptr;
        if (avatar->image_id.notNull()) LLAvatarIconIDCache::getInstance()->add(avatar->avatar_id, avatar->image_id);
    }
};
Listener sListener;

LLViewerFetchedTexture* picture(const LLUUID& avatar)
{
    if (avatar.isNull()) return nullptr;
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (sEntries.size() > 512)
    {
        // Forget the ones not drawn for a while, keeping any still waiting on a reply.
        for (auto it = sEntries.begin(); it != sEntries.end();)
        {
            if (!it->second.waiting && now - it->second.touched > 120.) it = sEntries.erase(it);
            else ++it;
        }
    }
    auto& entry = sEntries[avatar];
    entry.touched = now;
    // A picture that was changed, yours or one seen on a profile, shows at once.
    if (const auto* cached = LLAvatarIconIDCache::getInstance()->get(avatar); cached && (!entry.known || *cached != entry.image))
    {
        entry.known = true;
        entry.image = *cached;
        entry.texture = nullptr;
    }
    if (!entry.known)
    {
        if (!entry.waiting && now - entry.asked > 30. && waiting() < 8 && LLAvatarPropertiesProcessor::instanceExists())
        {
            // A few at a time; replies arrive through the listener.
            entry.asked = now;
            entry.waiting = true;
            LLAvatarPropertiesProcessor::getInstance()->addObserver(avatar, &sListener);
            LLAvatarPropertiesProcessor::getInstance()->sendAvatarPropertiesRequest(avatar);
        }
    }
    if (entry.image.notNull() && !entry.texture)
        entry.texture = LLViewerTextureManager::getFetchedTexture(entry.image, FTT_DEFAULT, true, LLGLTexture::BOOST_UI);
    return entry.texture.get();
}

LLColor4 fallbackColor(const LLUUID& id)
{
    static const LLColor4 palette[] = {
        LLColor4(.478f, .612f, .776f, 1.f), LLColor4(.788f, .561f, .420f, 1.f), LLColor4(.561f, .702f, .541f, 1.f),
        LLColor4(.612f, .478f, .776f, 1.f), LLColor4(.776f, .627f, .478f, 1.f), LLColor4(.435f, .659f, .659f, 1.f)};
    return palette[id.mData[0] % 6];
}

std::string initial(const std::string& name)
{
    if (name.empty()) return "?";
    size_t length = 1;
    if ((unsigned char)name[0] >= 0x80)
        while (length < name.size() && ((unsigned char)name[length] & 0xC0) == 0x80) ++length;
    auto out = name.substr(0, length);
    LLStringUtil::toUpper(out);
    return out;
}
}

namespace AeloAvatarPortrait
{
LLColor4 letterInk(const LLColor4& tile)
{
    return AeloAppearance::contrast(LLColor4::white, tile) >= 4.f ? LLColor4::white : AurexaProfileDraw::mix(tile, LLColor4::black, .74f);
}

// Without their own border, for the shop invitation, which puts another around it.
void plain(const LLUUID& avatar, const std::string& name, const LLRect& circle, F32 alpha)
{
    auto* texture = picture(avatar);
    // The letter stands in until the picture has arrived and fades in over it.
    const F32 shown = AeloRPDraw::arrived(texture);
    if (shown < 1.f)
    {
        AurexaProfileDraw::ellipse(circle, fallbackColor(avatar) % alpha);
        AeloRPDraw::text(initial(name), circle.getCenterX(), circle.getCenterY(), letterInk(fallbackColor(avatar)) % alpha, true,
            circle.getWidth(), 1, false);
    }
    if (shown > 0.f)
        AurexaProfileDraw::rounded(circle, circle.getWidth() * .5f, LLColor4::white % (alpha * shown), LLColor4::white % (alpha * shown), texture);
}

void draw(const LLUUID& avatar, const std::string& name, const LLRect& circle, F32 alpha)
{
    auto* texture = picture(avatar);
    // The letter stands in until the picture has arrived and fades in over it.
    const F32 shown = AeloRPDraw::arrived(texture);
    const bool border = AurexaShop::profileBorderEquipped(avatar);
    // A border's art sits around the picture: grow its frame so the picture
    // keeps the row's size.
    LLRect outer(circle);
    if (border) outer.stretch(llmax(4, circle.getWidth() / 4));
    if (border && shown >= 1.f && AurexaShop::drawProfilePortrait(avatar, outer, texture, alpha))
    {
        AurexaShop::drawPortraitBorder(avatar, outer, alpha);
        return;
    }
    const LLRect inner = border ? AurexaShop::profilePortraitRect(avatar, outer) : circle;
    plain(avatar, name, inner, alpha);
    if (border) AurexaShop::drawPortraitBorder(avatar, outer, alpha);
}

S32 name(const LLUUID& avatar, const std::string& text, S32 x, S32 centerY, S32 maxWidth, const LLColor4& color, F32 alpha)
{
    const S32 words = AeloRPDraw::textWidth(text, true);
    auto badges = RPSocial::nameBadges(avatar, RPSocial::BadgePlacement::Friends);
    badges.beside(maxWidth, words);
    LLColor4 ink = color;
    const auto recipe = AurexaShop::nameEffect(avatar, ink, AurexaGlass::lightSurface());
    ink.mV[VALPHA] = color.mV[VALPHA] * alpha;
    const S32 room = llmax(10, maxWidth - badges.space());
    const S32 width = llmin(room, words);
    {
        AurexaTextFX::NameInk labelInk(recipe);
        AeloRPDraw::text(text, x, centerY, ink, true, room);
    }
    RPSocial::drawBadges(badges, x + width, centerY, alpha);
    return width + badges.space();
}
}
