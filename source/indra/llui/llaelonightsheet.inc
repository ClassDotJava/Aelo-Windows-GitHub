// SPDX-License-Identifier: LGPL-2.1-only
// The painted sheet of the dark Signature that is on, bound and ready to draw from. It loads the first
// time a window needs it; until then this says no and the window keeps its plain rim.
inline bool sheet(const Paper& p)
{
    static constexpr std::array<const char*,4> names{"AeloDarkWindows_thorn","AeloDarkWindows_vesper","AeloDarkWindows_seam","AeloDarkWindows_murmur"};
    static std::array<LLUIImagePtr,4> sheets;
    const S32 slot=p.world==Paper::World::Thorn?0:p.world==Paper::World::Vesper?1:p.world==Paper::World::Seam?2:3;
    if(sheets[slot].isNull())sheets[slot]=LLUI::getUIImage(names[slot]);
    if(sheets[slot].isNull() || sheets[slot]->getImage().isNull())return false;
    LLTexture* texture=sheets[slot]->getImage().get();
    // Binding is also what asks for a picture that is not here yet.
    gGL.getTexUnit(0)->bind(texture);
    const LLImageGL* loaded=texture->getGLTexture();
    if(loaded && loaded->getHasGLTexture())return true;
    Isoline::plain();
    return false;
}
