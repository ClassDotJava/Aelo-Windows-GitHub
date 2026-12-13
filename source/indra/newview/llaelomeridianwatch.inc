// SPDX-License-Identifier: LGPL-2.1-only
// Included by llrptopbar.cpp after llaelomeridianhud.inc.
namespace MeridianWatch
{
// Turning the rim sets the hour, so the light on it stays under the pointer.
void paint(const LLRect& dial,bool hot,bool pressed)
{
    using AeloFluid::Part;
    static const char owner=0;
    const F32 over=AeloNativePremium::Meridian::part(AeloNativePremium::Meridian::glide(&owner,Part::Low,hot||pressed?1.f:0.f,AeloFluid::quick));
    const F32 held=AeloNativePremium::Meridian::glide(&owner,Part::Press,pressed?1.f:0.f,AeloFluid::springy);
    const auto beat=AeloNativePremium::Meridian::beat(&owner,hot,pressed,false);
    MeridianScene::watch(dial,over,held,MeridianHUD::phase(),AurexaGlass::hudButtonFeedback()?beat.struck:9.f,MeridianHUD::force());
}
} // namespace MeridianWatch
