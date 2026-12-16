/**
 * @file llpanellogin.h
 * @brief Login username entry fields.
 *
 * $LicenseInfo:firstyear=2002&license=viewerlgpl$
 * Second Life Viewer Source Code
 * Copyright (C) 2010, Linden Research, Inc.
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

#ifndef LL_LLPANELLOGIN_H
#define LL_LLPANELLOGIN_H

#include "llpanel.h"
#include "llfloater.h"
#include "llpointer.h"          // LLPointer<>
#include "llmediactrl.h"    // LLMediaCtrlObserver

class AeloLoginHome;
class AeloFluxForm;
class LLViewerTexture;
class LLLineEditor;
class LLUIImage;
class LLPanelLoginListener;
class LLSLURL;
class LLCredential;

class LLPanelLogin:
    public LLPanel,
    public LLViewerMediaObserver
{
    LOG_CLASS(LLPanelLogin);
public:
    LLPanelLogin(const LLRect &rect,
                void (*callback)(S32 option, void* user_data),
                void *callback_data);
    ~LLPanelLogin() override;

    void draw() override;
    void reshape(S32 width, S32 height, bool called_from_parent = true) override;

    void setFocus( bool b ) override;

    static void show(const LLRect &rect,
        void (*callback)(S32 option, void* user_data),
        void* callback_data);
    static void reshapePanel();

    static void populateFields(LLPointer<LLCredential> credential, bool remember_user, bool remember_psswrd);
    static void resetFields();
    static void getFields(LLPointer<LLCredential>& credential, bool& remember_user, bool& remember_psswrd);
    static void setCredentialFields(const std::string& username, const std::string& password);

    static bool isCredentialSet() { return sCredentialSet; }

    static bool areCredentialFieldsDirty();
    static void setLocation(const LLSLURL& slurl);
    static void autologinToLocation(const LLSLURL& slurl);

    /// Call when preferences that control visibility may have changed
    static void updateLocationSelectorsVisibility();

    static void closePanel();

    static void loadLoginPage();
    static void giveFocus();
    static void setAlwaysRefresh(bool refresh);

    // inherited from LLViewerMediaObserver
    void handleMediaEvent(LLPluginClassMedia* self, EMediaEvent event) override;
    static void updateServer();  // update the combo box, change the login page to the new server, clear the combo

    /// to be called from LLStartUp::setStartSLURL
    static void onUpdateStartSLURL(const LLSLURL& new_start_slurl);

    // called from prefs when initializing panel
    static bool getShowFavorites();

    // extract name from cred in a format apropriate for username field
    static std::string getUserName(LLPointer<LLCredential> &cred);

    void collapseGridPanel(bool collapse);

    // Aelo account home. These drive the stock fields, so logging in, saving
    // passwords and choosing a start location still take the stock path.
    // Fills the fields for a saved account; true when its password is saved.
    static bool aeloChooseAccount(const std::string& user_key);
    static std::string aeloSelectedAccount();
    static void aeloConnect();
    static void aeloNewAccount();
    // Forgets a saved account and its password on this computer.
    static void aeloForgetAccount(const std::string& user_key);
    // "last", "home" or a region name.
    static void aeloSetStart(const std::string& where);
    static std::string aeloStart();
    static void aeloShowForm(bool show);
    static bool aeloNewsOpen();
    static void aeloOpenNews();
    static void aeloCloseNews();
    static void aeloOpenOptions();
    static void aeloUseThemeBackground();
    static void aeloFocusPassword();
    static LLPanelLogin* aeloInstance() { return sInstance; }
    // The account home is the login screen; the stock card only lends its fields.
    static bool aeloHomeShown() { return sInstance && sInstance->mAeloHome; }

private:
    friend class LLPanelLoginListener;
    void addFavoritesToStartLocation();
    void onSelectServer();
    void onLocationSLURL();

    static void setFields(LLPointer<LLCredential> credential);

    static void onClickConnect(bool commit_fields = true);
    static void onClickVersion(void*);
    static void onClickForgotPassword(void*);
    static void onClickSignUp(void*);
    static void onUserNameTextEnty(void*);
    static void onUserListCommit(void*);
    static void onRememberUserCheck(void*);
    static void onRememberPasswordCheck(void*);
    static void onPassKey(LLLineEditor* caller, void* user_data);

    bool onUpdateNotification(const LLSD& notify);

private:
    std::unique_ptr<LLPanelLoginListener> mListener;
    LLTempBoundListener mAlertListener;

    void updateLoginButtons();
    void populateUserList(LLPointer<LLCredential> credential);

    void            (*mCallback)(S32 option, void *userdata);
    void*           mCallbackData;

    bool            mPasswordModified;
    bool            mShowFavorites;

    static LLPanelLogin* sInstance;
    static bool     sCapslockDidNotification;

    static bool sCredentialSet;

    unsigned int mUsernameLength;
    unsigned int mPasswordLength;
    unsigned int mLocationLength;

    LLTimer mForceRefreshTimer;
    bool mForceRefresh {false};

    bool mAlertNotif;
    void updateLoginLayout();
    std::string mLoginTheme;

    LLButton* mLoginBtn;
    LLLayoutPanel* mGridPanel;
    LLLayoutStack* mLoginStack;

    LLMediaCtrl* mWebBrowser;
    AeloLoginHome* mAeloHome = nullptr; // a child of this panel
    AeloFluxForm* mFluxForm = nullptr;  // owned by login_card, underneath its native controls
};

class LLFloaterAurexaLoginBackground final : public LLFloater
{
public:
    explicit LLFloaterAurexaLoginBackground(const LLSD& key) : LLFloater(key) {}
    bool postBuild() override;
    void onClose(bool app_quitting) override;
private:
    U32 mPickerGeneration = 0;
};
#endif
