/** Native themed Overview; its preview cache exists only while open. LGPL-2.1-only */
#pragma once
#include "llfloater.h"
#include <memory>
namespace AeloMotionRender
{
struct Frame;
}
namespace RPSpaces
{
class Overview final : public LLFloater
{
  public:
    explicit Overview(const LLSD &key);
    ~Overview() override;
    bool postBuild() override;
    void onOpen(const LLSD &key) override;
    void onClose(bool quitting) override;
    void draw() override;
    void reshape(S32 width, S32 height, bool fromParent = true) override;
    bool handleKeyHere(KEY key, MASK mask) override;
    bool handleUnicodeCharHere(llwchar character) override;
    void rebuild();
    void release(bool dispose = false);
    void raiseLayer();
    void selectCard(const std::string &instance, const LLRect &bounds);
    void manageMember(const std::string &instance, const std::string &target = {});
    void dropCard(const std::string &instance, S32 screenX, S32 screenY);
    void hoverCard(const std::string &instance);
    const AeloMotionRender::Frame *cached(const std::string &instance) const;

  private:
    struct Impl;
    std::unique_ptr<Impl> m;
};
class Card final : public LLFloater
{
  public:
    explicit Card(const LLSD &key) : LLFloater(key) {}
    bool postBuild() override;
    void draw() override;
    bool handleMouseDown(S32 x, S32 y, MASK mask) override;
    bool handleMouseUp(S32 x, S32 y, MASK mask) override;
    bool handleHover(S32 x, S32 y, MASK mask) override;
    bool handleKeyHere(KEY key, MASK mask) override;
    bool handleUnicodeCharHere(llwchar character) override;
    void bind(const std::string &instance);
    const std::string &instance() const
    {
        return mInstance;
    }

  private:
    std::string mInstance;
    bool mDragging = false, mMoved = false, mMedia = false;
    S32 mLastX = 0, mLastY = 0;
};
} // namespace RPSpaces
