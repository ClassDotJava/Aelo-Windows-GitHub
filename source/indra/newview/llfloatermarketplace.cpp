/**
 * @file llfloatermarketplace.cpp
 * @brief floater for the Marketplace web site
 *
 * $LicenseInfo:firstyear=2011&license=viewerlgpl$
 * Second Life Viewer Source Code
 * Copyright (C) 2011, Linden Research, Inc.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation;
 * version 2.1 of the License only.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
 *
 * Linden Research, Inc., 945 Battery Street, San Francisco, CA  94111  USA
 * $/LicenseInfo$
 */

#include "llviewerprecompiledheaders.h"

#include "llfloatermarketplace.h"
#include "llviewercontrol.h"
#include "llagentcamera.h"
#include "llviewercamera.h"
#include "lluictrlfactory.h"

LLFloaterMarketplace::LLFloaterMarketplace(const LLSD& key)
    :   LLFloaterWebContent(key)
{
}

LLFloaterMarketplace::~LLFloaterMarketplace()
{
    restoreWorldDistance();
}

void LLFloaterMarketplace::onOpen(const LLSD& key)
{
    Params params(key);

    if (!params.validateBlock())
    {
        closeFloater();
        return;
    }

    if (params.url().empty())
    {
        // Reopening preserves the current product/cart and avoids another page load.
        if(mCurrentURL.empty())openMarketplace();
    }
    else
    {
        openMarketplaceURL(params.url);
        set_current_url(params.url); // Fix looping back to previous url when using the viewer navigation bar
    }
}

// just to override LLFloaterWebContent
void LLFloaterMarketplace::onClose(bool app_quitting)
{
    restoreWorldDistance();
    (void)app_quitting;
}
void LLFloaterMarketplace::setMinimized(bool value){if(value)restoreWorldDistance();LLFloaterWebContent::setMinimized(value);}
void LLFloaterMarketplace::setVisible(bool value){if(!value)restoreWorldDistance();LLFloaterWebContent::setVisible(value);}
void LLFloaterMarketplace::onFocusLost(){restoreWorldDistance();LLFloaterWebContent::onFocusLost();}
void LLFloaterMarketplace::restoreWorldDistance()
{
    if(mShopping && fabsf(gAgentCamera.mDrawDistance-mShoppingDistance)<.01f)
    {
        gAgentCamera.mDrawDistance=mPreviousDistance;
        LLViewerCamera::getInstance()->setFar(mPreviousDistance);
    }
    mShopping=false;mRespectManual=false;
}
void LLFloaterMarketplace::draw()
{
    const bool focus=gSavedSettings.getBOOL("AurexaShoppingFocus") && hasFocus() && !isMinimized();
    if(!focus)restoreWorldDistance();
    else if(mShopping && fabsf(gAgentCamera.mDrawDistance-mShoppingDistance)>.01f)
    {mShopping=false;mRespectManual=true;}
    else if(!mShopping && !mRespectManual)
    {
        mPreviousDistance=gAgentCamera.mDrawDistance;
        mShoppingDistance=llmin(mPreviousDistance,llclamp(gSavedSettings.getF32("AurexaShoppingDistance"),32.f,128.f));
        gAgentCamera.mDrawDistance=mShoppingDistance;LLViewerCamera::getInstance()->setFar(mShoppingDistance);mShopping=true;
    }
    LLFloaterWebContent::draw();
}

bool LLFloaterMarketplace::postBuild()
{
    if (!LLFloaterWebContent::postBuild())
        return false;

    mWebBrowser->setErrorPageURL(gSavedSettings.getString("GenericErrorPageURL"));
    std::string url = gSavedSettings.getString("MarketplaceURL");
    mWebBrowser->navigateTo(url, HTTP_CONTENT_TEXT_HTML);
    set_current_url(url);

    // If cookie is there, will set it now, Otherwise will have to wait for login completion
    // which will also update marketplace instance if it already exists.
    LLViewerMedia::getInstance()->getOpenIDCookie(mWebBrowser);

    return true;
}

void LLFloaterMarketplace::openMarketplace()
{
    std::string url = gSavedSettings.getString("MarketplaceURL");
    if (mCurrentURL != url)
    {
        mWebBrowser->navigateTo(url, HTTP_CONTENT_TEXT_HTML);
    }
}

void LLFloaterMarketplace::openMarketplaceURL(const std::string& url)
{
    if (mCurrentURL != url)
    {
        mWebBrowser->navigateTo(url, HTTP_CONTENT_TEXT_HTML);
    }
}

// static
bool LLFloaterMarketplace::isMarketplaceURL(const std::string& url)
{
    auto trimURL = [](std::string_view url) -> std::string_view
    {
        if (url.starts_with("https://"))
            url.remove_prefix(8);
        else if (url.starts_with("http://"))
            url.remove_prefix(7);

        while (!url.empty() && url.back() == '/')
            url.remove_suffix(1);

        return url;
    };

    static LLCachedControl<std::string> marketplace_url(gSavedSettings, "MarketplaceURL", "https://marketplace.secondlife.com/");
    std::string_view marketplace_url_trimmed = trimURL(marketplace_url());
    std::string_view url_trimmed = trimURL(url);

    return !marketplace_url_trimmed.empty() && url_trimmed.starts_with(marketplace_url_trimmed);
}
