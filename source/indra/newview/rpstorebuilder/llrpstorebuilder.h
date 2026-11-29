// SPDX-License-Identifier: LGPL-2.1-only
#pragma once
#include "llfloater.h"
#include <memory>

namespace RPStoreBuilder
{
bool enabled();
void open(const std::string& store = {});
void edit(const std::string& store = {});
void preview(const std::string& store);
void draftSaved(const std::string& store);
void registerLinks();
class Browser final : public LLFloater
{
public:
    explicit Browser(const LLSD& key);
    ~Browser() override;
    bool postBuild() override;
    void onOpen(const LLSD&) override;
    void onClose(bool quitting) override;
    void draw() override;
    void reshape(S32 width,S32 height,bool fromParent=true) override;
    void refreshDraft();
private:
    struct Impl;
    std::unique_ptr<Impl> mState;
};
class Editor final : public LLFloater
{
public:
    explicit Editor(const LLSD& key);
    ~Editor() override;
    bool postBuild() override;
    void onOpen(const LLSD&) override;
    void onClose(bool quitting) override;
    void draw() override;
    bool handleKeyHere(KEY key,MASK mask) override;
    void reshape(S32 width,S32 height,bool fromParent=true) override;
private:
    struct Impl;
    std::unique_ptr<Impl> mState;
};
}
