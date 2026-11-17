/** Read-only Watch name-cache adapter. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "rpwatchnames.h"
#include "llavatariconctrl.h"
#include "llviewertexture.h"
#include "llviewertexturelist.h"
#include "llimagepng.h"
#include "llbase64.h"
#include "rpsocial.h"

void RPWatchNames::cancel()
{
    for (auto& connection : mConnections) connection.disconnect();
    mConnections.clear();
}

void RPWatchNames::request(const std::vector<LLUUID>& ids, Reply reply, bool portraits)
{
    mConnections.erase(std::remove_if(mConnections.begin(), mConnections.end(),
        [](const auto& c) { return !c.connected(); }), mConnections.end());
    if (ids.size() > 64 || mConnections.size() + ids.size() > 256) return;
    for (const auto& id : ids)
    {
        mConnections.push_back(LLAvatarNameCache::get(id,
            [reply, portraits](const LLUUID& avatar, const LLAvatarName& name) {
                LLSD row;
                row["avatar"] = avatar.asString();
                row["display"] = name.getDisplayName(true).substr(0, 256);
                row["username"] = name.getAccountName().substr(0, 256);
                const auto badge = RPSocial::primaryBadge(avatar, RPSocial::BadgePlacement::Friends).mark;
                row["verified"] = badge == RPSocial::BadgeMark::Check || badge >= RPSocial::BadgeMark::GlossBlue;
                // Use an already-cached native icon only. No third-party image URL,
                // private texture credentials or synchronous readback is exposed.
                const auto* icon = portraits ? LLAvatarIconIDCache::instance().get(avatar) : nullptr;
                if (icon && icon->notNull())
                {
                    std::vector<LLViewerTexture*> textures;
                    LLViewerTextureManager::findTextures(*icon, textures);
                    auto* fetched = textures.empty() ? nullptr : dynamic_cast<LLViewerFetchedTexture*>(textures.front());
                    auto* raw = fetched ? fetched->getRawImage() : nullptr;
                    if (raw && raw->getWidth() > 0 && raw->getHeight() > 0 &&
                        raw->getWidth() <= 128 && raw->getHeight() <= 128)
                    {
                        LLPointer<LLImagePNG> png = new LLImagePNG;
                        if (png->encode(raw, 0.f) && png->getDataSize() <= 65536)
                            row["picture"] = "data:image/png;base64," + LLBase64::encode(png->getData(), png->getDataSize());
                    }
                }
                reply(row);
            }));
    }
}
