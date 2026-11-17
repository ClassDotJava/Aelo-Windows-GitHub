/** Optional account-local checklist. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include <algorithm>
#include <cstdint>
namespace AurexaOnboardingPolicy {
struct Step {const char* title;const char* body;const char* action;const char* tool;};
inline constexpr Step steps[]={
 {"Welcome to Aelo","Make this space yours, one small step at a time. Every step is optional. Open a tool, try it, then return here. You can keep using the viewer, skip ahead or close this window and resume later.","Avatar basics guide","aurexa_help"},
 {"Pick your theme","Choose a free starting look below, or open Studio for the full gallery. Premium looks are purchased separately in the Decoration Shop. Switching themes also adapts the new HUD and sticker tools.","Explore all themes","aurexa_theme"},
 {"Connect your collection","Link your avatar to a passwordless shop account. A short verification message proves that you control your avatar. Never enter your Second Life password on the shop website. Linking is optional; browsing works without an account.","Connect shop account",""},
 {"Roleplay is your choice","Enable Roleplay Mode only if you want local Health, Food, Hygiene and Sanity simulation. Use its setup window to tune rules. This choice never controls whether you can use themes, stickers, snapshots or Creator Workspace.","Open Roleplay setup","aurexa_roleplay"},
 {"Make the HUD comfortable","In Roleplay setup, open HUD appearance. Try a frame, fill style and icon mapping. Drag the HUD to a comfortable spot; its position, scale and layout are saved for this account. Reduced Motion keeps warnings visible without shaking.","Adjust the HUD","aurexa_roleplay"},
 {"Find your decorations","Discover themes and decorations, visit creator stores and check your collection. Prices and ownership come from the shop. Buying opens a separate L$ confirmation; browsing never sends a payment.","Browse Decoration Shop","aurexa_shop"},
 {"Decorate your profile","Open the sticker studio and your profile. Drag an owned thumbnail onto the profile, then use the handles or number fields. Ctrl-click selects several stickers. Try Undo, favorites, layers and flips. Locked stickers link back to the shop.","Open sticker studio","aurexa_stickers"},
 {"Create at your pace","Creator Workspace brings building tools together. Its Bulk mesh tab accepts model files or folders, validates them and requests real grid quotes. You review the total L$ cost and confirm before anything is uploaded.","Open Creator Workspace","aurexa_creator"},
 {"Take a clean picture","Snapshot opens the full photo workspace. Use its Camera, Light, Scenes and Export pages. Free camera starts off. Transparent PNG keeps your avatar by default; choose extra people or objects in the keep list. Exit camera restores the viewer.","Open Snapshot","snapshot"},
 {"Your first steps","Your checklist is saved. Revisit any step, or finish and explore. Replay this setup from Appearance preferences. The separate Beginner Guide still explains chat, inventory and avatar basics. No purchases or rewards are required.","Open Appearance preferences","aurexa_theme"}
};
inline constexpr int count=sizeof(steps)/sizeof(steps[0]);
struct State {
 int step=0;std::uint32_t completed=0,skipped=0;
 void normalize(){step=std::clamp(step,0,count-1);const auto mask=(1u<<count)-1;completed&=mask;skipped&=mask;skipped&=~completed;}
 void mark(bool skip){normalize();const auto bit=1u<<step;if(skip){skipped|=bit;completed&=~bit;}else{completed|=bit;skipped&=~bit;}step=std::min(step+1,count-1);}
 int done()const{int n=0;for(int i=0;i<count;++i)if(completed&(1u<<i))++n;return n;}
};
}
